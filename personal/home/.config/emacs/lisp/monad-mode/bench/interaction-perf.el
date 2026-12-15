;;; interaction-perf.el --- Benchmark Monad editor interactions -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Measures request queue throughput, validated multi-edit transactions,
;; and compiler diagnostic overlay refreshes.  This is an editor benchmark,
;; not a measurement of Monad compilation, proof checking or JSON IPC.

;;; Code:

(require 'benchmark)
(require 'monad-mode)
(require 'monad-interaction)
(require 'monad-source-edits)
(require 'monad-diagnostics)

;;; Fixture and Timer

(defun monad-benchmark-interaction--count ()
  "Return positive fixture count from MONAD_BENCH_UNITS, or the default."
  (max 1 (string-to-number (or (getenv "MONAD_BENCH_UNITS") "500"))))

(defun monad-benchmark-interaction--source (count)
  "Insert COUNT consecutive source clauses in the current buffer."
  (dotimes (n count)
    (insert (format "f-%04d : Nat\nf-%04d = ?\n" n n))))

(defun monad-benchmark-interaction--edits (count)
  "Generate COUNT stable, nonoverlapping edits from the source buffer."
  (let (specs)
    (save-excursion
      (goto-char (point-min))
      (dotimes (_ count)
        (search-forward " = ?")
        (let ((position (1- (point))))
          (push (list :start position :end (1+ position)
                      :expected "?" :text "zero") specs))))
    (nreverse specs)))

;;; Measurements

(defun monad-benchmark-interaction-run ()
  "Display timings for request dispatch, source edits and diagnostics."
  (let ((count (monad-benchmark-interaction--count))
        (requests 0))
    (with-temp-buffer
      (monad-mode)
      (setq monad-interaction-backend
            (lambda (_request done)
              (cl-incf requests)
              (funcall done 'ok t)))
      (let ((queue-time
             (benchmark-run 1
               (dotimes (_ count)
                 (monad-interaction-submit 'infer-type nil)))))
        (monad-benchmark-interaction--source count)
        (let* ((edits (monad-benchmark-interaction--edits count))
               (diagnostics (mapcar
                             (lambda (edit)
                               (list :severity 'warning
                                     :start (plist-get edit :start)
                                     :end (plist-get edit :end)
                                     :message "Unresolved type hole"))
                             edits))
               (original (buffer-string))
               (diagnostic-time
                (benchmark-run 3
                  (monad-diagnostics-replace diagnostics)))
               (edit-time
                (benchmark-run 1
                  (monad-source-edits-apply
                   edits (buffer-chars-modified-tick)))))
          (unless (= requests count)
            (error "Expected %d requests, got %d" count requests))
          (unless (and (string-match-p "zero" (buffer-string))
                       (not (string= original (buffer-string))))
            (error "Compiler edit benchmark produced no edits"))
          (princ (format "\nMonad interaction benchmark | %d clauses\n" count))
          (princ (format "%-27s %12s %10s\n"
                         "OPERATION" "TIME (s)" "GC COUNT"))
          (princ (make-string 54 ?-))
          (princ "\n")
          (dolist (row `(("Synchronous requests" . ,queue-time)
                         ("Diagnostic overlays x3" . ,diagnostic-time)
                         ("Validated source edits" . ,edit-time)))
            (princ (format "%-27s %12.6f %10d\n"
                           (car row) (cadr row) (caddr row))))
          (monad-diagnostics-clear))))))

(monad-benchmark-interaction-run)

;;; Package Registration

(provide 'monad-benchmark-interaction)
;;; interaction-perf.el ends here
