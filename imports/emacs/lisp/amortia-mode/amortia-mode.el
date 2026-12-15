;;; amortia-mode.el --- Major mode for Amortia functional programming language -*- lexical-binding: t; -*-

;; Copyright (C) 2024 Laluxx

;; Author: Laluxx
;; Version: 0.1.0
;; Package-Requires: ((emacs "25.1"))
;; Keywords: languages
;; URL: https://github.com/laluxx/amortia

;;; Commentary:

;; This package provides a major mode for editing Amortia source files (.amor).
;; Amortia is a functional programming language that compiles to Erlang/BEAM.
;;
;; Features:
;; - Syntax highlighting for keywords, functions, types, and literals
;; - Automatic compilation on save
;; - Smart indentation (4 spaces for clauses, 2 for docstrings)
;; - Comment handling
;;
;;   ;; Optionally customize the compiler path
;;   (setq amortia-compiler-path "/path/to/amortia")

;;; Code:

(require 'rx)

;;; Customization

(defgroup amortia nil
  "Major mode for editing Amortia source files."
  :prefix "amortia-"
  :group 'languages)

(defcustom amortia-compiler-path "amortia"
  "Path to the Amortia compiler executable."
  :type 'string
  :group 'amortia)

(defcustom amortia-compile-on-save t
  "Whether to automatically compile .amor files on save."
  :type 'boolean
  :group 'amortia)

(defcustom amortia-indent-offset 4
  "Number of spaces for each indentation level in clauses."
  :type 'integer
  :group 'amortia)

(defcustom amortia-docstring-indent 2
  "Number of spaces for docstring indentation."
  :type 'integer
  :group 'amortia)

;;; Syntax highlighting

(defconst amortia-keywords
  '("defn" "error" "display" "halt" "map" "when")
  "Amortia language keywords.")

(defun amortia--in-docstring-p ()
  "Return non-nil if point is inside a docstring.
A docstring is a string literal that appears immediately after the opening brace."
  (save-excursion
    (let ((orig-point (point)))
      (beginning-of-line)
      (skip-chars-forward " \t")
      (and (looking-at "\"")
           (save-excursion
             ;; Search backward for opening brace
             (when (re-search-backward "{" nil t)
               (forward-char)
               (skip-chars-forward " \t\n")
               ;; Check if we're at a string and it contains our original point
               (and (looking-at "\"")
                    (let ((string-start (point)))
                      (condition-case nil
                          (progn
                            (forward-sexp)
                            (>= (point) orig-point))
                        (error nil))))))))))

(defun amortia--match-docstring (limit)
  "Match docstrings up to LIMIT.
A docstring is a string that is the first thing after an opening brace."
  (let (found)
    (while (and (not found)
                (re-search-forward "\"\\(?:[^\"\\]\\|\\\\.\\)*\"" limit t))
      (let ((string-end (point)))
        (save-excursion
          (goto-char (match-beginning 0))
          ;; Skip backward over whitespace and newlines
          (skip-chars-backward " \t\n\r")
          ;; Check if we're right after a {
          (when (and (> (point) (point-min))
                     (eq (char-before) ?{))
            (setq found t)))))
    found))

(defconst amortia-font-lock-keywords
  (let ((keywords-regexp (regexp-opt amortia-keywords 'words))
        (type-regexp "\\<[A-Z][a-zA-Z0-9_]*\\>"))
    `(
      ;; Keywords
      (,keywords-regexp . font-lock-keyword-face)

      ;; Lambda operator (separate from keywords since it's a single character)
      ("\\\\" . font-lock-keyword-face)  ; <-- Add this line
      
      
      ;; Function definition names
      (,(rx "defn" (+ space) (group (+ (or (syntax word) (char "_")))))
       1 font-lock-function-name-face)
      
      ;; Type signature operator
      ("::" . font-lock-type-face)
      
      ;; Type constructors (capitalized identifiers)
      (,type-regexp . font-lock-type-face)
      
      ;; Arrow in clauses and types
      ("->" . font-lock-keyword-face)
      
      ;; Type variables (single lowercase letters in type context)
      (,(rx "::" (* nonl) (group (in "a-z")))
       1 font-lock-variable-name-face)
      
      ;; Docstrings - check BEFORE regular strings
      (amortia--match-docstring (0 font-lock-doc-face t))
      
      ;; String literals (regular strings, not docstrings)
      (,(rx "\"" (* (or (not (any "\"" "\\")) (seq "\\" anything))) "\"")
       . font-lock-string-face)
      
      ;; Numeric literals
      (,(rx symbol-start (+ digit) symbol-end)
       . font-lock-constant-face)
      
      ;; Atoms (lowercase identifiers after 'error' or in specific contexts)
      (,(rx "error" (+ space) (group (+ (or (syntax word) (char "_")))))
       1 font-lock-constant-face)
      
      ;; Wildcards
      ("\\<_\\>" . font-lock-variable-name-face)
      ))
  "Font lock keywords for Amortia mode.")

;;; Syntax table

(defvar amortia-mode-syntax-table
  (let ((table (make-syntax-table)))
    ;; Comments: -- to end of line
    (modify-syntax-entry ?- ". 12" table)
    (modify-syntax-entry ?\n ">" table)
    
    ;; Block comments: {- ... -}
    (modify-syntax-entry ?{ "(}1nb" table)
    (modify-syntax-entry ?} "){4nb" table)
    (modify-syntax-entry ?- ". 123" table)
    
    ;; Strings
    (modify-syntax-entry ?\" "\"" table)
    (modify-syntax-entry ?\\ "\\" table)
    
    ;; Operators and punctuation
    (modify-syntax-entry ?: "." table)
    (modify-syntax-entry ?| "." table)
    (modify-syntax-entry ?> "." table)
    (modify-syntax-entry ?< "." table)
    (modify-syntax-entry ?= "." table)
    
    ;; Brackets
    (modify-syntax-entry ?\[ "(]" table)
    (modify-syntax-entry ?\] ")[" table)
    (modify-syntax-entry ?\{ "(}" table)
    (modify-syntax-entry ?\} "){" table)
    (modify-syntax-entry ?\( "()" table)
    (modify-syntax-entry ?\) ")(" table)
    
    table)
  "Syntax table for Amortia mode.")

;;; Indentation

(defun amortia--in-string-p ()
  "Return non-nil if point is inside a string literal."
  (nth 3 (syntax-ppss)))

(defun amortia--line-starts-docstring-p ()
  "Return non-nil if current line starts a docstring (first line of docstring)."
  (save-excursion
    (beginning-of-line)
    (skip-chars-forward " \t")
    (and (looking-at "\"")
         (save-excursion
           ;; Check if this is right after an opening brace
           (skip-chars-backward " \t\n")
           (and (> (point) (point-min))
                (progn (backward-char) (looking-at "{")))))))

(defun amortia--in-multiline-docstring-p ()
  "Return non-nil if point is in a continuation line of a multiline docstring."
  (save-excursion
    (beginning-of-line)
    (and (amortia--in-string-p)
         (not (amortia--line-starts-docstring-p)))))

(defun amortia-indent-line ()
  "Indent current line as Amortia code.
Docstring first line: 2 spaces
Docstring continuation lines: 0 spaces
Clauses: 4 spaces
Closing brace: 0 spaces"
  (interactive)
  (let ((indent-col 0))
    (save-excursion
      (beginning-of-line)
      (cond
       ;; Continuation of multiline docstring
       ((amortia--in-multiline-docstring-p)
        (setq indent-col 0))
       
       ;; First line of docstring
       ((amortia--line-starts-docstring-p)
        (setq indent-col amortia-docstring-indent))
       
       ;; Closing brace
       ((looking-at "^[ \t]*}")
        (setq indent-col 0))
       
       ;; Inside function body (clauses after docstring)
       ((save-excursion
          (and (re-search-backward "[{}]" nil t)
               (looking-at "{")))
        (setq indent-col amortia-indent-offset))
       
       ;; Default: no indent
       (t (setq indent-col 0))))
    
    ;; Apply indentation
    (let ((cur-indent (current-indentation))
          (point-offset (- (current-column) (current-indentation))))
      (indent-line-to indent-col)
      ;; Preserve relative position in line
      (when (> point-offset 0)
        (move-to-column (+ indent-col point-offset))))))

;;; Compilation

(defun amortia--find-compiler ()
  "Find the Amortia compiler executable.
First check if amortia-compiler-path is set to an actual executable,
otherwise just return the configured path and let call-process handle the error."
  (or (when (executable-find amortia-compiler-path)
        amortia-compiler-path)
      amortia-compiler-path))

(defun amortia-compile-buffer ()
  "Compile the current Amortia buffer silently."
  (interactive)
  (when (buffer-file-name)
    (let* ((source-file (buffer-file-name))
           (compiler (amortia--find-compiler))
           (default-directory (file-name-directory source-file)))
      (save-buffer)
      (let ((result (with-temp-buffer
                      (cons (call-process compiler nil t nil source-file)
                            (buffer-string)))))
        (unless (zerop (car result))
          (let ((output (cdr result)))
            ;; Only show errors
            (with-current-buffer (get-buffer-create "*Amortia Compilation*")
              (setq buffer-read-only nil)
              (erase-buffer)
              (insert output)
              (compilation-mode)
              (setq buffer-read-only t)
              (goto-char (point-min)))
            (display-buffer "*Amortia Compilation*")))))))

(defun amortia--after-save-hook ()
  "Compile Amortia file after saving, if enabled."
  (when (and amortia-compile-on-save
             (eq major-mode 'amortia-mode))
    (amortia-compile-buffer)))

;;; Mode definition

(defvar amortia-mode-map
  (let ((map (make-sparse-keymap)))
    (define-key map (kbd "C-c C-c") #'amortia-compile-buffer)
    map)
  "Keymap for Amortia mode.")

;;;###autoload
(define-derived-mode amortia-mode prog-mode "Amortia"
  "Major mode for editing Amortia source files.

\\{amortia-mode-map}"
  :syntax-table amortia-mode-syntax-table
  
  ;; Comments
  (setq-local comment-start "-- ")
  (setq-local comment-end "")
  (setq-local comment-start-skip "--+\\s-*")
  (setq-local comment-use-syntax t)
  
  ;; Font lock
  (setq-local font-lock-defaults '(amortia-font-lock-keywords))
  
  ;; Indentation
  (setq-local indent-line-function #'amortia-indent-line)
  (setq-local tab-width amortia-indent-offset)
  
  ;; Electric indent
  (setq-local electric-indent-chars
              (append "{}[]\"" electric-indent-chars))
  
  ;; Compilation on save
  (add-hook 'after-save-hook #'amortia--after-save-hook nil t))

;;;###autoload
(add-to-list 'auto-mode-alist '("\\.amor\\'" . amortia-mode))

(provide 'amortia-mode)

;;; amortia-mode.el ends here
