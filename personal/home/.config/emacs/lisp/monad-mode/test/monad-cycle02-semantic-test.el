;;; monad-cycle02-semantic-test.el --- Compiler highlighting ERT -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Contracts for complete Agda2 highlighting categories and on-demand mode.

;;; Code:

(require 'ert)
(require 'cl-lib)
(require 'monad-mode)
(require 'monad-semantic-highlight)

;;; Face Inventory

(ert-deftest monad-cycle02-semantic-categories-are-complete ()
  "Every ported compiler semantic category refers to a declared face."
  (should (>= (length monad-semantic-highlight-faces) 35))
  (dolist (item monad-semantic-highlight-faces)
    (should (symbolp (car item)))
    (should (facep (cdr item)))))

(ert-deftest monad-cycle02-semantic-error-and-pattern-categories ()
  "The diagnostic classes and incomplete-pattern face are available."
  (dolist (category '(error errorwarning unsolvedmeta unsolvedconstraint
                     terminationproblem coverageproblem positivityproblem
                     incompletepattern missingdefinition typechecks))
    (should (assq category monad-semantic-highlight-faces))))

;;; Opt-in Integration

(ert-deftest monad-cycle02-semantic-disabled-by-default ()
  "A new Monad source buffer has no compiler-driven highlights active."
  (with-temp-buffer
    (monad-mode)
    (should-not monad-semantic-highlight-mode)
    (should-not monad-semantic-highlight-in-progress)))

(ert-deftest monad-cycle02-semantic-mode-toggles-cleanly ()
  "Activation installs category bindings; deactivation clears ranges."
  (with-temp-buffer
    (insert "proof")
    (monad-mode)
    (monad-semantic-highlight-mode 1)
    (should monad-semantic-highlight-in-progress)
    (should (assq 'function monad-annotation-bindings))
    (monad-semantic-highlight-apply nil '(1 4 (function) t))
    (should (get-text-property 1 'monad-annotation-annotated))
    (monad-semantic-highlight-mode -1)
    (should-not (get-text-property 1 'monad-annotation-annotated))
    (should-not monad-semantic-highlight-in-progress)))

(ert-deftest monad-cycle02-semantic-guard-does-not-apply-when-off ()
  "Guarded updates require a compiler highlighting session."
  (with-temp-buffer
    (insert "proof")
    (monad-mode)
    (monad-semantic-highlight-setup)
    (monad-semantic-highlight-add-annotations nil '(1 3 (function) t))
    (should-not (get-text-property 1 'monad-annotation-annotated))))

(ert-deftest monad-cycle02-semantic-source-not-modified ()
  "Semantic classifications leave the byte-for-byte source intact."
  (with-temp-buffer
    (insert "data 𝔹 : Set where\n  true : 𝔹\n")
    (monad-mode)
    (set-buffer-modified-p nil)
    (let ((snapshot (buffer-string)))
      (monad-semantic-highlight-setup)
      (monad-semantic-highlight-apply nil '(1 5 (datatype) t))
      (should (equal (buffer-string) snapshot))
      (should-not (buffer-modified-p)))))

;;; Compiler Annotation Files

(ert-deftest monad-cycle02-semantic-load-annotation-data ()
  "A serialized range list is applied without interpreting source text."
  (let ((file (make-temp-file "monad-annotations")))
    (unwind-protect
        (progn
          (with-temp-file file
            (insert "(nil (1 4 (function) t \"f\"))"))
          (with-temp-buffer
            (insert "test")
            (monad-mode)
            (monad-semantic-highlight-setup)
            (monad-semantic-highlight-load file)
            (should (equal (get-text-property 1 'help-echo) "f"))))
      (delete-file file))))

(ert-deftest monad-cycle02-semantic-load-and-delete ()
  "Temporary annotation files are removed after successful application."
  (let ((file (make-temp-file "monad-annotations")))
    (unwind-protect
        (progn
          (with-temp-file file
            (insert "(nil (1 3 (keyword) t))"))
          (with-temp-buffer
            (insert "code")
            (monad-mode)
            (monad-semantic-highlight-setup)
            (let ((monad-semantic-highlight-in-progress t))
              (monad-semantic-highlight-load-and-delete-action file))
            (should (get-text-property 1 'monad-annotation-annotated)))
          (should-not (file-exists-p file)))
      (when (file-exists-p file)
        (delete-file file)))))

;;; Package Registration

(provide 'monad-cycle02-semantic-test)
;;; monad-cycle02-semantic-test.el ends here
