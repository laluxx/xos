;;; status-info-perf.el --- Interactive display benchmarks -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Benchmark interaction requests with and without mode-line observation,
;; and bounded information rendering.  The batch fixture stubs window
;; display only; real buffer writes, history, callbacks and hooks run.
;; Measurements are informational until collected on actual Emacs hardware.

;;; Code:

(require 'benchmark)
(require 'cl-lib)
(require 'monad-mode)
(require 'monad-status)
(require 'monad-info)

;;; Reporting

(defun monad-benchmark-status-info--measure (name iterations body)
  "Time BODY for ITERATIONS invocations and print a row named NAME."
  (let* ((result (benchmark-run iterations (funcall body)))
         (seconds (car result)))
    (princ (format "  %-28s %6d  %9.4fs  %10.1f us/op  %d GC\n"
                   name iterations seconds
                   (/ (* 1000000.0 seconds) iterations)
                   (nth 1 result)))))

;;; Fixtures

(defun monad-benchmark-status-info-run ()
  "Measure editor presentation costs with no external compiler server."
  (princ "\nMONAD MODE | STATUS AND INFORMATION BENCHMARK\n")
  (princ (format "  Emacs %s\n" emacs-version))
  (princ "  Operation                     Runs    Elapsed       us/op  GC\n")
  (with-temp-buffer
    (monad-mode)
    (setq-local monad-interaction-backend
                (lambda (_request reply) (funcall reply 'ok "ok")))
    (monad-benchmark-status-info--measure
     "Requests, no observers" 1000
     (lambda () (monad-interaction-submit 'load nil)))
    (monad-status-mode 1)
    (monad-benchmark-status-info--measure
     "Requests, status enabled" 1000
     (lambda () (monad-interaction-submit 'load nil)))
    (monad-status-mode -1)
    (cl-letf (((symbol-function 'display-buffer)
               (lambda (&rest _args) nil)))
      (monad-info-mode 1)
      (unwind-protect
          (progn
            (monad-benchmark-status-info--measure
             "Information/history update" 200
             (lambda () (monad-interaction-show-info
                         "Type" "Vec Nat → Nat\n/tmp/example.mon:14:2")))
            (monad-benchmark-status-info--measure
             "Status notification sanitize" 500
             (lambda () (monad-status--clean-message "checking\nmodule"))))
        (monad-info-mode -1))))
  (princ "  NOTE: Compare on same Emacs version, host and corpus.\n"))

(monad-benchmark-status-info-run)

;;; Package Registration

(provide 'status-info-perf)
;;; status-info-perf.el ends here
