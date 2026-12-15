;;; monad-cycle02-profile-test.el --- Detailed font-lock profile ERT -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Regression tests for Cycle 02 performance diagnostics.  The benchmark
;; presentation exposes both total percentage and cost per matcher call.

;;; Code:

(require 'ert)
(require 'monad-font-lock-profile)

;;; Formatted Diagnostics

(ert-deftest monad-cycle02-profiler-show-average-and-share ()
  "The profiler reports mean call cost and total matcher time share."
  (let ((report
         (monad-font-lock-profile-format
          '((monad-arrow-matcher 4 2 0.004)
            (monad-bang-matcher 2 1 0.006)))))
    (should (string-match-p "AVG (ms)" report))
    (should (string-match-p "SHARE" report))
    (should (string-match-p "60.0%" report))
    (should (string-match-p "1.000" report))))

(ert-deftest monad-cycle02-profiler-handles-empty-results ()
  "A source buffer with no invoked matchers has a legible report."
  (let ((report (monad-font-lock-profile-format nil)))
    (should (string-match-p "MATCHER" report))
    (should (string-match-p "TOTAL" report))))

(ert-deftest monad-cycle02-profiler-zero-call-count ()
  "Zero invocation counts never divide by zero when formatting data."
  (let ((report
         (monad-font-lock-profile-format '((monad-arrow-matcher 0 0 0.0)))))
    (should (string-match-p "0.000" report))
    (should (string-match-p "0.0%" report))))

;;; Package Registration

(provide 'monad-cycle02-profile-test)
;;; monad-cycle02-profile-test.el ends here
