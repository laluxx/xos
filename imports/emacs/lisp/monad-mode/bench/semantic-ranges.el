;;; semantic-ranges.el --- Measure Monad semantic range updates -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Runs compiler-style annotation replacement on a realistic proof source.
;; These numbers are a performance baseline for subsequent Agda2 ports.
;; This benchmark complements, but does not replace, font-lock measurement.

;;; Code:

(require 'benchmark)
(require 'monad-mode)
(require 'monad-semantic-highlight)
(require 'monad-goals)

;;; Fixtures

(defun monad-benchmark-semantic-fixture (count)
  "Insert COUNT short definitions and return compiler range specifications."
  (let (tokens goals)
    (dotimes (n count)
      (let ((begin (point)))
        (insert (format "step-%d : Nat → Nat\n" n))
        (push (list begin (+ begin 4) '(function) t) tokens)
        (insert (format "step-%d n = ?\n" n))
        (let ((hole (- (point) 2)))
          (push (list n hole (1+ hole)) goals))))
    (list (nreverse tokens) (nreverse goals))))

;;; Measurements

(defun monad-benchmark-semantic-run ()
  "Time annotation replacement, goal installation, and cleanup."
  (let* ((raw (getenv "MONAD_BENCH_UNITS"))
         (count (max 1 (if raw (string-to-number raw) 250))))
    (with-temp-buffer
      (monad-mode)
      (pcase-let* ((`(,tokens ,goals)
                    (monad-benchmark-semantic-fixture count))
                   (before (buffer-string)))
        (monad-semantic-highlight-mode 1)
        (let ((semantic-time
               (benchmark-run 3
                 (apply #'monad-semantic-highlight-apply t tokens)))
              (goal-time
               (benchmark-run 3
                 (monad-goals-replace-all goals)))
              (cleanup-time
               (benchmark-run 3
                 (monad-semantic-highlight-clear)
                 (monad-goals-clear))))
          (unless (string= before (buffer-string))
            (error "Semantic benchmark modified source text"))
          (princ (format "\nMonad semantic benchmark | %d declarations | %d bytes\n"
                         count (buffer-size)))
          (princ (format "%-24s %12s %12s\n" "OPERATION" "TIME (s)" "GC COUNT"))
          (princ (make-string 52 ?-))
          (princ "\n")
          (dolist (row `(("Update categories" . ,semantic-time)
                         ("Replace goal overlays" . ,goal-time)
                         ("Cleanup overlays" . ,cleanup-time)))
            (princ (format "%-24s %12.6f %12d\n"
                           (car row) (car (cdr row)) (cadr (cdr row))))))))))

(monad-benchmark-semantic-run)

;;; Package Registration

(provide 'monad-benchmark-semantic)
;;; semantic-ranges.el ends here
