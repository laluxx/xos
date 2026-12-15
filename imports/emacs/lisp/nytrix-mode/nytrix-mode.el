;;; nytrix-mode.el --- Major mode for Nytrix programming language -*- lexical-binding: t; -*-

;; Copyright (C) 2025 Free Software Foundation, Inc.

;; Author: Laluxx
;; Maintainer: Laluxx
;; Version: 0.2.0
;; Package-Requires: ((emacs "26.1"))
;; Keywords: languages
;; URL: https://github.com/laluxx/nytrix-mode

;; This file is not part of GNU Emacs.

;; This program is free software; you can redistribute it and/or modify
;; it under the terms of the GNU General Public License as published by
;; the Free Software Foundation, either version 3 of the License, or
;; (at your option) any later version.

;; This program is distributed in the hope that it will be useful,
;; but WITHOUT ANY WARRANTY; without even the implied warranty of
;; MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
;; GNU General Public License for more details.

;; You should have received a copy of the GNU General Public License
;; along with this program.  If not, see <https://www.gnu.org/licenses/>.

;;; Commentary:

;; This package provides a major mode for editing the Nytrix programming language.
;; Nytrix is a compact, predictable programming language with minimal
;; runtime and a comprehensive standard library.

;; Features:
;; - Font lock
;; - Indentation
;; - Imenu integration for navigation with Marginalia annotations
;; - Electric pair mode support
;; - Automatic header statistics update
;; - Full nyf integration (lint, format, build, test, docs)
;; - Xref backend with standard library support
;; - Flycheck integration for on-the-fly syntax checking

;;; TODO: [3/12]
;; - [ ] `lsp' backend
;; - [ ] Correct indentation
;; - [ ] Make sure Sexpressions are set up in the symbols to work with kebab-case
;; - [ ] Kebab-case syntax highlighting
;; - [ ] Make the Xref backend work on a project (multi file)
;; - [ ] Predicate? syntax highlighting
;; - [X] Multi-line comments
;; - [X] `xref' backend
;; - [X] First line of Docstring annotation for functions in `imenu'
;; - [X] Compile using Nytrix and `compilation-mode'
;; - [X] Test using nyf and `compilation-mode'
;; - [X] Lint support with `compilation-mode'

;;; Code:

(require 'syntax)
(require 'font-lock)
(require 'compile)
(require 'flycheck nil t)
(require 'nytrix-repl nil t)

;;; Custom

(defgroup nytrix nil
  "Major mode for editing Nytrix code."
  :prefix "nytrix-"
  :group 'languages)

(defcustom nytrix-indent-offset 4
  "Number of spaces for each indentation step in Nytrix mode."
  :type 'integer
  :safe 'integerp
  :group 'nytrix)

(defcustom nytrix-interpreter "nytrix"
  "Path to the Nytrix interpreter."
  :type 'string
  :group 'nytrix)

(defcustom nytrix-formatter-program "nyf"
  "Path to the Nytrix formatter program."
  :type 'string
  :group 'nytrix)

(defcustom nytrix-format-on-save t
  "When non-nil, automatically format buffer on save using nyf."
  :type 'boolean
  :safe 'booleanp
  :group 'nytrix)

(defcustom nytrix-lint-on-save nil
  "When non-nil, automatically lint buffer on save using nyf."
  :type 'boolean
  :safe 'booleanp
  :group 'nytrix)

(defcustom nytrix-std-bundle-path "/usr/local/share/nytrix/std_bundle.ny"
  "Path to the Nytrix standard library bundle file."
  :type 'string
  :group 'nytrix)

(defcustom nytrix-flycheck-enabled t
  "When non-nil, automatically enable flycheck in nytrix-mode buffers."
  :type 'boolean
  :safe 'booleanp
  :group 'nytrix)

;;; Syntax table

(defvar nytrix-mode-syntax-table
  (let ((st (make-syntax-table)))
    ;; Operators
    (modify-syntax-entry ?+ "." st)
    (modify-syntax-entry ?- "." st)
    (modify-syntax-entry ?/ "." st)
    (modify-syntax-entry ?% "." st)
    (modify-syntax-entry ?< "." st)
    (modify-syntax-entry ?> "." st)
    (modify-syntax-entry ?& "." st)
    (modify-syntax-entry ?| "." st)
    (modify-syntax-entry ?! "." st)
    (modify-syntax-entry ?= "." st)
    (modify-syntax-entry ?* "." st)

    ;; Parentheses, brackets, braces
    (modify-syntax-entry ?\( "()" st)
    (modify-syntax-entry ?\) ")(" st)
    (modify-syntax-entry ?\[ "(]" st)
    (modify-syntax-entry ?\] ")[" st)
    (modify-syntax-entry ?\{ "(}" st)
    (modify-syntax-entry ?\} "){" st)

    ;; Strings
    (modify-syntax-entry ?\" "\"" st)
    (modify-syntax-entry ?\' "\"" st)
    (modify-syntax-entry ?\\ "\\" st)

    ;; Underscore is part of word
    (modify-syntax-entry ?_ "w" st)

    ;; Single-line comment: ;
    (modify-syntax-entry ?\; "<" st)
    (modify-syntax-entry ?\n ">" st)

    ;; Hash for shebang
    (modify-syntax-entry ?# "'" st)

    st)
  "Syntax table for `nytrix-mode'.")

;;; Font-lock keywords

(defconst nytrix-keywords
  '("fn" "if" "else" "while" "for" "in" "try" "catch"
    "defer" "goto" "lambda" "return" "break" "continue" "use"
    "define" "def" "const" "match" "otherwise" "undefined" "undef"
    "data" "module" "where")
  "Nytrix language keywords.")

(defconst nytrix-builtins
  '("print" "input" "len" "range" "map" "filter" "reduce"
    "zip" "enumerate" "type_of" "repr_of" "is_callable"
    "tuple" "list" "dict" "set"
    "load8" "load16" "load32" "load64"
    "store8" "store16" "store32" "store64"
    "malloc" "free" "set_idx" "get" "list_len" "list_clone" "sort"
    "rt_dlopen" "rt_dlsym" "rt_syscall")
  "Nytrix built-in functions.")

(defconst nytrix-constants
  '("true" "false" "nil")
  "Nytrix constants.")

(defconst nytrix-std-modules
  '("io" "fmt" "collections" "dict" "set" "queue" "heap"
    "str" "bytes" "char" "math" "logic" "iter" "itertools"
    "iterutils" "path" "fs" "os" "stat" "sys" "repr" "equal"
    "bar" "requests" "zcore" "reflect" "ffi" "mod")
  "Nytrix standard library modules.")

(defvar nytrix-font-lock-keywords
  `(;; Shebang on first line
    ("^#!.*$" . font-lock-comment-face)

    ;; Use statements with module paths
    ("\\<use\\s-+\\([A-Za-z_][A-Za-z0-9_.]*\\)"
     (1 font-lock-type-face))

    ;; Use statements with module paths - names
    ("\\<use\\s-+\\([A-Za-z_][A-Za-z0-9_]*\\(?:\\.[A-Za-z_][A-Za-z0-9_]*\\)*\\)"
     (1 font-lock-type-face))

    ;; Module declarations
    ("\\<module\\s-+\\([A-Z][A-Za-z0-9_]*\\)"
     (1 font-lock-type-face))

    ;; Module exports (what comes in parentheses after module name)
    ("\\<module\\s-+[A-Z][A-Za-z0-9_]*\\s-*(\\([^)]*\\))"
     (1 '(:inherit font-lock-type-face) keep))

    ;; Multi-line comments ;* ... *;
    (nytrix--match-multiline-comment (0 font-lock-comment-face t))

    ;; Docstrings (handled by syntactic face function)
    (nytrix--match-docstring (0 'font-lock-doc-face t))

    ;; Data type definitions - type name after 'data'
    ("\\<data\\s-+\\([A-Z][A-Za-z0-9_]*\\)" 1 font-lock-type-face)

    ;; Union/struct variant names (capitalized names after | or at start of data body)
    ("\\(?:^\\s-*|\\s-*\\|{\\s-*\\)\\([A-Z][A-Za-z0-9_]*\\)\\s-*{" 1 font-lock-type-face)

    ;; Type annotations - highlight the type after ::
    ("::\\s-*\\([A-Z][A-Za-z0-9_]*\\|i32\\|i64\\|f32\\|f64\\|Int\\|Float\\|Bool\\|Char\\|String\\|List\\|Dict\\|Set\\)"
     (1 font-lock-type-face))

    ;; Type annotations - highlight the :: operator itself
    ("::" . font-lock-variable-name-face)

    ;; Primitive types in type annotations
    ("\\<\\(i32\\|i64\\|f32\\|f64\\|String\\|List\\|Dict\\|Set\\)\\>" . font-lock-type-face)

    ;; Keywords
    (,(regexp-opt nytrix-keywords 'words) . font-lock-keyword-face)

    ;; Constants
    (,(regexp-opt nytrix-constants 'words) . font-lock-constant-face)

    ;; Built-in functions
    (,(regexp-opt nytrix-builtins 'words) . font-lock-builtin-face)

    ;; Standard library modules
    (,(concat "\\<\\(" (regexp-opt nytrix-std-modules) "\\)\\.")
     1 font-lock-type-face)

    ;; Function definitions
    ("\\<fn\\s-+\\([A-Za-z_][A-Za-z0-9_]*\\)" 1 font-lock-function-name-face)

    ;; Function calls
    ("\\<\\([A-Za-z_][A-Za-z0-9_]*\\)\\s-*(" 1 font-lock-function-name-face)

    ;; Method calls
    ("\\.\\([A-Za-z_][A-Za-z0-9_]*\\)\\s-*(" 1 font-lock-function-name-face)

    ;; Numbers
    ("\\<0[xX][0-9A-Fa-f]+\\>" . font-lock-constant-face)
    ("\\<0[oO][0-7]+\\>" . font-lock-constant-face)
    ("\\<0[bB][01]+\\>" . font-lock-constant-face)
    ("\\<[0-9]+\\.[0-9]*\\(?:[eE][+-]?[0-9]+\\)?\\>" . font-lock-constant-face)
    ("\\<\\.[0-9]+\\(?:[eE][+-]?[0-9]+\\)?\\>" . font-lock-constant-face)
    ("\\<[0-9]+[eE][+-]?[0-9]+\\>" . font-lock-constant-face)
    ("\\<[0-9]+\\>" . font-lock-constant-face)

    ;; Regular strings (non-docstrings)
    ("\"\\(?:[^\"\\]\\|\\\\.\\)*\"" . font-lock-string-face)
    ("'\\(?:[^'\\]\\|\\\\.\\)*'" . font-lock-string-face)

    ;; Labels (for goto)
    ("^\\s-*\\([A-Za-z_][A-Za-z0-9_]*\\):" 1 font-lock-constant-face))
  "Font lock keywords for Nytrix mode.")

(defun nytrix--match-multiline-comment (limit)
  "Match multi-line comments ;* ... *; for font-lock up to LIMIT."
  (when (re-search-forward ";\\*" limit t)
    (let ((start (match-beginning 0)))
      (if (re-search-forward "\\*;" limit t)
          (progn
            (set-match-data (list start (point)))
            t)
        ;; Unclosed comment - match to end of search
        (set-match-data (list start limit))
        (goto-char limit)
        t))))

(defun nytrix--match-docstring (limit)
  "Match docstrings for font-lock up to LIMIT.
A docstring is a string literal that appears as the first
non-whitespace/comment token after a function's opening brace."
  (catch 'found
    (while (re-search-forward "\\<fn\\>" limit t)
      (when (re-search-forward "{" limit t)
        (let ((brace-pos (match-beginning 0)))
          (save-excursion
            (goto-char (1+ brace-pos))
            (skip-chars-forward " \t\n")
            ;; Skip comments
            (while (looking-at ";.*$")
              (forward-line 1)
              (skip-chars-forward " \t\n"))
            ;; Check if we're at a string
            (when (looking-at "\"\\(?:[^\"\\]\\|\\\\.\\)*\"")
              (set-match-data (list (match-beginning 0) (match-end 0)))
              (goto-char (match-end 0))
              (throw 'found t))))))))

(defun nytrix--syntactic-face (ppss)
  "Return syntactic face for position with parse state PPSS."
  (cond
   ((nth 3 ppss)  ; In string
    (if (save-excursion
          (goto-char (nth 8 ppss))
          (nytrix--is-docstring-start-p))
        'font-lock-doc-face
      'font-lock-string-face))
   ((nth 4 ppss) 'font-lock-comment-face)
   (t nil)))

(defun nytrix--is-docstring-start-p ()
  "Return non-nil if point is at the start of a docstring."
  (save-excursion
    (skip-chars-backward " \t\n")
    ;; Skip comments
    (while (and (not (bobp))
                (save-excursion
                  (beginning-of-line)
                  (looking-at "^[ \t]*;")))
      (forward-line -1)
      (end-of-line)
      (skip-chars-backward " \t"))
    (and (eq (char-before) ?{)
         (save-excursion
           (backward-char)
           (skip-chars-backward " \t\n")
           (skip-chars-backward "^[:space:]")
           (looking-back "\\<fn\\s-+\\(?:\\sw\\|\\s_\\)+"
                         (line-beginning-position -3))))))

;;; Indentation

(defun nytrix-indent-line ()
  "Indent current line as Nytrix code."
  (interactive)
  (let* ((indent (nytrix-calculate-indentation)))
    (when indent
      (save-excursion
        (beginning-of-line)
        (skip-chars-forward " \t")
        (let ((shift (- indent (current-column))))
          (when (not (zerop shift))
            (indent-line-to indent))))
      (when (< (current-column) indent)
        (move-to-column indent)))))

(defun nytrix-calculate-indentation ()
  "Calculate the indentation for the current line."
  (save-excursion
    (beginning-of-line)
    (let ((ppss (syntax-ppss)))
      (cond
       ;; Inside a string (docstring)
       ((nth 3 ppss)
        (if (nytrix--in-docstring-p)
            (current-indentation)
          (current-indentation)))

       ;; Line starts with closing brace
       ((looking-at "^[ \t]*}")
        (nytrix--closing-brace-indent))

       ;; First line in buffer
       ((bobp) 0)

       ;; Default: calculate based on previous line
       (t (nytrix--default-indent))))))

(defun nytrix--in-docstring-p ()
  "Return non-nil if point is in a docstring."
  (save-excursion
    (let ((ppss (syntax-ppss)))
      (when (nth 3 ppss)
        (goto-char (nth 8 ppss))
        (nytrix--is-docstring-start-p)))))

(defun nytrix--closing-brace-indent ()
  "Calculate indentation for a line starting with closing brace."
  (save-excursion
    (beginning-of-line)
    (forward-char)
    (condition-case nil
        (progn
          (backward-up-list)
          (current-indentation))
      (error 0))))

(defun nytrix--default-indent ()
  "Calculate default indentation based on previous lines."
  (save-excursion
    (forward-line -1)
    ;; Skip empty lines and comments
    (while (and (not (bobp))
                (looking-at "^[ \t]*$\\|^[ \t]*;"))
      (forward-line -1))
    (let ((prev-indent (current-indentation)))
      (end-of-line)
      (skip-chars-backward " \t")
      (cond
       ;; Previous line ends with opening brace
       ((eq (char-before) ?{)
        (+ prev-indent nytrix-indent-offset))

       ;; Otherwise keep same indentation
       (t prev-indent)))))

;;; Header statistics update

(defun nytrix-count-functions ()
  "Count the number of function definitions in the current buffer."
  (save-excursion
    (goto-char (point-min))
    (let ((count 0))
      (while (re-search-forward "^\\s-*fn\\s-+[A-Za-z_][A-Za-z0-9_]*" nil t)
        (setq count (1+ count)))
      count)))

(defun nytrix-count-variables ()
  "Count the number of top-level variable definitions in the current buffer."
  (save-excursion
    (goto-char (point-min))
    (let ((count 0))
      (while (re-search-forward "^\\s-*\\(const\\|def\\|define\\)\\s-+[A-Za-z_][A-Za-z0-9_]*" nil t)
        (save-excursion
          (let ((var-pos (point))
                (in-function nil))
            (goto-char (line-beginning-position))
            (when (re-search-backward "^\\s-*fn\\s-+[A-Za-z_][A-Za-z0-9_]*\\s-*([^)]*)\\s-*{" nil t)
              (goto-char (match-end 0))
              (condition-case nil
                  (progn
                    (backward-char)
                    (forward-sexp)
                    (when (< var-pos (point))
                      (setq in-function t)))
                (error nil)))
            (unless in-function
              (setq count (1+ count))))))
      count)))

(defun nytrix-update-header-stats ()
  "Update Function and Variable counts in the file header."
  (interactive)
  (save-excursion
    (goto-char (point-min))
    (let ((fn-count (nytrix-count-functions))
          (var-count (nytrix-count-variables))
          (modified nil))
      (goto-char (point-min))
      (when (re-search-forward "^;; Function:\\s-*\\([0-9]+\\)" nil t)
        (let ((current-count (string-to-number (match-string 1))))
          (unless (= current-count fn-count)
            (replace-match (format ";; Function:  %d" fn-count))
            (setq modified t))))
      (goto-char (point-min))
      (when (re-search-forward "^;; Variables:\\s-*\\([0-9]+\\)" nil t)
        (let ((current-count (string-to-number (match-string 1))))
          (unless (= current-count var-count)
            (replace-match (format ";; Variables: %d" var-count))
            (setq modified t))))
      (when modified
        (let ((inhibit-message t))
          (basic-save-buffer))))))

;;; Nyf integration

(defvar nytrix-compilation-error-regexp-alist
  '((nytrix-error "^\\(.*\\.ny\\):\\([0-9]+\\):\\([0-9]+\\): error:" 1 2 3)
    (nytrix-warning "^\\(.*\\.ny\\):\\([0-9]+\\):\\([0-9]+\\): warning:" 1 2 3)
    (nytrix-info "^\\(.*\\.ny\\):\\([0-9]+\\):\\([0-9]+\\): info:" 1 2 3))
  "Regexp alist for matching nyf errors in compilation buffer.")

(defun nytrix--setup-compilation-mode ()
  "Set up compilation mode for nyf output."
  (dolist (item nytrix-compilation-error-regexp-alist)
    (add-to-list 'compilation-error-regexp-alist-alist item)
    (add-to-list 'compilation-error-regexp-alist (car item))))

(defun nytrix-lint (&optional file-or-dir)
  "Lint FILE-OR-DIR (or current buffer if nil) using nyf."
  (interactive)
  (let* ((target (or file-or-dir
                    (buffer-file-name)
                    default-directory))
         (default-directory (if (file-directory-p target)
                               target
                             (file-name-directory target))))
    (nytrix--setup-compilation-mode)
    (compilation-start
     (format "%s lint %s" nytrix-formatter-program (shell-quote-argument target))
     'compilation-mode
     (lambda (_) "*nyf-lint*"))))

(defun nytrix-validate (&optional file-or-dir)
  "Run comprehensive validation on FILE-OR-DIR using nyf."
  (interactive)
  (let* ((target (or file-or-dir
                    (buffer-file-name)
                    default-directory))
         (default-directory (if (file-directory-p target)
                               target
                             (file-name-directory target))))
    (nytrix--setup-compilation-mode)
    (compilation-start
     (format "%s validate %s" nytrix-formatter-program (shell-quote-argument target))
     'compilation-mode
     (lambda (_) "*nyf-validate*"))))

(defun nytrix-build ()
  "Build the current Nytrix project using nyf."
  (interactive)
  (let ((default-directory (nytrix--project-root)))
    (nytrix--setup-compilation-mode)
    (compilation-start
     (format "%s build" nytrix-formatter-program)
     'compilation-mode
     (lambda (_) "*nyf-build*"))))

(defun nytrix-run ()
  "Build and run the current Nytrix project using nyf."
  (interactive)
  (let ((default-directory (nytrix--project-root)))
    (nytrix--setup-compilation-mode)
    (compilation-start
     (format "%s run" nytrix-formatter-program)
     'compilation-mode
     (lambda (_) "*nyf-run*"))))

(defun nytrix-test ()
  "Run tests for the current Nytrix project using nyf."
  (interactive)
  (let ((default-directory (nytrix--project-root)))
    (nytrix--setup-compilation-mode)
    (compilation-start
     (format "%s test" nytrix-formatter-program)
     'compilation-mode
     (lambda (_) "*nyf-test*"))))

(defun nytrix-docs (&optional file-or-dir)
  "Generate documentation for FILE-OR-DIR using nyf."
  (interactive)
  (let* ((target (or file-or-dir
                    (read-directory-name "Generate docs for: "
                                        (nytrix--project-root))))
         (default-directory (if (file-directory-p target)
                               target
                             (file-name-directory target))))
    (compilation-start
     (format "%s docs %s" nytrix-formatter-program (shell-quote-argument target))
     'compilation-mode
     (lambda (_) "*nyf-docs*"))))

(defun nytrix-stats (&optional file-or-dir)
  "Show code statistics for FILE-OR-DIR using nyf."
  (interactive)
  (let* ((target (or file-or-dir
                    (buffer-file-name)
                    default-directory)))
    (shell-command
     (format "%s stats %s" nytrix-formatter-program (shell-quote-argument target))
     "*nyf-stats*")))

(defun nytrix-ast (&optional file)
  "Generate AST JSON for FILE using nyf."
  (interactive)
  (let ((target (or file (buffer-file-name))))
    (when target
      (shell-command
       (format "%s ast %s" nytrix-formatter-program (shell-quote-argument target))
       "*nyf-ast*"))))

(defun nytrix-deps ()
  "Show dependency tree for the current project using nyf."
  (interactive)
  (let ((default-directory (nytrix--project-root)))
    (shell-command
     (format "%s deps" nytrix-formatter-program)
     "*nyf-deps*")))

(defun nytrix--project-root ()
  "Find the root directory of the current Nytrix project."
  (or (locate-dominating-file default-directory "nytrix.toml")
      (locate-dominating-file default-directory "src")
      default-directory))

(defun nytrix-format-buffer ()
  "Format the current buffer using nyf."
  (interactive)
  (when (buffer-file-name)
    (let ((original-point (point))
          (original-window-start (window-start)))
      (if (zerop (call-process nytrix-formatter-program nil nil nil
                              "format" (buffer-file-name)))
          (progn
            (revert-buffer t t t)
            (goto-char original-point)
            (set-window-start (selected-window) original-window-start)
            (message "Formatted %s" (buffer-file-name)))
        (message "Failed to format buffer")))))

(defun nytrix-format (&optional path)
  "Format PATH (file or directory) using nyf."
  (interactive)
  (let* ((target (or path
                    (read-file-name "Format file or directory: "
                                   nil default-directory)))
         (is-dir (file-directory-p target)))
    (if (zerop (call-process nytrix-formatter-program nil "*nyf-format*" nil
                            "format" (expand-file-name target)))
        (progn
          (message "Successfully formatted %s%s" target (if is-dir " (recursive)" ""))
          (when is-dir
            (dolist (buf (buffer-list))
              (with-current-buffer buf
                (when (and (buffer-file-name)
                          (string-prefix-p (expand-file-name target)
                                         (expand-file-name (buffer-file-name))))
                  (revert-buffer t t t))))))
      (progn
        (message "Failed to format %s" target)
        (pop-to-buffer "*nyf-format*")))))

(defun nytrix-format-on-save-hook ()
  "Format buffer on save if enabled."
  (when (and (eq major-mode 'nytrix-mode)
             nytrix-format-on-save
             (buffer-file-name))
    (nytrix-format-buffer)))

(defun nytrix-lint-on-save-hook ()
  "Lint buffer on save if enabled."
  (when (and (eq major-mode 'nytrix-mode)
             nytrix-lint-on-save
             (buffer-file-name))
    (nytrix-lint (buffer-file-name))))

(defun nytrix-after-save-hook ()
  "Hook to update header statistics and optionally format/lint after saving."
  (when (eq major-mode 'nytrix-mode)
    (nytrix-update-header-stats)
    (nytrix-format-on-save-hook)
    (nytrix-lint-on-save-hook)))

;;; Flycheck integration

(defun nytrix--setup-flycheck ()
  "Set up flycheck checker for Nytrix mode."
  (when (featurep 'flycheck)
    (flycheck-define-checker nytrix-nyf
      "A Nytrix syntax checker using nyf lint.

See URL `https://github.com/laluxx/nytrix'."
      :command ("nyf" "lint" source-inplace)
      :error-patterns
      ((error line-start (file-name) ":" line ":" column ": error: " (message) line-end)
       (warning line-start (file-name) ":" line ":" column ": warning: " (message) line-end)
       (info line-start (file-name) ":" line ":" column ": info: " (message) line-end))
      :modes nytrix-mode
      :predicate (lambda () (buffer-file-name)))

    (add-to-list 'flycheck-checkers 'nytrix-nyf)))

;;; Imenu support with caching

(defvar-local nytrix--docstring-cache nil
  "Cache for function docstrings.")

(defun nytrix--cache-docstrings ()
  "Build a cache of all function docstrings in the current buffer."
  (let ((cache (make-hash-table :test 'equal)))
    (save-excursion
      (goto-char (point-min))
      (while (re-search-forward "^\\s-*fn\\s-+\\([A-Za-z_][A-Za-z0-9_]*\\)" nil t)
        (let* ((name (match-string-no-properties 1))
               (pos (match-beginning 1))
               (docstring (nytrix--get-function-docstring pos)))
          (when docstring
            (puthash name docstring cache)))))
    cache))

(defun nytrix--invalidate-docstring-cache ()
  "Invalidate the docstring cache."
  (setq nytrix--docstring-cache nil))

(defun nytrix--get-cached-docstring (name)
  "Get cached docstring for function NAME."
  (unless nytrix--docstring-cache
    (setq nytrix--docstring-cache (nytrix--cache-docstrings)))
  (gethash name nytrix--docstring-cache))

(defun nytrix--get-function-docstring (pos)
  "Get the first line of the docstring for function at POS."
  (save-excursion
    (goto-char pos)
    (when (re-search-forward "{" nil t)
      (skip-chars-forward " \t\n")
      (while (looking-at ";.*$")
        (forward-line 1)
        (skip-chars-forward " \t\n"))
      (when (looking-at "\"\\([^\"\\]\\|\\\\\"\\)*\"")
        (let* ((docstring-start (1+ (point)))
               (docstring-end (1- (match-end 0)))
               (docstring (buffer-substring-no-properties docstring-start docstring-end)))
          (let ((first-line (car (split-string docstring "\n" t))))
            (if (> (length first-line) 80)
                (concat (substring first-line 0 77) "...")
              first-line)))))))

(defun nytrix-imenu-create-index ()
  "Create an imenu index for Nytrix functions."
  (let ((index '())
        (case-fold-search nil))
    (unless nytrix--docstring-cache
      (setq nytrix--docstring-cache (nytrix--cache-docstrings)))
    (save-excursion
      (goto-char (point-min))
      (while (re-search-forward "^\\s-*fn\\s-+\\([A-Za-z_][A-Za-z0-9_]*\\)" nil t)
        (let* ((name (match-string-no-properties 1))
               (pos (match-beginning 1)))
          (push (cons name pos) index))))
    (nreverse index)))

(defun nytrix-imenu-annotate (cand)
  "Annotate imenu candidate CAND with its docstring."
  (let ((docstring (nytrix--get-cached-docstring cand)))
    (when docstring
      (concat
       (propertize " " 'display '(space :align-to center))
       (propertize docstring 'face 'font-lock-doc-face)))))

(defun nytrix--setup-imenu-annotations ()
  "Set up imenu annotations for marginalia if available."
  (when (and (boundp 'marginalia-annotators)
             (boundp 'marginalia-annotator-registry))
    (add-to-list 'marginalia-annotator-registry
                 '(imenu nytrix-imenu-annotate builtin none)))
  ;; Also set up for built-in completion UI
  (when (boundp 'completion-extra-properties)
    (setq-local completion-extra-properties
                (plist-put completion-extra-properties
                          :annotation-function #'nytrix-imenu-annotate))))

;;; Xref support

(defun nytrix-xref-backend ()
  "Return the xref backend for `nytrix-mode'."
  'nytrix)

(cl-defmethod xref-backend-identifier-at-point ((_backend (eql nytrix)))
  "Return the identifier at point."
  (let ((bounds (bounds-of-thing-at-point 'symbol)))
    (when bounds
      (buffer-substring-no-properties (car bounds) (cdr bounds)))))

(defun nytrix--find-enclosing-function ()
  "Find the enclosing function definition."
  (save-excursion
    (let ((orig-pos (point)))
      (when (re-search-backward "^\\s-*fn\\s-+\\([A-Za-z_][A-Za-z0-9_]*\\)" nil t)
        (let ((fn-start (point)))
          (when (re-search-forward "{" nil t)
            (backward-char)
            (let ((brace-start (point)))
              (condition-case nil
                  (progn
                    (forward-sexp)
                    (let ((fn-end (point)))
                      (when (and (>= orig-pos brace-start)
                                 (<= orig-pos fn-end))
                        (cons fn-start fn-end))))
                (error nil)))))))))

(defun nytrix--search-in-buffer (identifier buffer)
  "Search for IDENTIFIER definitions in BUFFER.
Returns a list of xref locations."
  (with-current-buffer buffer
    (let ((locations nil)
          (case-fold-search nil)
          (enclosing-fn (nytrix--find-enclosing-function))
          (lowercase-id (if (string= identifier (upcase identifier))
                            (downcase identifier)
                          identifier)))

      (save-excursion
        ;; Check for parameter definition
        (when enclosing-fn
          (goto-char (car enclosing-fn))
          (when (re-search-forward "^\\s-*fn\\s-+[A-Za-z_][A-Za-z0-9_]*\\s-*(\\([^)]*\\))" (cdr enclosing-fn) t)
            (let ((params-start (match-beginning 1))
                  (params-end (match-end 1)))
              (goto-char params-start)
              (while (re-search-forward
                      (concat "\\<" (regexp-quote identifier) "\\>")
                      params-end t)
                (push (xref-make (format "parameter %s" identifier)
                                (xref-make-buffer-location
                                 buffer
                                 (match-beginning 0)))
                      locations))
              (when (and (null locations)
                         (not (string= identifier lowercase-id)))
                (goto-char params-start)
                (while (re-search-forward
                        (concat "\\<" (regexp-quote lowercase-id) "\\>")
                        params-end t)
                  (push (xref-make (format "parameter %s" lowercase-id)
                                  (xref-make-buffer-location
                                   buffer
                                   (match-beginning 0)))
                        locations))))))

        ;; Search for data type definitions
        (goto-char (point-min))
        (while (re-search-forward
                (concat "^\\s-*data\\s-+" (regexp-quote identifier) "\\s-*=")
                nil t)
          (push (xref-make (format "data %s" identifier)
                          (xref-make-buffer-location
                           buffer
                           (match-beginning 0)))
                locations))

        ;; Search for struct field definitions
        (goto-char (point-min))
        (while (re-search-forward
                (concat "\\<" (regexp-quote identifier) "\\s-*::")
                nil t)
          (push (xref-make (format "field %s" identifier)
                          (xref-make-buffer-location
                           buffer
                           (match-beginning 0)))
                locations))

        ;; Search for union variant definitions (capitalized names)
        (goto-char (point-min))
        (while (re-search-forward
                (concat "\\(?:^\\s-*|\\s-*\\|{\\s-*\\)\\(" (regexp-quote identifier) "\\)\\s-*{")
                nil t)
          (push (xref-make (format "variant %s" identifier)
                          (xref-make-buffer-location
                           buffer
                           (match-beginning 1)))
                locations))

        ;; Search for local 'def'
        (when enclosing-fn
          (goto-char (car enclosing-fn))
          (while (re-search-forward
                  (concat "\\<def\\s-+" (regexp-quote identifier) "\\s-*=")
                  (cdr enclosing-fn) t)
            (push (xref-make (format "def %s" identifier)
                            (xref-make-buffer-location
                             buffer
                             (match-beginning 0)))
                  locations)))

        ;; Search for global 'define'
        (goto-char (point-min))
        (while (re-search-forward
                (concat "^\\s-*define\\s-+" (regexp-quote identifier) "\\s-*=")
                nil t)
          (push (xref-make (format "define %s" identifier)
                          (xref-make-buffer-location
                           buffer
                           (match-beginning 0)))
                locations))

        ;; Search for function definitions
        (goto-char (point-min))
        (while (re-search-forward
                (concat "^\\s-*fn\\s-+" (regexp-quote identifier) "\\s-*(")
                nil t)
          (push (xref-make (format "fn %s" identifier)
                          (xref-make-buffer-location
                           buffer
                           (match-beginning 0)))
                locations)))

      locations)))

(defun nytrix--search-in-std-bundle (identifier)
  "Search for IDENTIFIER in the standard library bundle.
Returns a list of xref locations."
  (when (and nytrix-std-bundle-path
             (file-readable-p nytrix-std-bundle-path))
    (let ((std-buffer (find-file-noselect nytrix-std-bundle-path t)))
      (prog1
          (nytrix--search-in-buffer identifier std-buffer)
        ;; Don't kill the buffer - let Emacs manage it
        ))))

(cl-defmethod xref-backend-definitions ((_backend (eql nytrix)) identifier)
  "Find definitions of IDENTIFIER."
  (let ((locations (nytrix--search-in-buffer identifier (current-buffer))))

    ;; If nothing found in current buffer, search std_bundle.ny
    (when (null locations)
      (setq locations (nytrix--search-in-std-bundle identifier)))

    (nreverse locations)))

(cl-defmethod xref-backend-identifier-completion-table ((_backend (eql nytrix)))
  "Return a completion table for identifiers."
  (let ((identifiers nil))
    (save-excursion
      ;; Data type definitions
      (goto-char (point-min))
      (while (re-search-forward "^\\s-*data\\s-+\\([A-Z][A-Za-z0-9_]*\\)" nil t)
        (push (match-string-no-properties 1) identifiers))

      ;; Struct fields
      (goto-char (point-min))
      (while (re-search-forward "\\<\\([A-Za-z_][A-Za-z0-9_]*\\)\\s-*::" nil t)
        (push (match-string-no-properties 1) identifiers))

      ;; Function definitions
      (goto-char (point-min))
      (while (re-search-forward "^\\s-*fn\\s-+\\([A-Za-z_][A-Za-z0-9_]*\\)" nil t)
        (push (match-string-no-properties 1) identifiers))

      ;; Global definitions
      (goto-char (point-min))
      (while (re-search-forward "^\\s-*define\\s-+\\([A-Za-z_][A-Za-z0-9_]*\\)" nil t)
        (push (match-string-no-properties 1) identifiers))

      ;; Local definitions in current function
      (let ((enclosing-fn (nytrix--find-enclosing-function)))
        (when enclosing-fn
          (goto-char (car enclosing-fn))
          (while (re-search-forward "\\<def\\s-+\\([A-Za-z_][A-Za-z0-9_]*\\)" (cdr enclosing-fn) t)
            (push (match-string-no-properties 1) identifiers)))))

    (delete-dups identifiers)))

;;; Navigation

(defun nytrix-beginning-of-defun (&optional arg)
  "Move backward to the beginning of a defun.
With ARG, do it that many times."
  (interactive "^p")
  (unless arg (setq arg 1))
  (let ((case-fold-search nil))
    (if (< arg 0)
        (nytrix-end-of-defun (- arg))
      (dotimes (_ arg)
        (when (re-search-backward "^\\s-*fn\\s-+" nil t)
          (beginning-of-line))))))

(defun nytrix-end-of-defun (&optional arg)
  "Move forward to the end of a defun.
With ARG, do it that many times."
  (interactive "^p")
  (unless arg (setq arg 1))
  (let ((case-fold-search nil))
    (if (< arg 0)
        (nytrix-beginning-of-defun (- arg))
      (dotimes (_ arg)
        (when (re-search-forward "^\\s-*fn\\s-+" nil t)
          (when (re-search-forward "{" nil t)
            (backward-char)
            (forward-sexp)
            (forward-line)))))))

;;; Keymap

(defvar nytrix-mode-map
  (let ((map (make-sparse-keymap)))
    ;; Compilation and testing
    (define-key map (kbd "C-c C-c") #'nytrix-run)
    (define-key map (kbd "C-c C-k") #'nytrix-build)
    (define-key map (kbd "C-c C-t") #'nytrix-test)

    ;; Linting and validation
    (define-key map (kbd "C-c C-l") #'nytrix-lint)
    (define-key map (kbd "C-c C-v") #'nytrix-validate)

    ;; Formatting
    (define-key map (kbd "C-c C-f") #'nytrix-format-buffer)
    (define-key map (kbd "C-c C-S-f") #'nytrix-format)

    ;; Documentation and info
    (define-key map (kbd "C-c C-d") #'nytrix-docs)
    (define-key map (kbd "C-c C-s") #'nytrix-stats)
    (define-key map (kbd "C-c C-a") #'nytrix-ast)
    (define-key map (kbd "C-c C-p") #'nytrix-deps)

    map)
  "Keymap for `nytrix-mode'.")

;;; Mode definition

;;;###autoload
(define-derived-mode nytrix-mode prog-mode "Nytrix"
  "Major mode for editing Nytrix code.

Key bindings:
\\{nytrix-mode-map}"
  :syntax-table nytrix-mode-syntax-table
  :group 'nytrix

  ;; Font lock
  (setq-local font-lock-defaults
              '(nytrix-font-lock-keywords
                nil nil nil nil
                (font-lock-syntactic-face-function . nytrix--syntactic-face)))
  (setq-local font-lock-multiline t)

  ;; Comments
  (setq-local comment-start "; ")
  (setq-local comment-end "")
  (setq-local comment-start-skip ";+\\s-*")
  (setq-local comment-use-syntax t)

  ;; Indentation
  (setq-local indent-line-function #'nytrix-indent-line)
  (setq-local tab-width nytrix-indent-offset)
  (setq-local indent-tabs-mode nil)
  (setq-local electric-indent-chars
              (append '(?{ ?} ?\n) electric-indent-chars))

  ;; Electric pairs
  (setq-local electric-pair-pairs '((?{ . ?}) (?\[ . ?\]) (?\( . ?\))))
  (setq-local electric-pair-text-pairs electric-pair-pairs)

  ;; Imenu
  (setq-local imenu-create-index-function #'nytrix-imenu-create-index)
  (setq-local imenu-case-fold-search nil)

  ;; Set up imenu annotations (both marginalia and built-in)
  (nytrix--setup-imenu-annotations)

  ;; Xref
  (add-hook 'xref-backend-functions #'nytrix-xref-backend nil t)

  ;; Navigation
  (setq-local beginning-of-defun-function #'nytrix-beginning-of-defun)
  (setq-local end-of-defun-function #'nytrix-end-of-defun)

  ;; Hooks
  (add-hook 'after-save-hook #'nytrix-after-save-hook nil t)
  (add-hook 'after-change-functions
            (lambda (&rest _) (nytrix--invalidate-docstring-cache))
            nil t)

  ;; Flycheck
  (nytrix--setup-flycheck)
  (when (and (featurep 'flycheck)
             nytrix-flycheck-enabled)
    (flycheck-mode 1))

  (when (featurep 'nytrix-repl)
    (nytrix-repl-setup-keys)
    (nytrix-repl-setup-hooks)))

;;; File association

;;;###autoload
(add-to-list 'auto-mode-alist '("\\.ny\\'" . nytrix-mode))

(provide 'nytrix-mode)

;;; nytrix-mode.el ends here
