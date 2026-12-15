;;; batch-ert.el --- Headless project-wide ERT runner -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Automatically loads every nested *-test.el file before invoking ERT.
;; The normal ERT reporter prints every test and detailed failure trace;
;; the additional summary makes regressions visible at a glance.

;;; Code:

(require 'ert)
(require 'cl-lib)
(require 'subr-x)

;;; Discovery

(defvar monad-tests-selector nil
  "ERT selector used by the batch runner, or nil for the full suite.")

(defun monad-tests--files (&optional root)
  "Return all project test files, recursively, relative to ROOT."
  (let ((directory (file-name-as-directory
                    (expand-file-name (or root default-directory)))))
    (sort (directory-files-recursively
           (expand-file-name "test" directory) "-test\\.el\\'")
          #'string<)))

;;; Execution

(defun monad-tests--suite-label (name)
  "Classify ERT test NAME for the batch overview."
  (cond
   ((string-prefix-p "monad-cycle09-" name) "Cycle 09")
   ((string-prefix-p "monad-cycle06-" name) "Cycle 06")
   ((string-prefix-p "monad-cycle05-" name) "Cycle 05")
   ((string-prefix-p "monad-cycle04-" name) "Cycle 04")
   ((string-prefix-p "monad-cycle03-" name) "Cycle 03")
   ((string-prefix-p "monad-cycle02-" name) "Cycle 02")
   ((string-match-p "\\`monad-.*agda" name) "Agda parity")
   ((string-match-p "\\`monad-performance-" name) "Performance")
   (t "Baseline / tooling")))

(defun monad-tests--print-inventory (selector)
  "Print a deterministic test-suite inventory for SELECTOR."
  (let ((counts (make-hash-table :test #'equal)))
    (dolist (test (ert-select-tests selector t))
      (let ((group (monad-tests--suite-label
                    (symbol-name (ert-test-name test)))))
        (puthash group (1+ (gethash group counts 0)) counts)))
    (princ "  Coverage by test family:\n")
    (dolist (group '("Baseline / tooling" "Agda parity" "Cycle 02"
                     "Cycle 03" "Cycle 04" "Cycle 05" "Cycle 06"
                     "Cycle 09" "Performance"))
      (when (> (gethash group counts 0) 0)
        (princ (format "    %-22s %5d tests\n"
                       group (gethash group counts 0)))))))

(defun monad-tests-run ()
  "Load the project test suite and terminate Emacs with its result."
  (let* ((files (monad-tests--files))
         (env-selector (getenv "MONAD_TEST_SELECTOR"))
         (monad-tests-selector
          (let ((selector
                 (if (and env-selector (not (string-empty-p env-selector)))
                     env-selector
                   monad-tests-selector)))
            (if (equal (getenv "MONAD_PERF_STRICT") "1")
                selector
              (if selector
                  `(and ,selector
                        (not monad-performance-strict-whole-fontify-budget))
                '(not monad-performance-strict-whole-fontify-budget)))))
         (started (float-time)))
    (princ "\n===============================================================\n")
    (princ " MONAD MODE  |  HEADLESS ERT REGRESSION SUITE\n")
    (princ "===============================================================\n")
    (dolist (file files)
      (princ (format "  + %s\n" (file-relative-name file)))
      (load file nil 'nomessage))
    (princ (format "\n  Emacs %s | %d test modules loaded | selector: %S\n\n"
                   emacs-version
                   (length files) (or monad-tests-selector t)))
    (monad-tests--print-inventory (or monad-tests-selector t))
    (princ "\n")
    (when (null (ert-select-tests (or monad-tests-selector t) t))
      (princ "ERROR: selector matched zero tests; refusing a false PASS\n")
      (kill-emacs 2))
    (let* ((stats (ert-run-tests-batch (or monad-tests-selector t)))
           (total (ert-stats-total stats))
           (expected (ert-stats-completed-expected stats))
           (unexpected (ert-stats-completed-unexpected stats))
           (skipped (ert-stats-skipped stats)))
      (princ "\n---------------------------------------------------------------\n")
      (princ (format " RESULT  %d/%d expected  |  %d unexpected  |  %d skipped\n"
                     expected total unexpected skipped))
      (princ (format " Runtime: %.3fs | %s\n"
                     (- (float-time) started)
                     (if (and (zerop unexpected) (zerop skipped)) "PASS" "FAIL")))
      (princ "---------------------------------------------------------------\n")
      (kill-emacs (if (and (zerop unexpected) (zerop skipped)) 0 1)))))

(monad-tests-run)

;;; batch-ert.el ends here
