;;; sqlite-ui.el --- Dired-like interface for SQLite databases -*- lexical-binding: t; -*-

;; Copyright (C) 2025 Free Software Foundation, Inc.

;; Author: Laluxx
;; Version: 0.0.1
;; Package-Requires: ((emacs "29.1"))
;; Keywords: data, sqlite, database
;; URL: https://github.com/laluxx/sqlite-ui

;;; Commentary:

;; sqlite-ui provides a modern, Dired like interface for browsing and
;; manipulating SQLite database files.

;;; Code:

(require 'cl-lib)
(require 'color)

(declare-function sqlite-execute "sqlite.c")
(declare-function sqlite-select "sqlite.c")
(declare-function sqlite-open "sqlite.c")
(declare-function sqlite-close "sqlite.c")
(declare-function sqlite-next "sqlite.c")
(declare-function sqlite-columns "sqlite.c")
(declare-function sqlite-finalize "sqlite.c")
(declare-function sqlite-more-p "sqlite.c")

;;; Faces

(defgroup sqlite-ui nil
  "Dired-like interface for SQLite databases."
  :group 'data
  :prefix "sqlite-ui-")

(defun sqlite-ui--blend-colors (color1 color2 alpha)
  "Blend COLOR1 and COLOR2 by ALPHA (0.0 to 1.0).
COLOR1 and COLOR2 should be hex color strings."
  (let* ((rgb1 (color-name-to-rgb color1))
         (rgb2 (color-name-to-rgb color2)))
    (when (and rgb1 rgb2)
      (apply #'color-rgb-to-hex
             (cl-mapcar (lambda (c1 c2)
                          (+ (* alpha c1) (* (- 1.0 alpha) c2)))
                        rgb1 rgb2)))))

(defface sqlite-ui-table-name
  '((t :inherit font-lock-keyword-face :weight bold))
  "Face for table names."
  :group 'sqlite-ui)

(defface sqlite-ui-row-count
  '((t :inherit default))
  "Face for row counts."
  :group 'sqlite-ui)

(defface sqlite-ui-header
  '((t :inherit header-line :weight bold))
  "Face for column headers."
  :group 'sqlite-ui)

(defface sqlite-ui-marked
  '((t :inherit error :extend t))
  "Face for marked rows."
  :group 'sqlite-ui)

(defface sqlite-ui-null-value
  '((t :inherit shadow :slant italic))
  "Face for NULL values."
  :group 'sqlite-ui)

(defface sqlite-ui-number
  '((t :inherit default))
  "Face for numeric values."
  :group 'sqlite-ui)

(defface sqlite-ui-string
  '((t :inherit font-lock-string-face))
  "Face for string values."
  :group 'sqlite-ui)

;; Set marked face colors dynamically
(defun sqlite-ui--setup-marked-face ()
  "Setup the marked face with blended colors."
  (let* ((error-fg (face-attribute 'error :foreground nil t))
         (error-bg (face-attribute 'error :background nil t))
         (default-bg (face-attribute 'default :background nil t)))
    (when (and error-bg default-bg
               (not (eq error-bg 'unspecified))
               (not (eq default-bg 'unspecified)))
      (let ((blended-bg (sqlite-ui--blend-colors error-bg default-bg 0.2)))
        (when blended-bg
          (set-face-attribute 'sqlite-ui-marked nil
                            :foreground error-fg
                            :background blended-bg
                            :extend t))))))

;; Setup face when opening database
(defun sqlite-ui--ensure-marked-face ()
  "Ensure marked face is set up."
  (unless (face-attribute 'sqlite-ui-marked :background nil t)
    (sqlite-ui--setup-marked-face)))

;;; Variables

(defvar-local sqlite-ui--db nil
  "The SQLite database connection.")

(defvar-local sqlite-ui--marked-rows nil
  "List of marked rows: ((table . rowid) ...).")

(defvar-local sqlite-ui--expanded-tables nil
  "List of expanded table names.")

;;; Keymap

(defvar-keymap sqlite-ui-mode-map
  :doc "Keymap for `sqlite-ui-mode'."
  :parent special-mode-map
  ;; Vim-style navigation
  "j" #'sqlite-ui-next-line
  "k" #'sqlite-ui-previous-line
  "n" #'sqlite-ui-next-line
  "p" #'sqlite-ui-previous-line
  "f" #'sqlite-ui-next-column
  "l" #'sqlite-ui-next-column
  "b" #'sqlite-ui-previous-column
  "h" #'sqlite-ui-previous-column

  ;; Table expansion
  "TAB" #'sqlite-ui-toggle-table
  "<tab>" #'sqlite-ui-toggle-table

  ;; Marking (Dired-style)
  "d" #'sqlite-ui-mark
  "u" #'sqlite-ui-unmark
  "U" #'sqlite-ui-unmark-all
  "x" #'sqlite-ui-execute-deletions

  ;; Actions
  "RET" #'sqlite-ui-edit-field
  "+" #'sqlite-ui-add-row

  ;; Queries
  "E" #'sqlite-ui-execute-query
  "C" #'sqlite-ui-compose-query

  ;; Refresh
  "g" #'sqlite-ui-refresh)

;;; Mode

(define-derived-mode sqlite-ui-mode special-mode "SQLite-UI"
  "Major mode for browsing SQLite databases.

\\{sqlite-ui-mode-map}"
  :interactive nil
  (setq truncate-lines t)
  (setq buffer-read-only t))

;;; Entry Point

;;;###autoload
(defun sqlite-ui-open (file)
  "Open SQLite database FILE."
  (interactive "fSQLite file: ")
  (unless (sqlite-available-p)
    (error "SQLite support not available"))
  (when (file-remote-p file)
    (error "Remote files not supported"))
  (let* ((buf-name (format "*SQLite: %s*" (file-name-nondirectory file)))
         (buf (get-buffer-create buf-name)))
    (with-current-buffer buf
      (sqlite-ui-mode)
      (setq sqlite-ui--db (sqlite-open file))
      (setq sqlite-ui--marked-rows nil)
      (setq sqlite-ui--expanded-tables nil)
      (unless (sqlitep sqlite-ui--db)
        (error "Failed to open database"))
      (add-hook 'kill-buffer-hook
                (lambda ()
                  (when (and (boundp 'sqlite-ui--db)
                             (sqlitep sqlite-ui--db))
                    (sqlite-close sqlite-ui--db)))
                nil t)
      (sqlite-ui-refresh))
    (switch-to-buffer buf)))



;;; Core Display

(defun sqlite-ui-refresh ()
  "Refresh the buffer."
  (interactive)
  (let ((inhibit-read-only t)
        (line (line-number-at-pos))
        (col (current-column)))
    (erase-buffer)
    (sqlite-ui--insert-tables)
    (goto-char (point-min))
    (forward-line (1- line))
    (move-to-column col)))

(defun sqlite-ui--insert-tables ()
  "Insert all tables."
  (let ((tables (sqlite-select
                sqlite-ui--db
                "SELECT name FROM sqlite_master
                 WHERE type = 'table'
                 AND name NOT LIKE 'sqlite_%'
                 ORDER BY name")))
    (if tables
        (dolist (table tables)
          (sqlite-ui--insert-table (car table)))
      (insert "No tables found.\n"))))

(defun sqlite-ui--insert-table (table-name)
  "Insert TABLE-NAME."
  (let* ((count (caar (sqlite-select
                      sqlite-ui--db
                      (format "SELECT COUNT(*) FROM \"%s\"" table-name))))
         (expanded (member table-name sqlite-ui--expanded-tables))
         (start (point)))
    ;; Table line
    (insert (if expanded "▼ " "▶ ")
            (propertize table-name 'face 'sqlite-ui-table-name)
            " "
            (propertize (format "%d" count) 'face 'sqlite-ui-row-count)
            "\n")
    (put-text-property start (point) 'sqlite-ui-type 'table)
    (put-text-property start (point) 'sqlite-ui-table table-name)
    ;; Show rows if expanded
    (when expanded
      (sqlite-ui--insert-rows table-name))))

(defun sqlite-ui--insert-rows (table-name)
  "Insert rows for TABLE-NAME."
  (let* ((stmt (sqlite-select sqlite-ui--db
                             (format "SELECT rowid, * FROM \"%s\" LIMIT 1000"
                                    table-name)
                             nil 'set))
         (columns nil)
         (rows nil))
    (when stmt
      (unwind-protect
          (progn
            (setq columns (sqlite-columns stmt))
            (dotimes (_ 1000)
              (when-let ((row (sqlite-next stmt)))
                (push row rows)))
            (setq rows (nreverse rows))
            (when rows
              (sqlite-ui--insert-table-rows table-name columns rows)))
        (sqlite-finalize stmt)))))

(defun sqlite-ui--insert-table-rows (table-name columns rows)
  "Insert ROWS with COLUMNS for TABLE-NAME."
  (let ((widths (sqlite-ui--calc-widths columns rows)))
    ;; Header
    (insert "  ")
    (dotimes (i (length columns))
      (insert (propertize
              (format (format "%%-%ds " (nth i widths)) (nth i columns))
              'face 'sqlite-ui-header)))
    (insert "\n")
    ;; Rows
    (dolist (row rows)
      (let* ((rowid (car row))
             (start (point))
             (marked (member (cons table-name rowid) sqlite-ui--marked-rows)))
        ;; Mark indicator
        (if marked
            (insert (propertize "D " 'face 'sqlite-ui-marked))
          (insert "  "))
        ;; Values
        (dotimes (i (length row))
          (let* ((val (nth i row))
                 (str (sqlite-ui--format-value val))
                 (face (if marked 'sqlite-ui-marked (sqlite-ui--get-face val))))
            (insert (propertize
                    (format (format "%%-%ds " (nth i widths)) str)
                    'face face))))
        (insert "\n")
        (put-text-property start (point) 'sqlite-ui-type 'row)
        (put-text-property start (point) 'sqlite-ui-table table-name)
        (put-text-property start (point) 'sqlite-ui-rowid rowid)
        (put-text-property start (point) 'sqlite-ui-row row)))))

(defun sqlite-ui--calc-widths (columns rows)
  "Calculate column widths for COLUMNS and ROWS."
  (let ((widths nil))
    (dotimes (i (length columns))
      (let ((max-width (length (nth i columns))))
        (dolist (row rows)
          (setq max-width
                (max max-width
                     (length (sqlite-ui--format-value (nth i row))))))
        (push (min 50 (max 3 (1+ max-width))) widths)))
    (nreverse widths)))

(defun sqlite-ui--format-value (val)
  "Format VAL for display."
  (cond
   ((null val) "NULL")
   ((numberp val) (number-to-string val))
   ((stringp val)
    (let ((cleaned (replace-regexp-in-string "\n" "↵" val)))
      (if (> (length cleaned) 50)
          (concat (substring cleaned 0 47) "...")
        cleaned)))
   (t (format "%s" val))))

(defun sqlite-ui--get-face (val)
  "Get face for VAL."
  (cond
   ((null val) 'sqlite-ui-null-value)
   ((numberp val) 'sqlite-ui-number)
   ((stringp val) 'sqlite-ui-string)
   (t 'default)))

;;; Navigation

(defun sqlite-ui-next-line ()
  "Move to next line."
  (interactive)
  (forward-line 1)
  (beginning-of-line))

(defun sqlite-ui-previous-line ()
  "Move to previous line."
  (interactive)
  (forward-line -1)
  (beginning-of-line))

(defun sqlite-ui-next-column ()
  "Move to the start of the next column."
  (interactive)
  (let ((line-start (line-beginning-position))
        (line-end (line-end-position)))
    (skip-chars-forward "^ " line-end)
    (skip-chars-forward " " line-end)
    (when (>= (point) line-end)
      (goto-char line-end))))

(defun sqlite-ui-previous-column ()
  "Move to the start of the previous column, or beginning of line if on first column."
  (interactive)
  (let ((line-start (line-beginning-position))
        (start-pos (point)))
    ;; Skip back any spaces
    (skip-chars-backward " " line-start)
    ;; If we're at the beginning, stay there
    (if (<= (point) line-start)
        (goto-char line-start)
      ;; Skip back to start of current field
      (skip-chars-backward "^ " line-start)
      ;; If we moved, we're now at the start of a column
      ;; Move to previous column
      (if (> (point) line-start)
          (progn
            (skip-chars-backward " " line-start)
            (skip-chars-backward "^ " line-start))
        (goto-char line-start)))))

;;; Table Toggle

(defun sqlite-ui-toggle-table ()
  "Toggle table expansion at point."
  (interactive)
  (let ((type (get-text-property (point) 'sqlite-ui-type))
        (table (get-text-property (point) 'sqlite-ui-table)))
    (when (and table type)
      (cond
       ((eq type 'table)
        (if (member table sqlite-ui--expanded-tables)
            (setq sqlite-ui--expanded-tables
                  (delete table sqlite-ui--expanded-tables))
          (push table sqlite-ui--expanded-tables))
        (sqlite-ui-refresh))
       ((eq type 'row)
        (sqlite-ui-edit-field))))))

;;; Marking

(defun sqlite-ui-mark ()
  "Mark row for deletion."
  (interactive)
  (beginning-of-line)
  (let ((type (get-text-property (point) 'sqlite-ui-type))
        (table (get-text-property (point) 'sqlite-ui-table))
        (rowid (get-text-property (point) 'sqlite-ui-rowid)))
    (when (and (eq type 'row) table rowid)
      (let ((mark (cons table rowid)))
        (unless (member mark sqlite-ui--marked-rows)
          (push mark sqlite-ui--marked-rows)))
      (sqlite-ui-refresh)))
  (forward-line 1)
  (beginning-of-line))

(defun sqlite-ui-unmark ()
  "Unmark row."
  (interactive)
  (beginning-of-line)
  (let ((type (get-text-property (point) 'sqlite-ui-type))
        (table (get-text-property (point) 'sqlite-ui-table))
        (rowid (get-text-property (point) 'sqlite-ui-rowid)))
    (when (and (eq type 'row) table rowid)
      (setq sqlite-ui--marked-rows
            (delete (cons table rowid) sqlite-ui--marked-rows))
      (sqlite-ui-refresh)))
  (forward-line 1)
  (beginning-of-line))

(defun sqlite-ui-unmark-all ()
  "Unmark all rows."
  (interactive)
  (setq sqlite-ui--marked-rows nil)
  (sqlite-ui-refresh)
  (message "All marks cleared"))

(defun sqlite-ui-execute-deletions ()
  "Delete all marked rows."
  (interactive)
  (if (null sqlite-ui--marked-rows)
      (message "No rows marked for deletion")
    (let ((count (length sqlite-ui--marked-rows)))
      (dolist (mark sqlite-ui--marked-rows)
        (let ((table (car mark))
              (rowid (cdr mark)))
          (sqlite-execute sqlite-ui--db
                        (format "DELETE FROM \"%s\" WHERE rowid = ?" table)
                        (list rowid))))
      (setq sqlite-ui--marked-rows nil)
      (sqlite-ui-refresh)
      (message "Deleted %d row%s" count (if (= count 1) "" "s")))))

;;; Editing

(defun sqlite-ui-edit-field ()
  "Edit field at point."
  (interactive)
  (let ((type (get-text-property (point) 'sqlite-ui-type))
        (table (get-text-property (point) 'sqlite-ui-table))
        (rowid (get-text-property (point) 'sqlite-ui-rowid))
        (row (get-text-property (point) 'sqlite-ui-row)))
    (unless (eq type 'row)
      (user-error "Not on a row"))
    (let* ((columns (sqlite-ui--get-columns table))
           (col-idx (sqlite-ui--get-column-index))
           (column (nth col-idx columns))
           (current (nth col-idx row))
           (new-val (if (numberp current)
                       (read-number (format "%s: " column) current)
                     (read-string (format "%s: " column)
                                 (if current (format "%s" current) "")))))
      (when (and (stringp new-val) (string-empty-p new-val))
        (setq new-val nil))
      (sqlite-execute sqlite-ui--db
                     (format "UPDATE \"%s\" SET \"%s\" = ? WHERE rowid = ?"
                             table column)
                     (list new-val rowid))
      (sqlite-ui-refresh))))

(defun sqlite-ui-add-row ()
  "Add row to current table."
  (interactive)
  (let ((type (get-text-property (point) 'sqlite-ui-type))
        (table (get-text-property (point) 'sqlite-ui-table)))
    (unless table
      (user-error "Not on a table"))
    (sqlite-execute sqlite-ui--db
                   (format "INSERT INTO \"%s\" DEFAULT VALUES" table))
    (sqlite-ui-refresh)
    (message "Added row to %s" table)))

(defun sqlite-ui--get-columns (table)
  "Get columns for TABLE."
  (mapcar (lambda (row) (nth 1 row))
          (sqlite-select sqlite-ui--db
                        (format "PRAGMA table_info(\"%s\")" table))))

(defun sqlite-ui--get-column-index ()
  "Get column index at point."
  (let ((col (current-column))
        (line-start (line-beginning-position)))
    (save-excursion
      (goto-char line-start)
      (forward-char 2)
      (let ((idx 0))
        (while (< (current-column) col)
          (skip-chars-forward "^ ")
          (when (< (point) (+ line-start col))
            (setq idx (1+ idx)))
          (skip-chars-forward " "))
        idx))))

;;; Queries

(defun sqlite-ui-execute-query (query)
  "Execute QUERY."
  (interactive "sSQL: ")
  (condition-case err
      (progn
        (sqlite-execute sqlite-ui--db query)
        (sqlite-ui-refresh)
        (message "Query executed"))
    (error (message "Error: %s" (error-message-string err)))))

(defun sqlite-ui-compose-query ()
  "Compose query in separate buffer."
  (interactive)
  (let ((db-buffer (current-buffer))
        (query-buffer (get-buffer-create "*SQLite Query*")))
    (pop-to-buffer query-buffer)
    (erase-buffer)
    (insert "-- SQL Query\n-- Press C-c C-c to execute\n\n")
    (local-set-key (kbd "C-c C-c")
                   (lambda ()
                     (interactive)
                     (let ((query (buffer-substring-no-properties
                                  (point-min) (point-max))))
                       (with-current-buffer db-buffer
                         (sqlite-ui-execute-query query))
                       (quit-window t))))
    (goto-char (point-max))))

(provide 'sqlite-ui)
;;; sqlite-ui.el ends here
