;;; goal-overview-perf.el --- Goal table benchmark -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Repeated, deterministic measurements of existing-overlay table construction.
;; These results are observational, not machine-independent performance gates.

;;; Code:

(require 'monad-mode)
(require 'monad-goals)
(require 'monad-goal-overview)

(let ((count 600)
      (iterations 15))
  (with-temp-buffer
    (monad-mode)
    (dotimes (index count)
      (let ((begin (point)))
        (insert (format "definition%d : Type\n" index))
        (monad-goals-add index begin (point))))
    (let ((started (float-time)))
      (dotimes (_ iterations)
        (unless (= (length (monad-goal-overview--entries (current-buffer)))
                   count)
          (error "Goal overview lost indexed goals")))
      (princ (format "MONAD BENCH / GOAL OVERVIEW: %d rows x %d samples: %.4fs\n"
                     count iterations (- (float-time) started))))
    (monad-goals-clear)))

(provide 'goal-overview-perf)
;;; goal-overview-perf.el ends here
