;;; declaration-index-perf.el --- Benchmark Monad declaration scanning -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Compare cold full-buffer indexing, cache reuse, post-edit rebuilds,
;; Imenu construction, scoped clause navigation and fold creation.  This
;; benchmark does not time the compiler or claim parser semantic correctness.
;; Set MONAD_BENCH_UNITS to a positive number to scale the synthetic source.

;;; Code:

(require 'benchmark)
(require 'cl-lib)
(require 'monad-mode)
(require 'monad-declarations)
(require 'monad-clauses)

;;; Fixture Generation

(defun monad-benchmark-index--units ()
  "Return the positive synthetic function count from the environment."
  (max 1 (string-to-number (or (getenv "MONAD_BENCH_UNITS") "1000"))))

(defun monad-benchmark-index--source (count)
  "Insert COUNT independently typed, two-clause functions."
  (insert "module Benchmark where\n")
  (dotimes (n count)
    (insert (format "  fn-%05d : Nat → Nat\n" n))
    (insert (format "  fn-%05d zero = zero\n" n))
    (insert (format "  fn-%05d (suc x) =\n    suc x\n" n))))

;;; Measurements

(defun monad-benchmark-index-run ()
  "Print timings for cold/warm indexes and clause editing services."
  (let ((count (monad-benchmark-index--units)))
    (with-temp-buffer
      (monad-benchmark-index--source count)
      (monad-mode)
      (let ((cold (benchmark-run 1 (monad-declarations-index)))
            warm edited imenu fold)
        (setq warm (benchmark-run 100 (monad-declarations-index)))
        (save-excursion
          (goto-char (point-max))
          (insert "; invalidate after edit\n"))
        (setq edited (benchmark-run 1 (monad-declarations-index)))
        (setq imenu (benchmark-run 10 (monad-declarations-imenu-index)))
        (save-excursion
          (goto-char (point-min))
          (search-forward "fn-00000 (suc")
          (setq fold (benchmark-run 20
                       (monad-clauses-toggle-fold)
                       (monad-clauses-toggle-fold))))
        (unless (= (1+ (* count 3)) (length (monad-declarations-index)))
          (error "Unexpected declaration index size in benchmark"))
        (princ (format "\nMonad declaration benchmark | %d functions\n" count))
        (princ (format "%-28s %12s %10s\n"
                       "OPERATION" "TIME (s)" "GC COUNT"))
        (princ (make-string 55 ?-))
        (princ "\n")
        (dolist (row `(("Cold index build x1" . ,cold)
                       ("Warm index query x100" . ,warm)
                       ("Post-edit rebuild x1" . ,edited)
                       ("Grouped Imenu x10" . ,imenu)
                       ("Fold/unfold x20" . ,fold)))
          (princ (format "%-28s %12.6f %10d\n"
                         (car row) (cadr row) (caddr row))))
        (princ (format "Index rebuilds: %d\n"
                       monad-declarations--build-count))))))

(monad-benchmark-index-run)

(provide 'monad-benchmark-declarations)
;;; declaration-index-perf.el ends here
