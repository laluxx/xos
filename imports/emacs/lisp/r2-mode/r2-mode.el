;;; r2-mode.el --- Interface for radare2 -*- lexical-binding: t; -*-

;;; Commentary:

;; Major mode for interacting with radare2 in Emacs.
;; Provides syntax highlighting for INFO: lines, Usage: sections,
;; and full ANSI color support using theme-aware Emacs faces.

;;; Code:

(require 'comint)
(require 'diredfl)
(require 'ansi-color)

;;; Custom Faces

(defface r2-info-prefix-face
  '((t :inherit diredfl-flag-mark
       :extend t))
  "Face for the INFO: prefix at start of lines."
  :group 'r2-mode)

(defface r2-info-line-face
  '((t :inherit diredfl-flag-mark-line
       :extend t))
  "Face for the content of INFO: lines."
  :group 'r2-mode)

(defface r2-usage-title-face
  '((t :inherit font-lock-keyword-face
       :weight bold))
  "Face for Usage: titles."
  :group 'r2-mode)

(defface r2-usage-pipe-face
  '((t :inherit font-lock-comment-face
       :weight bold))
  "Face for the vertical pipes in usage sections."
  :group 'r2-mode)

(defface r2-usage-command-face
  '((t :inherit font-lock-function-name-face))
  "Face for command names in usage sections."
  :group 'r2-mode)

(defface r2-usage-description-face
  '((t :inherit font-lock-doc-face))
  "Face for command descriptions in usage sections."
  :group 'r2-mode)

;;; Font Lock Keywords

(defvar r2-mode-font-lock-keywords
  `(;; INFO: lines - highlight prefix and content separately
    (,"^\\(INFO:\\)\\(.*\\(\n\\|\\'\\)\\)"
     (1 'r2-info-prefix-face t)
     (2 'r2-info-line-face t))
    
    ;; Usage: title with optional comment
    ("^\\(Usage:\\) *\\([^#\n]*\\)\\(#.*\\)?$"
     (1 'r2-usage-title-face t)
     (2 'r2-usage-description-face t)
     (3 'font-lock-comment-face t t))
    
    ;; Command lines with vertical bars
    ("^\\(|\\)\\(?:[[:space:]]*\\)\\([^[:space:]#|][^#|]*?\\)?\\(?:[[:space:]]+\\)\\([^#\n]*\\)\\(?:[[:space:]]*\\)\\(#.*\\)?$"
     (1 '(face r2-usage-pipe-face display "│") t)
     (2 'r2-usage-command-face t t)
     (3 'r2-usage-description-face t t)
     (4 'font-lock-comment-face t t)))
  "Font lock keywords for r2-mode.")

;;; Keymap

(defvar r2-mode-map
  (let ((map (make-sparse-keymap)))
    map)
  "Keymap for r2-mode.")

;;; Major Mode Definition

(define-derived-mode r2-mode comint-mode "R2"
  "Major mode for interacting with radare2.

This mode provides an interactive interface to radare2 with:
- ANSI color support using theme-aware Emacs faces
- Syntax highlighting for INFO: and Usage: sections
- Comint integration for command history and completion

\\{r2-mode-map}"
  ;; Comint settings
  (setq comint-prompt-regexp "^\\[.*\\]> ")
  (setq comint-process-echoes t)
  (setq comint-use-prompt-regexp t)
  
  ;; Enable dumb-emacs-ansi terminal for proper color support
  ;; (setq-local comint-terminfo-terminal "dumb-emacs-ansi")
  
  ;; Enable ANSI color processing
  (ansi-color-for-comint-mode-on)
  
  ;; Font lock settings
  (setq font-lock-defaults '(r2-mode-font-lock-keywords t nil))
  (setq-local font-lock-extend-region-functions
              '(font-lock-extend-region-wholelines))
  
  ;; Enable line truncation
  (setq truncate-lines t))

;;; Process Management

(defun r2-start-process (file)
  "Start radare2 process for FILE.
Returns the buffer containing the radare2 session."
  (let* ((buffer-name (format "*r2:%s*" (file-name-nondirectory file)))
         (buffer (get-buffer-create buffer-name)))
    ;; Start r2 with echo disabled to prevent duplicate command display
    (make-comint-in-buffer "r2" buffer "r2" nil
                           "-e" "scr.color=1"
                           file)
    (with-current-buffer buffer
      (r2-mode)
      ;; Disable exit confirmation
      (let ((proc (get-buffer-process buffer)))
        (when proc
          (set-process-query-on-exit-flag proc nil))))
    buffer))

;;; Interactive Commands

;;;###autoload
(defun r2-open (file)
  "Open FILE in radare2.
Creates a new buffer with an interactive radare2 session."
  (interactive
   (list (read-file-name "File to analyze: " nil nil t)))
  (let ((file-path (expand-file-name file)))
    (unless (file-exists-p file-path)
      (error "File %s does not exist" file-path))
    (pop-to-buffer (r2-start-process file-path))))

(provide 'r2-mode)
;;; r2-mode.el ends here
