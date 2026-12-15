;;; monad-cycle03-doctor-test.el --- Recursive quality-gate ERT -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Guard the invariant that recursive source linting is complete and
;; fail-closed; fake checkers avoid imposing network-installed dependencies
;; on the ordinary ERT suite.

;;; Code:

(require 'ert)
(require 'cl-lib)
(require 'monad-doctor)

;;; Quality Gate Invariants

(ert-deftest monad-cycle03-doctor-collects-all-files-after-failure ()
  "Doctor must inspect later files after a checker reports problems."
  (let ((root (make-temp-file "monad-cycle03-doctor-" t))
        checked)
    (unwind-protect
        (progn
          (make-directory (expand-file-name "nested/deeper" root) t)
          (dolist (name '("a.el" "nested/b.el" "nested/deeper/c.el"))
            (with-temp-file (expand-file-name name root)
              (insert ";;; file.el --- Fixture -*- lexical-binding: t; -*-\n")))
          (cl-letf (((symbol-function 'monad-doctor--checkdoc-file)
                     (lambda (file)
                       (push (file-relative-name file root) checked)
                       (and (string-suffix-p "b.el" file)
                            '("nested/b.el:1: Synthetic Checkdoc failure")))))
            (should-not (monad-doctor-run root '(checkdoc))))
          (should (equal (sort checked #'string<)
                         '("a.el" "nested/b.el" "nested/deeper/c.el"))))
      (delete-directory root t))))

(ert-deftest monad-cycle03-doctor-checker-exception-fails-closed ()
  "Doctor reports checker exceptions rather than returning success."
  (let ((root (make-temp-file "monad-cycle03-doctor-errors-" t)))
    (unwind-protect
        (progn
          (with-temp-file (expand-file-name "broken.el" root)
            (insert ";;; fixture\n"))
          (cl-letf (((symbol-function 'monad-doctor--checkdoc-file)
                     (lambda (_file) (error "Synthetic checker crash"))))
            (should-not (monad-doctor-run root '(checkdoc)))))
      (delete-directory root t))))

;;; Package Registration

(provide 'monad-cycle03-doctor-test)
;;; monad-cycle03-doctor-test.el ends here
