;;; navigation-perf.el --- Source navigation performance probes -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Run through `make benchmark-navigation'.  Measures editor-only features:
;; declaration scanning and repeated successful definition lookup.  A fixed
;; synthetic source provides reproducible trends, but wall-clock numbers
;; are deliberately not treated as correctness tests.

;;; Code:

(require 'benchmark)
(require 'monad-mode)
(require 'monad-navigation)

;;; Workload

(defun monad-bench-navigation--insert-clauses (count)
  "Insert COUNT representative source functions into current buffer."
  (dotimes (number count)
    (insert (format "step%d : Nat → Nat\n" number)
            (format "step%d zero = zero\n" number)
            (format "step%d (suc n) = step%d n\n" number number))))

(defun monad-bench-navigation--report (label repeats thunk)
  "Print benchmark result for LABEL by calling THUNK REPEATS times."
  (let* ((result (benchmark-run repeats (funcall thunk)))
         (seconds (nth 0 result))
         (gc-count (nth 1 result)))
    (princ (format "  %-29s %9.4fs  %5d GC  (%d repeats)\n"
                   label seconds gc-count repeats))))

;;; Measurements

(defun monad-bench-navigation-run ()
  "Benchmark Monad's lexical index and Agda2-style local navigation."
  (princ "\nMonad navigation benchmarks (synthetic source; lower is better)\n")
  (with-temp-buffer
    (monad-bench-navigation--insert-clauses 1000)
    (monad-mode)
    (monad-bench-navigation--report
     "First complete index" 1 #'monad-declarations-index)
    (monad-bench-navigation--report
     "Warm index read" 1000 #'monad-declarations-index)
    (goto-char (point-max))
    (insert "main = step999 zero\n")
    (monad-declarations-index)
    (monad-bench-navigation--report
     "Indexed symbol resolution" 500
     (lambda () (monad-declarations-entries "step999")))
    (monad-bench-navigation--report
     "Definition jump and back" 200
     (lambda ()
       (goto-char (point-max))
       (search-backward "step999")
       (monad-navigation-goto-definition)
       (monad-navigation-go-back)))
    (monad-navigation-clear-history)))

(monad-bench-navigation-run)

(provide 'navigation-perf)
;;; navigation-perf.el ends here
