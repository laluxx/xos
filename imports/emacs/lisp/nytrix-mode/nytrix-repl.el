;;; nytrix-repl.el --- REPL support for Nytrix mode -*- lexical-binding: t; -*-

;; Copyright (C) 2025 Free Software Foundation, Inc.

;; Author: Laluxx
;; Maintainer: Laluxx
;; Version: 0.1.0
;; Package-Requires: ((emacs "26.1"))
;; Keywords: languages, processes

;;; Commentary:

;; This package provides REPL (Read-Eval-Print Loop) support for nytrix-mode.
;; It uses comint-mode to provide an interactive Nytrix interpreter session
;; with features like:
;; - Interactive REPL with completion
;; - Automatic file loading on save
;; - Expression evaluation
;; - Region evaluation
;; - ANSI color support

;;; Code:

(require 'comint)
(require 'ansi-color)

;;; Custom variables

(defgroup nytrix-repl nil
  "REPL support for Nytrix mode."
  :prefix "nytrix-repl-"
  :group 'nytrix)

(defcustom nytrix-repl-program "ny"
  "Path to the Nytrix interpreter executable."
  :type 'string
  :group 'nytrix-repl)

(defcustom nytrix-repl-arguments '("-i")
  "Arguments to pass to the Nytrix interpreter for REPL mode."
  :type '(repeat string)
  :group 'nytrix-repl)

(defcustom nytrix-repl-buffer-name "*nytrix-repl*"
  "Name of the Nytrix REPL buffer."
  :type 'string
  :group 'nytrix-repl)

(defcustom nytrix-repl-load-on-save nil
  "When non-nil, automatically load the current file in REPL on save."
  :type 'boolean
  :safe 'booleanp
  :group 'nytrix-repl)

(defcustom nytrix-repl-pop-to-buffer-on-load nil
  "When non-nil, switch to REPL buffer after loading a file."
  :type 'boolean
  :safe 'booleanp
  :group 'nytrix-repl)

;;; Internal variables

(defvar nytrix-repl-prompt-regexp "^ny\\[.*?\\]> "
  "Regexp to match the Nytrix REPL prompt.")

(defvar nytrix-repl-mode-map
  (let ((map (make-sparse-keymap)))
    (set-keymap-parent map comint-mode-map)
    (define-key map (kbd "TAB") #'completion-at-point)
    (define-key map (kbd "C-c C-l") #'nytrix-repl-load-file)
    (define-key map (kbd "C-c C-z") #'nytrix-repl-switch-back)
    map)
  "Keymap for `nytrix-repl-mode'.")

(defvar-local nytrix-repl--last-source-buffer nil
  "The last nytrix-mode buffer that switched to this REPL.")

(defvar-local nytrix-repl--completion-cache nil
  "Cache for REPL completions.")

(defvar nytrix-repl--completion-timeout 0.3
  "Timeout in seconds for completion requests.")

;;; REPL process management

(defun nytrix-repl-process ()
  "Return the current Nytrix REPL process, or nil if none."
  (get-buffer-process nytrix-repl-buffer-name))

(defun nytrix-repl-buffer ()
  "Return the current Nytrix REPL buffer, or nil if none."
  (get-buffer nytrix-repl-buffer-name))

(defun nytrix-repl-running-p ()
  "Return non-nil if a Nytrix REPL is currently running."
  (and (nytrix-repl-buffer)
       (nytrix-repl-process)
       (process-live-p (nytrix-repl-process))))

;;;###autoload
(defun nytrix-repl ()
  "Start or switch to the Nytrix REPL."
  (interactive)
  (let ((repl-buffer (nytrix-repl-buffer))
        (source-buffer (current-buffer)))
    (if (and repl-buffer (nytrix-repl-running-p))
        (progn
          (pop-to-buffer repl-buffer)
          (with-current-buffer repl-buffer
            (setq nytrix-repl--last-source-buffer source-buffer)))
      ;; Start a new REPL
      (let ((buffer (apply #'make-comint-in-buffer
                           "nytrix-repl"
                           nytrix-repl-buffer-name
                           nytrix-repl-program
                           nil
                           nytrix-repl-arguments)))
        (with-current-buffer buffer
          (nytrix-repl-mode)
          (setq nytrix-repl--last-source-buffer source-buffer))
        (pop-to-buffer buffer)))))

(defun nytrix-repl-switch-back ()
  "Switch back to the last source buffer that started this REPL."
  (interactive)
  (when nytrix-repl--last-source-buffer
    (if (buffer-live-p nytrix-repl--last-source-buffer)
        (pop-to-buffer nytrix-repl--last-source-buffer)
      (message "Last source buffer is no longer alive"))))

(defun nytrix-repl-restart ()
  "Restart the Nytrix REPL."
  (interactive)
  (when (nytrix-repl-running-p)
    (let ((proc (nytrix-repl-process)))
      (delete-process proc)))
  (when (nytrix-repl-buffer)
    (kill-buffer (nytrix-repl-buffer)))
  (nytrix-repl))

;;; Evaluation and loading

(defun nytrix-repl-send-string (string)
  "Send STRING to the Nytrix REPL process.
Sends the entire string as a single input."
  (unless (nytrix-repl-running-p)
    (nytrix-repl))
  (with-current-buffer (nytrix-repl-buffer)
    (let ((proc (nytrix-repl-process)))
      ;; Go to end of buffer
      (goto-char (process-mark proc))
      ;; Insert the string
      (insert string)
      ;; Make sure it ends with newline
      (unless (string-suffix-p "\n" string)
        (insert "\n"))
      ;; Send it all at once
      (comint-send-input nil t))))

(defun nytrix-repl-load-file (&optional filename)
  "Load FILENAME into the Nytrix REPL.
If FILENAME is nil, use the current buffer's file."
  (interactive)
  (let* ((file (or filename
                  (buffer-file-name)
                  (read-file-name "Load file: ")))
         (expanded-file (expand-file-name file)))
    (unless (file-exists-p expanded-file)
      (error "File does not exist: %s" expanded-file))
    (unless (nytrix-repl-running-p)
      (nytrix-repl))
    (nytrix-repl-send-string (format ":load %s" expanded-file))
    (when nytrix-repl-pop-to-buffer-on-load
      (pop-to-buffer (nytrix-repl-buffer)))
    (message "Loaded %s" expanded-file)))

(defun nytrix-repl-eval-region (start end)
  "Evaluate the region between START and END in the Nytrix REPL."
  (interactive "r")
  (let* ((code (buffer-substring-no-properties start end))
         ;; Remove leading/trailing whitespace but preserve internal structure
         (trimmed (string-trim code)))
    ;; Send as a single complete input
    (nytrix-repl-send-string trimmed)
    (unless nytrix-repl-pop-to-buffer-on-load
      (display-buffer (nytrix-repl-buffer) '(display-buffer-at-bottom)))))

(defun nytrix-repl-eval-buffer ()
  "Evaluate the entire buffer in the Nytrix REPL."
  (interactive)
  (nytrix-repl-eval-region (point-min) (point-max)))

(defun nytrix-repl-eval-defun ()
  "Evaluate the current function definition in the Nytrix REPL."
  (interactive)
  (save-excursion
    (beginning-of-defun)
    (let ((start (point)))
      (end-of-defun)
      (nytrix-repl-eval-region start (point)))))

(defun nytrix-repl-eval-line ()
  "Evaluate the current line in the Nytrix REPL."
  (interactive)
  (nytrix-repl-eval-region (line-beginning-position) (line-end-position)))

;;; Hooks

(defun nytrix-repl-load-on-save-hook ()
  "Load the current file in the REPL if enabled."
  (when (and (eq major-mode 'nytrix-mode)
             nytrix-repl-load-on-save
             (buffer-file-name)
             (nytrix-repl-running-p))
    (save-excursion
      (nytrix-repl-load-file (buffer-file-name)))))

;;; Completion - Protocol-based approach

(defun nytrix-repl--send-completion-request (prefix)
  "Send completion request for PREFIX to REPL and return results.
Uses the :complete command protocol."
  (when (and (nytrix-repl-running-p) prefix)
    (let* ((proc (nytrix-repl-process))
           (buf (process-buffer proc))
           (output-marker nil)
           (completions nil))
      (with-current-buffer buf
        (let ((inhibit-read-only t)
              (original-filter (process-filter proc))
              (output ""))
          (unwind-protect
              (progn
                ;; Set up a filter to capture output
                (set-process-filter
                 proc
                 (lambda (_proc string)
                   (setq output (concat output string))))

                ;; Save the current end of buffer
                (setq output-marker (point-max))

                ;; Send the completion command
                (process-send-string proc (format ":complete %s\n" prefix))

                ;; Wait for response
                (accept-process-output proc nytrix-repl--completion-timeout)

                ;; Parse completions from output
                (setq completions (nytrix-repl--parse-completion-output output)))

            ;; Restore original filter
            (set-process-filter proc original-filter)

            ;; Clean up any completion output from buffer
            (when output-marker
              (let ((new-end (point-max)))
                (when (> new-end output-marker)
                  (delete-region output-marker new-end)))))))
      completions)))

(defun nytrix-repl--parse-completion-output (output)
  "Parse completion OUTPUT from :complete command.
Expected format:
__COMPLETIONS__
candidate1
candidate2
...
__END__"
  (let ((completions nil)
        (in-completions nil))
    (dolist (line (split-string output "\n" t))
      (let ((clean-line (string-trim (ansi-color-filter-apply line))))
        (cond
         ((string= clean-line "__COMPLETIONS__")
          (setq in-completions t))
         ((string= clean-line "__END__")
          (setq in-completions nil))
         (in-completions
          (when (not (string-empty-p clean-line))
            (push clean-line completions))))))
    (nreverse completions)))

(defun nytrix-repl--get-completions (prefix)
  "Get completion candidates for PREFIX.
Uses caching to avoid repeated requests."
  (or (gethash prefix nytrix-repl--completion-cache)
      (let ((completions (nytrix-repl--send-completion-request prefix)))
        (when completions
          (puthash prefix completions nytrix-repl--completion-cache))
        completions)))

(defun nytrix-repl--clear-completion-cache ()
  "Clear the completion cache."
  (when nytrix-repl--completion-cache
    (clrhash nytrix-repl--completion-cache)))

(defun nytrix-repl--completion-bounds ()
  "Get completion bounds at point.
Returns (START . END) or nil."
  (let* ((proc (get-buffer-process (current-buffer)))
         (pmark (and proc (process-mark proc))))
    (when (and pmark (>= (point) pmark))
      (save-excursion
        (let ((end (point)))
          ;; Move back over valid identifier characters
          (skip-chars-backward "A-Za-z0-9_:.-")
          (cons (point) end))))))

(defun nytrix-repl-completion-at-point ()
  "Completion at point function for Nytrix REPL."
  (when (derived-mode-p 'nytrix-repl-mode)
    (let ((bounds (nytrix-repl--completion-bounds)))
      (when bounds
        (let* ((start (car bounds))
               (end (cdr bounds))
               (prefix (buffer-substring-no-properties start end)))
          (list start
                end
                (completion-table-dynamic
                 (lambda (str)
                   (or (nytrix-repl--get-completions str) nil)))
                :exclusive 'no
                :company-doc-buffer #'ignore
                :company-kind (lambda (_) 'variable)))))))

;;; ANSI color support

(defun nytrix-repl--ansi-color-filter (string)
  "Filter ANSI color codes from STRING."
  (ansi-color-apply string))

(defun nytrix-repl--setup-ansi-colors ()
  "Set up ANSI color support for the REPL."
  (setq-local ansi-color-for-comint-mode t)
  (add-hook 'comint-preoutput-filter-functions
            #'nytrix-repl--ansi-color-filter nil t))

;;; Mode definition

(define-derived-mode nytrix-repl-mode comint-mode "Nytrix-REPL"
  "Major mode for interacting with a Nytrix REPL.

\\{nytrix-repl-mode-map}"
  :group 'nytrix-repl

  ;; Comint settings
  (setq-local comint-prompt-regexp nytrix-repl-prompt-regexp)
  (setq-local comint-prompt-read-only t)
  (setq-local comint-process-echoes t)  ; t to avoid double prompt
  (setq-local comint-use-prompt-regexp t)

  ;; Input history
  (setq-local comint-input-ignoredups t)
  (setq-local comint-input-ring-size 1000)

  ;; Disable indentation
  (setq-local indent-line-function #'ignore)
  (setq-local tab-always-indent nil)

  ;; Initialize completion cache
  (setq nytrix-repl--completion-cache (make-hash-table :test 'equal))

  ;; Set up completion
  (add-hook 'completion-at-point-functions
            #'nytrix-repl-completion-at-point nil t)

  ;; Clear cache on user input
  (add-hook 'comint-input-filter-functions
            (lambda (_input)
              (nytrix-repl--clear-completion-cache)
              nil) ; Return nil to continue normal processing
            nil t)

  ;; ANSI colors
  (nytrix-repl--setup-ansi-colors)

  ;; Font lock - inherit from nytrix-mode if available
  (when (featurep 'nytrix-mode)
    (setq-local font-lock-defaults
                (with-current-buffer (get-buffer-create " *nytrix-mode-temp*")
                  (nytrix-mode)
                  (prog1 font-lock-defaults
                    (kill-buffer)))))

  ;; Welcome message
  (unless (comint-check-proc (current-buffer))
    (let ((inhibit-read-only t))
      (insert (format "Starting Nytrix REPL: %s %s\n"
                     nytrix-repl-program
                     (mapconcat #'identity nytrix-repl-arguments " "))))))

;;; Integration with nytrix-mode

;;;###autoload
(defun nytrix-repl-setup-keys ()
  "Set up REPL keybindings in `nytrix-mode-map'.
This should be called from nytrix-mode initialization."
  (when (boundp 'nytrix-mode-map)
    (define-key nytrix-mode-map (kbd "C-l") #'comint-clear-buffer)
    (define-key nytrix-mode-map (kbd "C-c C-z") #'nytrix-repl)
    (define-key nytrix-mode-map (kbd "C-c C-r") #'nytrix-repl-eval-region)
    (define-key nytrix-mode-map (kbd "C-c C-b") #'nytrix-repl-eval-buffer)
    (define-key nytrix-mode-map (kbd "C-c C-e") #'nytrix-repl-eval-defun)
    (define-key nytrix-mode-map (kbd "C-x C-e") #'nytrix-repl-eval-line)
    (define-key nytrix-mode-map (kbd "C-c C-S-l") #'nytrix-repl-load-file)
    (define-key nytrix-mode-map (kbd "C-c C-S-r") #'nytrix-repl-restart)))

;;;###autoload
(defun nytrix-repl-setup-hooks ()
  "Set up REPL hooks for nytrix-mode.
This should be called from nytrix-mode initialization."
  (add-hook 'after-save-hook #'nytrix-repl-load-on-save-hook nil t))

(provide 'nytrix-repl)

;;; nytrix-repl.el ends here
