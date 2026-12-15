;;; tsv-mode.el --- High-performance interactive grid browser for TSV files -*- lexical-binding: t; -*-

;; Author: Laluxx
;; Version: 0.0.1
;; Package-Requires: ((emacs "26.1") (cl-lib "0.5"))
;; Keywords: files, tools, convenience
;; URL: https://github.com/laluxx/tsv-mode

;;; Commentary:

;; `tsv-mode' transforms flat, hard-to-read tab-separated values (TSV) files
;; into a beautiful, highly interactive spreadsheet-style TUI interface.
;;
;; Features:
;; - Dynamic auto-width adjustment matched to column text size boundaries.
;; - Type-aware automatic sorting (smart detection of numeric vs alphabetical rows).
;; - Real-time regular expression pattern filtering directly across the active buffer view.
;; - Full zebra-striping visual themes utilizing modern Emacs text face engines.

;;; TODO [0/1]
; - [ ] Make the filtering fast
; - [ ] With C-c C-c toggle between text for and tabulation


;;; Code:

(require 'cl-lib)
(require 'tabulated-list)

(defgroup tsv-mode nil
  "Interactive spreadsheet view architecture for tab-separated data files."
  :group 'tools
  :prefix "tsv-mode-")

;;; Custom

(defcustom tsv-mode-has-header t
  "When non-nil, treat the first line of the TSV file as column labels."
  :type 'boolean
  :group 'tsv-mode)

(defcustom tsv-mode-column-padding 3
  "Number of blank padding spaces separating aligned structural columns."
  :type 'integer
  :group 'tsv-mode)

(defcustom tsv-mode-max-column-width 45
  "Maximum structural width cap allowed for a single column calculation."
  :type 'integer
  :group 'tsv-mode)

;;; Faces

(defface tsv-mode-header-face
  '((t :inherit font-lock-keyword-face :weight bold :underline t))
  "Face styling applied across top table column matrix headings."
  :group 'tsv-mode)

(defface tsv-mode-zebra-odd
  '((t :background "#1f232a" :extend t))
  "Background color tint overlay applied to odd data lines."
  :group 'tsv-mode)

(defface tsv-mode-zebra-even
  '((t :background "#282c34" :extend t))
  "Background color tint overlay applied to even data lines."
  :group 'tsv-mode)

(defface tsv-mode-meta-bar
  '((t :inherit font-lock-comment-face :weight bold :height 0.9))
  "Face used inside interactive operational status informational fields."
  :group 'tsv-mode)

(defface tsv-mode-section-separator
  '((t :background "#181a1f" :extend t))
  "Solid dark background replacing empty lines to visually divide sections."
  :group 'tsv-mode)

;;; Buffer Local Internal Memory State registers

(defvar-local tsv-mode--raw-headers nil
  "Internal listing vector capturing raw extracted table headers.")

(defvar-local tsv-mode--raw-data-rows nil
  "Internal list container containing all split records loaded from disk.")

(defvar-local tsv-mode--active-filter nil
  "Active regular expression pattern string filtering row renders.")

(defvar tsv-mode-search-history nil
  "Global history list preserving previous filter query strings.")
;;; Engine Core Processing Logic

(defun tsv-mode--parse-raw-buffer ()
  "Parse current raw text content streams splitting strings at tab thresholds.
Returns a list structure containing all split records."
  (let ((records '()))
    (save-excursion
      (goto-char (point-min))
      (while (not (eobp))
        (let ((line (buffer-substring-no-properties (line-beginning-position) (line-end-position))))
          (if (string-match-p "^[ \t]*$" line)
              (push 'section-break records)
            (push (split-string line "\t" nil) records)))
        (forward-line 1)))
    (nreverse records)))

(defun tsv-mode--calculate-widths (headers rows)
  "Scan HEADERS and ROWS to calculate ideal cell size matrices dynamically."
  (let* ((col-count (length headers))
         (widths (make-vector col-count 0)))
    ;; Check header boundaries first
    (dotimes (i col-count)
      (aset widths i (length (nth i headers))))
    ;; Check element text lengths across all rows data
    (dolist (row rows)
      (unless (eq row 'section-break)
        (dotimes (i col-count)
          (let ((cell-len (length (nth i row))))
            (when (> cell-len (aref widths i))
              (aset widths i cell-len))))))
    ;; Bound width results safely to user limit definitions
    (mapcar (lambda (w) (min tsv-mode-max-column-width w)) widths)))

(defun tsv-mode--smart-sorter (col-index)
  "Lexical functional generator supplying cell type-aware sort properties.
Evaluates dynamically via COL-INDEX matching alphanumeric configurations."
  (lambda (a b)
    (let ((val-a (aref (cadr a) col-index))
          (val-b (aref (cadr b) col-index)))
      (let ((num-a (string-to-number val-a))
            (num-b (string-to-number val-b)))
        ;; Perform mathematical comparisons if elements resolve as numbers
        (if (and (not (string= val-a "0")) (not (string= val-b "0"))
                 (not (string-match-p "[^0-9.]" val-a)) (not (string-match-p "[^0-9.]" val-b)))
            (< num-a num-b)
          (string< val-a val-b))))))

(defun tsv-mode--apply-view-render ()
  "Recompile visualization layers utilizing stored variables and filter hooks."
  (let ((formatted-entries '())
        (row-idx 0)
        (filter-str tsv-mode--active-filter)
        (format-vec tabulated-list-format))
    (let ((filter-terms (and filter-str (split-string filter-str "[ \t]+" t))))
      (dolist (row tsv-mode--raw-data-rows)
        (if (eq row 'section-break)
            ;; Render a solid dark separator line for structural breaks (hide during filtering)
            (unless filter-str
              (let ((sep-vec (make-vector (length tsv-mode--raw-headers) "")))
                (dotimes (i (length tsv-mode--raw-headers))
                  (let* ((col-width (cadr (aref format-vec i)))
                         (padded-val (truncate-string-to-width "" col-width nil ?\s)))
                    (aset sep-vec i (propertize padded-val 'face 'tsv-mode-section-separator))))
                (push (list 'separator sep-vec) formatted-entries)
                ;; Reset zebra striping on a new section to maintain consistent parity
                (setq row-idx 0)))
          ;; Normal row processing
          (let ((line-str (string-join row " "))
                (matches t))
            ;; Real-time space-separated fuzzy matching
            (when filter-terms
              (let ((terms filter-terms))
                (while (and terms matches)
                  (unless (string-match-p (regexp-quote (car terms)) line-str)
                    (setq matches nil))
                  (setq terms (cdr terms)))))
            (when matches
              (let ((row-vec (make-vector (length tsv-mode--raw-headers) ""))
                    (current-face (if (= (mod row-idx 2) 0) 'tsv-mode-zebra-even 'tsv-mode-zebra-odd)))
                (dotimes (i (length tsv-mode--raw-headers))
                  (let* ((cell-val (or (nth i row) ""))
                         (col-width (cadr (aref format-vec i)))
                         (padded-val (truncate-string-to-width cell-val col-width nil ?\s)))
                    ;; Add background zebra striping context tags onto padded cell strings
                    (aset row-vec i (propertize padded-val 'face current-face))))
                (push (list row-idx row-vec) formatted-entries)
                (cl-incf row-idx)))))))

    (setq tabulated-list-entries (nreverse formatted-entries))
    (tabulated-list-print t)
    (tsv-mode--render-status-hud)))

(defun tsv-mode--render-status-hud ()
  "Inject an informational operations control banner into header-line slots."
  (setq header-line-format
        (propertize
         (format "  TSV Grid Browser | Total Tracked Rows: %d | Filtering: %s | Keys: [/] Filter, [c] Clear, [s] Sort Header, [q] Close"
                 (length tabulated-list-entries)
                 (if tsv-mode--active-filter (format "\"%s\"" tsv-mode--active-filter) "None"))
         'face 'tsv-mode-meta-bar)))

;;; Interactive Command Hooks

(defun tsv-mode--minibuffer-post-command ()
  "Hook run after every keystroke in the minibuffer to update the TSV buffer."
  (with-minibuffer-selected-window
    (let ((input (minibuffer-contents)))
      (setq tsv-mode--active-filter (if (string-empty-p input) nil input))
      (tsv-mode--apply-view-render))))

(defun tsv-mode--minibuffer-setup ()
  "Configure local post-command hooks for live minibuffer feedback."
  (add-hook 'post-command-hook #'tsv-mode--minibuffer-post-command nil t))

;;; Interactive Command Hooks

(defun tsv-mode--minibuffer-post-command ()
  "Hook run after every keystroke in the minibuffer to update the TSV buffer."
  (let ((input (minibuffer-contents)))
    (with-minibuffer-selected-window
      (setq tsv-mode--active-filter (if (string-empty-p input) nil input))
      (tsv-mode--apply-view-render))))

(defun tsv-mode--minibuffer-setup ()
  "Configure local post-command hooks for live minibuffer feedback."
  (add-hook 'post-command-hook #'tsv-mode--minibuffer-post-command nil t))

(defun tsv-mode-set-filter ()
  "Launch an interactive, live-updating fuzzy search with memory."
  (interactive)
  (let ((initial (car tsv-mode-search-history))
        (old-filter tsv-mode--active-filter)
        (tsv-buf (current-buffer)))
    (condition-case nil
        (minibuffer-with-setup-hook #'tsv-mode--minibuffer-setup
          (read-from-minibuffer "Live Filter: " initial nil nil 'tsv-mode-search-history))
      (quit
       (with-current-buffer tsv-buf
         (setq tsv-mode--active-filter old-filter)
         (tsv-mode--apply-view-render))
       (abort-recursive-edit)))))

(defun tsv-mode-clear-filter ()
  "Flush active regex configuration guidelines completely resetting rendering loops."
  (interactive)
  (setq tsv-mode--active-filter nil)
  (tsv-mode--apply-view-render)
  (message "TSV Filter settings cleared successfully."))

(defun tsv-mode-next-category ()
  "Move cursor point to the next structural section separator."
  (interactive)
  (forward-line 1)
  (while (and (not (eobp))
              (not (eq (tabulated-list-get-id) 'separator)))
    (forward-line 1)))

(defun tsv-mode-prev-category ()
  "Move cursor point to the previous structural section separator."
  (interactive)
  (forward-line -1)
  (while (and (not (bobp))
              (not (eq (tabulated-list-get-id) 'separator)))
    (forward-line -1)))

;;; Keymaps and Initialization Targets

(defvar tsv-mode-map
  (let ((map (make-sparse-keymap)))
    (define-key map (kbd "/") 'tsv-mode-set-filter)
    (define-key map (kbd "1") 'tsv-mode-set-filter)
    (define-key map (kbd "c") 'tsv-mode-clear-filter)
    (define-key map (kbd "f") 'tsv-mode-next-category)
    (define-key map (kbd "b") 'tsv-mode-prev-category)
    (define-key map (kbd "q") 'quit-window)
    map)
  "Operational command routing keys for active `tsv-mode' buffers.")

;;;###autoload
(define-derived-mode tsv-mode tabulated-list-mode "TSV-Grid"
  "Major mode rendering flat TSV database arrays inside an interactive UI.
\\{tsv-mode-map}"
  (let* ((parsed-raw (tsv-mode--parse-raw-buffer))
         (headers (if tsv-mode-has-header
                      (car parsed-raw)
                    (mapcar (lambda (n) (format "Column-%d" n))
                            (number-sequence 1 (length (car parsed-raw))))))
         (data-rows (if tsv-mode-has-header (cdr parsed-raw) parsed-raw))
         (computed-widths (tsv-mode--calculate-widths headers data-rows))
         (format-vector (make-vector (length headers) nil)))

    ;; Set safe local processing parameters
    (setq-local tsv-mode--raw-headers headers)
    (setq-local tsv-mode--raw-data-rows data-rows)
    (setq-local tsv-mode--active-filter nil)
    (setq tabulated-list-padding tsv-mode-column-padding)

    ;; Compile structural Column format vectors dynamically
    (dotimes (i (length headers))
      (aset format-vector i (list (nth i headers)
                                  (nth i computed-widths)
                                  (tsv-mode--smart-sorter i))))

    (setq tabulated-list-format format-vector)
    (tabulated-list-init-header)

    ;; Render output layers
    (tsv-mode--apply-view-render)))

;;;###autoload
(add-to-list 'auto-mode-alist '("\\.tsv\\'" . tsv-mode))

(provide 'tsv-mode)
;;; tsv-mode.el ends here
