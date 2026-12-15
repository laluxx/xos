;;; monad-font-lock-profile.el --- Opt-in matcher diagnostics -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Profile individual font-lock matchers without adding any overhead to the
;; normal JIT path.  Advice is installed only during an explicit profiling
;; call and always removed, even when fontification raises an error.
;;
;; M-x monad-font-lock-profile-buffer prints a sorted matcher breakdown.
;; For batch runs, inspect the returned rows or use the dedicated benchmark.

;;; Code:

(require 'cl-lib)
(require 'font-lock)
(require 'subr-x)

;;; Configuration

(defgroup monad-font-lock-profile nil
  "On-demand font-lock matcher profiling for Monad."
  :group 'monad)

(defconst monad-font-lock-profile-matchers
  '(monad-char-literal-matcher
    monad-commentary-code-matcher
    monad-commentary-section-matcher
    monad-fast-literal-matcher
    monad-color-literal-matcher
    monad-guard-rail-matcher
    monad-box-comment-matcher
    monad-margin-note-matcher
    monad-class-default-method-matcher
    monad-arrow-matcher
    monad-test-string-matcher
    monad-asm-token-matcher
    monad-block-comment-matcher
    monad-define-line-comment-matcher
    monad-wisp-typed-value-docstring-matcher
    monad-refinement-type-docstring-matcher
    monad-layout-docstring-matcher
    monad-metadata-keyword-matcher
    monad-metadata-link-matcher
    monad-alias-value-matcher
    monad-doc-metadata-payload-matcher
    monad-leading-pipe-comment-matcher
    monad-todo-matcher
    monad-bang-matcher
    monad-toplevel-declaration-matcher)
  "Known Monad font-lock matchers to instrument when profiling.")

(defvar monad-font-lock-profile-last-result nil
  "Last result: list of (MATCHER CALLS MATCHES SECONDS), sorted by time.")

;;; Instrumentation

(defun monad-font-lock-profile--collect (table)
  "Return sorted matcher metrics from hash TABLE."
  (let (rows)
    (maphash (lambda (name counts)
               (push (cons name (append counts nil)) rows))
             table)
    (sort rows (lambda (a b) (> (nth 3 a) (nth 3 b))))))

(defun monad-font-lock-profile-measure (&optional iterations)
  "Profile Monad matchers in the current buffer ITERATIONS times.

Return (MATCHER CALLS MATCHES SECONDS) rows, sorted slowest first.
Only registered matchers actually called by font-lock are included.
Always remove every temporary advice, including after errors."
  (unless (derived-mode-p 'monad-mode)
    (user-error "This command requires a Monad buffer"))
  (let ((table (make-hash-table :test #'eq))
        (installed nil)
        (count (max 1 (or iterations 1))))
    (unwind-protect
        (progn
          (dolist (symbol monad-font-lock-profile-matchers)
            (when (fboundp symbol)
              (let* ((name symbol)
                     (wrapper
                      (lambda (original &rest args)
                        (let ((start (float-time)) result)
                          (unwind-protect
                              (setq result (apply original args))
                            (let ((entry (or (gethash name table)
                                             (vector 0 0 0.0))))
                              (aset entry 0 (1+ (aref entry 0)))
                              (when result
                                (aset entry 1 (1+ (aref entry 1))))
                              (aset entry 2 (+ (aref entry 2)
                                               (- (float-time) start)))
                              (puthash name entry table)))
                          result))))
                (advice-add name :around wrapper)
                (push (cons name wrapper) installed))))
          (save-excursion
            (save-restriction
              (widen)
              (dotimes (_ count)
                (font-lock-flush (point-min) (point-max))
                (font-lock-ensure (point-min) (point-max)))))
          (setq monad-font-lock-profile-last-result
                (monad-font-lock-profile--collect table)))
      (dolist (entry installed)
        (advice-remove (car entry) (cdr entry))))))

;;; Reporting

(defun monad-font-lock-profile-format (rows)
  "Format matcher profile ROWS with totals, percentages and mean latency.

Call counts and matches come from per-matcher advice, measured only while
an explicit profiling session is active.  All time values are milliseconds."
  (let ((total (cl-loop for row in rows sum (nth 3 row))))
    (concat
     (format "%-45s %7s %7s %11s %11s %8s\n"
             "MATCHER" "CALLS" "MATCHES" "TIME (ms)" "AVG (ms)" "SHARE")
     (make-string 96 ?-)
     "\n"
     (mapconcat
      (lambda (row)
        (pcase-let ((`(,name ,calls ,matches ,seconds) row))
          (format "%-45s %7d %7d %11.3f %11.3f %7.1f%%"
                  name calls matches (* seconds 1000.0)
                  (if (> calls 0) (/ (* seconds 1000.0) calls) 0.0)
                  (if (> total 0.0) (* 100.0 (/ seconds total)) 0.0))))
      rows "\n")
     "\n"
     (make-string 96 ?-)
     "\n"
     (format "TOTAL matcher time: %.3f ms | %d profiled matchers\n"
             (* total 1000.0) (length rows)))))

;;;###autoload
(defun monad-font-lock-profile-buffer (&optional iterations)
  "Profile current Monad buffer for ITERATIONS refontification cycles.

With a prefix argument, use that many cycles.  An ordinary invocation
runs once.  Show results in an ephemeral diagnostics buffer."
  (interactive "P")
  (let* ((count (if iterations (prefix-numeric-value iterations) 1))
         (rows (monad-font-lock-profile-measure count))
         (report (monad-font-lock-profile-format rows)))
    (with-current-buffer (get-buffer-create "*Monad Font-Lock Profile*")
      (let ((inhibit-read-only t))
        (erase-buffer)
        (insert (format "Monad font-lock profile | %d pass(es)\n\n" count)
                report)
        (special-mode)))
    (display-buffer "*Monad Font-Lock Profile*")
    rows))

;;; Package Registration

(provide 'monad-font-lock-profile)
;;; monad-font-lock-profile.el ends here
