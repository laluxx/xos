;;; monad-tooling-test.el --- Tooling and profiling regressions -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Tests for the quality tooling introduced during the first modularization
;; cycle.  These run without package-lint because package-lint is an optional
;; third-party dependency used by the quality-gate targets.

;;; Code:

(require 'ert)
(require 'cl-lib)
(require 'monad-mode)
(require 'monad-doctor)
(require 'monad-font-lock-profile)

;;; Recursive Doctor Discovery

(ert-deftest monad-tooling-doctor-finds-nested-elisp-files ()
  "A new nested *.el file must be included without Makefile edits."
  (let ((root (make-temp-file "monad-doctor-" t)))
    (unwind-protect
        (progn
          (make-directory (expand-file-name "test/nested" root) t)
          (make-directory (expand-file-name ".packages/p" root) t)
          (make-directory (expand-file-name ".git/hooks" root) t)
          (dolist (name '("monad-mode.el" "test/nested/sample.el"
                          ".packages/p/third-party.el" ".git/hooks/internal.el"))
            (with-temp-file (expand-file-name name root)
              (insert ";;; test\n")))
          (should (equal (mapcar (lambda (path)
                                   (file-relative-name path root))
                                 (monad-doctor-files root))
                         '("monad-mode.el" "test/nested/sample.el"))))
      (delete-directory root t))))

(ert-deftest monad-tooling-doctor-rejects-unknown-checkers ()
  "Doctor must refuse an invalid checker instead of silently skipping it."
  (should-error (monad-doctor-run default-directory '(unknown-checker))
                :type 'user-error))

(ert-deftest monad-tooling-doctor-invokes-checkdoc-for-every-file ()
  "Recursive doctor visits nested files and records no false failures."
  (let ((root (make-temp-file "monad-doctor-visits-" t))
        (visited nil))
    (unwind-protect
        (progn
          (make-directory (expand-file-name "test" root) t)
          (with-temp-file (expand-file-name "mode.el" root)
            (insert ";;; stub\n"))
          (with-temp-file (expand-file-name "test/helper.el" root)
            (insert ";;; stub\n"))
          (cl-letf (((symbol-function 'monad-doctor--checkdoc-file)
                     (lambda (file) (push (file-relative-name file root)
                                          visited) nil)))
            (should (monad-doctor-run root '(checkdoc))))
          (should (equal (sort visited #'string<)
                         '("mode.el" "test/helper.el"))))
      (delete-directory root t))))

;;; Font-Lock Matcher Profiler

(defun monad-tooling--advice-count (symbol)
  "Count advice functions installed on SYMBOL."
  (let ((count 0))
    (advice-mapc (lambda (_function _props) (cl-incf count)) symbol)
    count))

(ert-deftest monad-tooling-profiler-requires-monad-mode ()
  "Profiling in a different major mode must yield an actionable error."
  (with-temp-buffer
    (emacs-lisp-mode)
    (should-error (monad-font-lock-profile-measure)
                  :type 'user-error)))

(ert-deftest monad-tooling-profiler-reports-shape-and-removes-advice ()
  "Profiling returns useful rows and leaves no instrumentation behind."
  (with-temp-buffer
    (insert "define [f :: Int -> Int] x -> x\n")
    (monad-mode)
    (font-lock-mode 1)
    (let* ((before (mapcar #'monad-tooling--advice-count
                           monad-font-lock-profile-matchers))
           (rows (monad-font-lock-profile-measure 2)))
      (should rows)
      (should (cl-every
               (lambda (row)
                 (and (= 4 (length row))
                      (symbolp (nth 0 row))
                      (natnump (nth 1 row))
                      (natnump (nth 2 row))
                      (numberp (nth 3 row))))
               rows))
      (should (equal before
                     (mapcar #'monad-tooling--advice-count
                             monad-font-lock-profile-matchers))))))

(ert-deftest monad-tooling-profiler-cleanup-on-fontification-error ()
  "A font-lock failure must never leave profiling advice installed."
  (with-temp-buffer
    (insert "define f :: Int\n")
    (monad-mode)
    (font-lock-mode 1)
    (let ((before (monad-tooling--advice-count
                   'monad-arrow-matcher)))
      (cl-letf (((symbol-function 'font-lock-ensure)
                 (lambda (&rest _) (error "Synthetic font-lock failure"))))
        (should-error (monad-font-lock-profile-measure 1)))
      (should (= before (monad-tooling--advice-count
                         'monad-arrow-matcher))))))

(provide 'monad-tooling-test)
;;; monad-tooling-test.el ends here
