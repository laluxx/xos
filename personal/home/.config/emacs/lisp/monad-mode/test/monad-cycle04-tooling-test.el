;;; monad-cycle04-tooling-test.el --- Quality workflow ERT -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Verify that the recursive quality gate fails closed without losing
;; Checkdoc coverage when package-lint is unavailable.  These tests use
;; synthetic checkers and need no remote packages or compiler process.

;;; Code:

(require 'ert)
(require 'cl-lib)
(require 'monad-doctor)
(require 'monad-loader)

;;; Doctor Completeness

(ert-deftest monad-cycle04-doctor-keeps-checkdoc-when-linter-missing ()
  "Checkdoc visits all project files even when package-lint cannot load."
  (let ((root (make-temp-file "monad-cycle04-doctor-" t))
        (visited nil))
    (unwind-protect
        (progn
          (make-directory (expand-file-name "test/deep" root) t)
          (dolist (name '("source.el" "test/deep/test.el"))
            (with-temp-file (expand-file-name name root)
              (insert ";;; fixture -*- lexical-binding: t; -*-\n")))
          (cl-letf (((symbol-function 'monad-doctor--package-lint-available-p)
                     (lambda () nil))
                    ((symbol-function 'monad-doctor--checkdoc-file)
                     (lambda (file)
                       (push (file-relative-name file root) visited)
                       nil))
                    ((symbol-function 'monad-doctor--package-lint-file)
                     (lambda (_file) (ert-fail "Missing linter was invoked"))))
            (should-not (monad-doctor-run root '(checkdoc package-lint))))
          (should (equal (sort visited #'string<)
                         '("source.el" "test/deep/test.el"))))
      (delete-directory root t))))

(ert-deftest monad-cycle04-doctor-lints-only-package-entrypoint ()
  "Checkdoc covers all files while package-lint checks the distributable."
  (let ((root (make-temp-file "monad-cycle04-lint-scope-" t))
        (checked nil)
        (linted nil))
    (unwind-protect
        (progn
          (make-directory (expand-file-name "test" root))
          (dolist (name '("monad-mode.el" "monad-helper.el" "test/case.el"))
            (with-temp-file (expand-file-name name root)
              (insert ";;; fixture\n")))
          (cl-letf (((symbol-function 'monad-doctor--package-lint-available-p)
                     (lambda () t))
                    ((symbol-function 'monad-doctor--checkdoc-file)
                     (lambda (file)
                       (push (file-relative-name file root) checked)
                       nil))
                    ((symbol-function 'monad-doctor--package-lint-file)
                     (lambda (file)
                       (push (file-relative-name file root) linted)
                       nil)))
            (should (monad-doctor-run root '(checkdoc package-lint))))
          (should (equal (sort checked #'string<)
                         '("monad-helper.el" "monad-mode.el" "test/case.el")))
          (should (equal linted '("monad-mode.el"))))
      (delete-directory root t))))

;;; Agda Loader Adaptation

(ert-deftest monad-cycle04-loader-keeps-monad-file-associations ()
  "The Agda-derived loader recognizes Monad files without loading the IDE."
  (should (eq 'monad-mode (cdr (assoc "\\.mon\\'" auto-mode-alist)))))

(ert-deftest monad-cycle04-doctor-detects-new-nested-source-files ()
  "Source and test modules remain discoverable without a hand-maintained list."
  (let ((root (make-temp-file "monad-cycle04-files-" t)))
    (unwind-protect
        (progn
          (make-directory (expand-file-name "nested/tests" root) t)
          (with-temp-file (expand-file-name "nested/tests/case.el" root)
            (insert ";;; case.el --- Fixture\n"))
          (should (= 1 (length (monad-doctor-files root)))))
      (delete-directory root t))))

(provide 'monad-cycle04-tooling-test)
;;; monad-cycle04-tooling-test.el ends here
