;;; loc.el --- High-performance, gorgeous native line of code counter -*- lexical-binding: t; -*-

;; Author: Laluxx
;; Version: 0.0.1
;; Package-Requires: ((emacs "26.1") (cl-lib "0.5"))
;; Keywords: tools, convenience, development
;; URL: https://github.com/laluxx/loc

;;; Commentary:

;; `loc' is a feature-complete line-of-code tracking system written entirely
;; from scratch in idiomatic Emacs Lisp. It matches the multi-metrics engine
;; of specialized CLI utilities like cloc, separating Blank lines, Comments,
;; and physical Source Code.
;;
;; Features a custom-rendered text user interface (TUI) utilizing structural
;; box-drawing glyphs, multi-layered sort configurations, and full syntax mapping
;; for over 20 development contexts.

;;; Code:

(require 'cl-lib)

(defgroup loc nil
  "Advanced native line of code counting and analytics dashboard."
  :group 'tools
  :prefix "loc-")

;;; Customization & Flags (The "cloc" flag equivalents)

(defcustom loc-exclude-regexp "\\.git/\\|\\.elc$\\|node_modules/\\|__pycache__/\\|\\.min\\.js$"
  "Regexp pattern identifying files or directories to completely ignore."
  :type 'regexp
  :group 'loc)

(defcustom loc-include-languages nil
  "List of specific language names to exclusively count (e.g., '(\"Python\" \"Rust\")).
If nil, all detected languages are processed."
  :type '(repeat string)
  :group 'loc)

(defcustom loc-show-file-breakdown t
  "When non-nil, renders an explicit file-by-file metrics log below the summary."
  :type 'boolean
  :group 'loc)

(defcustom loc-sort-by 'code
  "Metric used to sort the primary language summary dashboard.
Valid targets are `code', `comment', `blank', `files', or `language'."
  :type '(choice (const :tag "Code Lines" code)
                 (const :tag "Comment Lines" comment)
                 (const :tag "Blank Lines" blank)
                 (const :tag "File Count" files)
                 (const :tag "Language Alphabetical" language))
  :group 'loc)

;;; Faces (The TUI Theme Canvas)

(defface loc-tui-border
  '((t :inherit font-lock-comment-face :weight normal))
  "Face applied to structural TUI borders and box-drawing lines."
  :group 'loc)

(defface loc-tui-header
  '((t :inherit font-lock-keyword-face :weight bold))
  "Face used for table headers and section labels."
  :group 'loc)

(defface loc-tui-title
  '((t :inherit font-lock-function-name-face :weight bold :height 1.1))
  "Face applied to the main HUD banner headline."
  :group 'loc)

(defface loc-tui-total
  '((t :inherit font-lock-warning-face :weight bold))
  "Face used to emphasize bottom summary aggregates.")

;;; The Language Core Map

(defvar loc-language-registry
  '(("el"    . (:name "Emacs Lisp" :line "^\\s-*;"   :b-start nil    :b-end nil))
    ("py"    . (:name "Python"     :line "^\\s-*#"   :b-start "^\\s-*\"\"\"" :b-end "\"\"\""))
    ("c"     . (:name "C"          :line "^\\s-*//"  :b-start "/\\*"  :b-end "\\*/"))
    ("h"     . (:name "C Header"   :line "^\\s-*//"  :b-start "/\\*"  :b-end "\\*/"))
    ("cpp"   . (:name "C++"        :line "^\\s-*//"  :b-start "/\\*"  :b-end "\\*/"))
    ("hpp"   . (:name "C++ Header" :line "^\\s-*//"  :b-start "/\\*"  :b-end "\\*/"))
    ("rs"    . (:name "Rust"       :line "^\\s-*//"  :b-start "/\\*"  :b-end "\\*/"))
    ("go"    . (:name "Go"         :line "^\\s-*//"  :b-start "/\\*"  :b-end "\\*/"))
    ("js"    . (:name "JavaScript" :line "^\\s-*//"  :b-start "/\\*"  :b-end "\\*/"))
    ("ts"    . (:name "TypeScript" :line "^\\s-*//"  :b-start "/\\*"  :b-end "\\*/"))
    ("tsx"   . (:name "TypeScript JSX" :line "^\\s-*//" :b-start "/\\*" :b-end "\\*/"))
    ("java"  . (:name "Java"       :line "^\\s-*//"  :b-start "/\\*"  :b-end "\\*/"))
    ("rb"    . (:name "Ruby"       :line "^\\s-*#"   :b-start "=begin" :b-end "=end"))
    ("sh"    . (:name "Shell"      :line "^\\s-*#"   :b-start nil    :b-end nil))
    ("zsh"   . (:name "Shell"      :line "^\\s-*#"   :b-start nil    :b-end nil))
    ("html"  . (:name "HTML"       :line nil         :b-start ""))
    ("css"   . (:name "CSS"        :line nil         :b-start "/\\*"  :b-end "\\*/"))
    ("md"    . (:name "Markdown"   :line nil         :b-start nil    :b-end nil))
    ("json"  . (:name "JSON"       :line nil         :b-start nil    :b-end nil))
    ("yaml"  . (:name "YAML"       :line "^\\s-*#"   :b-start nil    :b-end nil))
    ("yml"   . (:name "YAML"       :line "^\\s-*#"   :b-start nil    :b-end nil))
    ("sql"   . (:name "SQL"        :line "^\\s-*--"  :b-start "/\\*"  :b-end "\\*/")))
  "Comprehensive alist mapping file extensions to code syntax definition plists.")

;;; The Processing Pipeline

(defun loc--identify-lang (filepath)
  "Resolve the language details plist for FILEPATH. Returns fallback if unmapped."
  (let* ((ext (file-name-extension filepath))
         (match (cdr (assoc ext loc-language-registry))))
    (or match '(:name "Plain Text/Unknown" :line nil :b-start nil :b-end nil))))

(defun loc--analyze-file (filepath lang-def)
  "Parse FILEPATH line-by-line using syntax rules specified in LANG-DEF.
Returns a list containing: (blank-lines comment-lines source-code-lines)."
  (let ((blanks 0)
        (comments 0)
        (code 0)
        (line-comment (plist-get lang-def :line))
        (block-start (plist-get lang-def :b-start))
        (block-end (plist-get lang-def :b-end))
        (in-block-state nil))
    (with-temp-buffer
      (insert-file-contents filepath)
      (goto-char (point-min))
      (while (not (eobp))
        (let ((line (buffer-substring-no-properties (line-beginning-position) (line-end-position))))
          (cond
           ;; 1. Check for empty space lines
           ((string-match-p "^\\s-*$" line)
            (cl-incf blanks))

           ;; 2. Currently trapped in a multi-line comment block
           (in-block-state
            (cl-incf comments)
            (when (and block-end (string-match-p block-end line))
              (setq in-block-state nil)))

           ;; 3. Check for starting trigger of multi-line block comments
           ((and block-start (string-match-p block-start line))
            (cl-incf comments)
            (unless (and block-end (string-match-p block-end line))
              (setq in-block-state t)))

           ;; 4. Check for single line comments
           ((and line-comment (string-match-p line-comment line))
            (cl-incf comments))

           ;; 5. Pure source execution code line
           (t
            (cl-incf code))))
        (forward-line 1)))
    (list blanks comments code)))

(defun loc--gather-project-data (root-dir)
  "Traverse ROOT-DIR generating list records of raw analytics data."
  (let ((raw-file-records '()))
    (dolist (file (directory-files-recursively root-dir ""))
      (unless (string-match-p loc-exclude-regexp file)
        (when (file-readable-p file)
          (let* ((lang-def (loc--identify-lang file))
                 (lang-name (plist-get lang-def :name)))
            (when (or (null loc-include-languages)
                      (member lang-name loc-include-languages))
              (let ((metrics (loc--analyze-file file lang-def)))
                (push (list :file file
                            :lang lang-name
                            :blank (nth 0 metrics)
                            :comment (nth 1 metrics)
                            :code (nth 2 metrics))
                      raw-file-records)))))))
    raw-file-records))

;;;TUI Layout Architecture Engine

(defun loc--insert-styled (text face)
  "Helper function to print TEXT applying proper FACE styling."
  (let ((start (point)))
    (insert text)
    (add-face-property start (point) face)))

(defun loc--render-tui-hud (dir-path files-count)
  "Render top-level executive HUD panels."
  (loc--insert-styled "┌────────────────────────────────────────────────────────────────────────┐\n" 'loc-tui-border)
  (loc--insert-styled "│ " 'loc-tui-border)
  (loc--insert-styled (format "LOC METRICS ENGINE v1.0.0 - Project Scan Dashboard" ) 'loc-tui-title)
  (let ((padding (- 71 (length "LOC METRICS ENGINE v1.0.0 - Project Scan Dashboard"))))
    (insert (make-string padding ?\s)))
  (loc--insert-styled "│\n" 'loc-tui-border)
  (loc--insert-styled "└────────────────────────────────────────────────────────────────────────┘\n" 'loc-tui-border)
  (insert "  Target Directory : ")(loc--insert-styled dir-path 'font-lock-constant-face)(insert "\n")
  (insert "  Tracked Footprint: ")(loc--insert-styled (format "%d valid matches\n\n" files-count) 'font-lock-string-face))

(defun loc--sort-matrix (matrix)
  "Sort language MATRIX according to `loc-sort-by' setting configurations."
  (sort matrix
        (lambda (a b)
          (cond
           ((eq loc-sort-by 'language) (string< (car a) (car b)))
           ((eq loc-sort-by 'files)    (> (nth 1 a) (nth 1 b)))
           ((eq loc-sort-by 'blank)    (> (nth 2 a) (nth 2 b)))
           ((eq loc-sort-by 'comment)  (> (nth 3 a) (nth 3 b)))
           (t                          (> (nth 4 a) (nth 4 b)))))))

(defun loc--build-dashboard-buffer (raw-data target-dir)
  "Construct the TUI terminal interface matrix using computed RAW-DATA."
  (let ((buf (get-buffer-create "*loc-dashboard*"))
        (lang-table '()) ; Structure: (lang files blank comment code)
        (tot-files 0) (tot-blank 0) (tot-comment 0) (tot-code 0))

    ;; Compile summary data arrays
    (dolist (rec raw-data)
      (let* ((l (plist-get rec :lang))
             (existing (assoc l lang-table)))
        (cl-incf tot-files)
        (cl-incf tot-blank (plist-get rec :blank))
        (cl-incf tot-comment (plist-get rec :comment))
        (cl-incf tot-code (plist-get rec :code))
        (if existing
            (let ((cell (cdr existing)))
              (cl-incf (nth 0 cell))
              (cl-incf (nth 1 cell) (plist-get rec :blank))
              (cl-incf (nth 2 cell) (plist-get rec :comment))
              (cl-incf (nth 3 cell) (plist-get rec :code)))
          (push (list l 1 (plist-get rec :blank)) lang-table)
          (setcdr (cdr (assoc l lang-table)) (list (plist-get rec :comment) (plist-get rec :code))))))

    (with-current-buffer buf
      (let ((inhibit-read-only t))
        (erase-buffer)
        (loc-mode)

        ;; Draw the HUD Panel
        (loc--render-tui-hud target-dir tot-files)

        ;; Draw Language Summary Block
        (loc--insert-styled "  LANGUAGE DISTRIBUTION SUMMARY\n" 'loc-tui-header)
        (loc--insert-styled "  ├──────────────────────────────┬─────────┬───────────┬───────────┬───────────┤\n" 'loc-tui-border)
        (loc--insert-styled "  │ Language                     │ Files   │ Blank     │ Comment   │ Code      │\n" 'loc-tui-header)
        (loc--insert-styled "  ├──────────────────────────────┼─────────┼───────────┼───────────┼───────────┤\n" 'loc-tui-border)

        (dolist (row (loc--sort-matrix lang-table))
          (insert "  │ ")
          (loc--insert-styled (format "%-28s" (car row)) 'font-lock-variable-name-face)
          (insert (format " │ %7d │ %9d │ %9d │ %9d │\n"
                          (nth 1 row) (nth 2 row) (nth 3 row) (nth 4 row))))

        (loc--insert-styled "  ├──────────────────────────────┼─────────┼───────────┼───────────┼───────────┤\n" 'loc-tui-border)
        (insert "  │ ")
        (loc--insert-styled "TOTALS                         " 'loc-tui-total)
        (loc--insert-styled (format "│ %7d │ %9d │ %9d │ %9d │\n" tot-files tot-blank tot-comment tot-code) 'loc-tui-total)
        (loc--insert-styled "  └──────────────────────────────┴─────────┴───────────┴───────────┴───────────┘\n\n" 'loc-tui-border)

        ;; Optional detailed files break out tracker
        (when (and loc-show-file-breakdown raw-data)
          (loc--insert-styled "  FILE BREAKDOWN GRANULARITY LOG\n" 'loc-tui-header)
          (loc--insert-styled "  ├──────────────────────────────────────────────────────┬───────────┬───────────┬───────────┤\n" 'loc-tui-border)
          (loc--insert-styled "  │ Target File Path                                     │ Blank     │ Comment   │ Code      │\n" 'loc-tui-header)
          (loc--insert-styled "  ├──────────────────────────────────────────────────────┼───────────┼───────────┼───────────┤\n" 'loc-tui-border)
          (dolist (file-rec (sort raw-data (lambda (x y) (> (plist-get x :code) (plist-get y :code)))))
            (let* ((f-path (file-relative-name (plist-get file-rec :file) target-dir))
                   (short-path (if (> (length f-path) 52) (concat "..." (substring f-path -49)) f-path)))
              (insert "  │ ")
              (loc--insert-styled (format "%-52s" short-path) 'font-lock-string-face)
              (insert (format " │ %9d │ %9d │ %9d │\n"
                              (plist-get file-rec :blank) (plist-get file-rec :comment) (plist-get file-rec :code)))))
          (loc--insert-styled "  └──────────────────────────────────────────────────────┴───────────┴───────────┴───────────┘\n" 'loc-tui-border)))

      (setq buffer-read-only t))
    (switch-to-buffer buf)))

;;; Major Mode Specification Definition

(defvar loc-mode-map
  (let ((map (make-sparse-keymap)))
    (define-key map (kbd "q") 'quit-window)
    (define-key map (kbd "g") 'revert-buffer)
    map)
  "Keymap configuration stack used inside custom interactive `loc-mode'.")

(define-derived-mode loc-mode special-mode "LOC Dashboard"
  "Major TUI layout mode rendering code structure analytics summary tables.
\\{loc-mode-map}"
  (setq-local revert-buffer-function
              (lambda (&rest _) (loc default-directory)))
  (setq buffer-read-only t))

;;;###autoload
(defun loc (directory)
  "Analyze structural code configurations for all files within DIRECTORY.
Calculates clean distributions displaying complex layouts inside a custom TUI panel."
  (interactive "DDirectory to scan: ")
  (let* ((clean-path (expand-file-name directory))
         (processed-dataset (loc--gather-project-data clean-path)))
    if processed-dataset
        (loc--build-dashboard-buffer processed-dataset clean-path)
      (message "LOC Notification: No matching source files discovered under criteria settings.")))

(provide 'loc)
;;; loc.el ends here
