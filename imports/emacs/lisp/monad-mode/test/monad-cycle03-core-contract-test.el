;;; monad-cycle03-core-contract-test.el --- Legacy core behavior ERT -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; These are characterization tests for existing Monad-mode code.  Nothing
;; from the historical Xref/Imenu/Eldoc implementation is moved during this
;; cycle because a green runtime baseline could not be established here.
;; Keep these tests in place before performing a test-first extraction.

;;; Code:

(require 'ert)
(require 'monad-mode)
(require 'xref)

;;; Haskell-Style Signatures and Imenu

(ert-deftest monad-cycle03-core-haskell-style-signature ()
  "An existing typed define has a discoverable annotation."
  (with-temp-buffer
    (insert "define identity :: Nat → Nat\n")
    (monad-mode)
    (should (equal (monad--haskell-define-signature "identity")
                   ":: Nat → Nat"))))

(ert-deftest monad-cycle03-core-imenu-preserves-define-names ()
  "Imenu still indexes legacy define-based Monad functions."
  (with-temp-buffer
    (insert "(define (identity x) x)\n")
    (monad-mode)
    (let ((names (mapcar (lambda (item)
                           (substring-no-properties (car item)))
                         (monad--imenu-build-index))))
      (should (member "identity" names)))))

;;; Xref

(ert-deftest monad-cycle03-core-xref-identifier ()
  "An identifier under point remains available to the Xref backend."
  (with-temp-buffer
    (insert "define identity :: Nat\n")
    (monad-mode)
    (goto-char 10)
    (should (eq (monad-xref-backend) 'monad))
    (should (equal (xref-backend-identifier-at-point 'monad)
                   "identity"))))

(ert-deftest monad-cycle03-core-xref-local-definition ()
  "Xref continues to find a local define in the source buffer."
  (with-temp-buffer
    (insert "(define (identity x) x)\n")
    (monad-mode)
    (let ((results (xref-backend-definitions 'monad "identity")))
      (should results)
      (should (equal (xref-item-summary (car results)) "identity")))))

;;; Original Keybindings

(ert-deftest monad-cycle03-core-navigation-key-contracts ()
  "The original editing keys remain mapped to Monad implementations."
  (with-temp-buffer
    (monad-mode)
    (should (eq (key-binding (kbd "TAB")) #'monad-tab))
    (should (eq (key-binding (kbd "j")) #'monad-guard-j))
    (should (eq (key-binding (kbd "k")) #'monad-guard-k))
    (should (eq (key-binding (kbd "C-c C-c"))
                #'monad-compile-and-run))))

;;; Package Registration

(provide 'monad-cycle03-core-contract-test)
;;; monad-cycle03-core-contract-test.el ends here
