;;; batch-open-hang.el --- Open a .mon file with monad-mode, fully fontify, indent -*- lexical-binding: t; -*-

;;; Commentary:

;; Run one file per Emacs process (outer shell enforces timeout + SIGUSR2 backtrace).

;;; Code:

(require 'monad-mode)

(setq debug-on-error t)
;; Only when backtrace capture is wanted: these escalate even internally
;; caught errors (e.g. vc-git's lazy-load void-variable quirk) to the debugger.
(when (getenv "MONAD_TEST_SIGTRACE")
  (setq debug-on-event 'sigusr2)
  (setq debug-on-signal t))

(defconst hang-test--file (car (last command-line-args))
  "File to test.")

(message "HANG-TEST: opening %s" (file-name-nondirectory hang-test--file))
(let ((start (float-time))
      (err nil))
  (condition-case e
      (progn
        (with-current-buffer (find-file-noselect hang-test--file)
          ;; 1. full fontification
          (font-lock-ensure)
          ;; 2. refontify chunks in the middle (stress jit-lock regions)
          (goto-char (point-min))
          (let ((chunk (/ (max 1 (buffer-size)) 8)))
            (dotimes (i 8)
              (font-lock-fontify-region (point) (min (point-max) (+ (point) chunk)))
              (goto-char (min (point-max) (+ (point) chunk)))))
          ;; 3. indentation stress
          (goto-char (point-min))
          (dotimes (_ 30)
            (ignore-errors
              (indent-for-tab-command)
              (forward-line 1)))
          ;; 4. move through buffer to trigger jit-lock on demand
          (goto-char (point-max))
          (font-lock-ensure)
          (kill-buffer (current-buffer))))
    (error (setq err (format "%S" e)))
    (quit  (setq err "QUIT")))
  (message "HANG-TEST: done %s in %.2fs%s"
           (file-name-nondirectory hang-test--file)
           (- (float-time) start)
           (if err (format " ERROR=%s" err) ""))
  (when err (kill-emacs 1))
  (kill-emacs 0))

(provide 'batch-open-hang)
;;; batch-open-hang.el ends here
