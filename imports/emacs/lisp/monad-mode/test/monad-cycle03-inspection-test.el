;;; monad-cycle03-inspection-test.el --- Agda-style inspection tests -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Test global information requests and backend-acknowledged display toggles.

;;; Code:

(require 'ert)
(require 'monad-mode)
(require 'monad-inspection)

;;; Global Commands

(ert-deftest monad-cycle03-inspection-global-command-kinds ()
  "Every inspection command emits its own documented request kind."
  (dolist (entry '((monad-inspection-show-goals show-goals)
                   (monad-inspection-show-constraints show-constraints)
                   (monad-inspection-module-contents module-contents)
                   (monad-inspection-program-version program-version)
                   (monad-inspection-search-about search-about "lemma")
                   (monad-inspection-why-in-scope why-in-scope "Nat")))
    (with-temp-buffer
      (monad-mode)
      (let (seen)
        (setq monad-interaction-backend
              (lambda (request _done)
                (setq seen (plist-get request :kind))))
        (if (caddr entry)
            (funcall (car entry) (caddr entry))
          (funcall (car entry)))
        (should (eq seen (cadr entry)))))))

(ert-deftest monad-cycle03-inspection-search-payload ()
  "A search request preserves the literal user query."
  (with-temp-buffer
    (monad-mode)
    (let (payload)
      (setq monad-interaction-backend
            (lambda (request _done)
              (setq payload (plist-get request :payload))))
      (monad-inspection-search-about "Vec A")
      (should (equal (plist-get payload :query) "Vec A")))))

;;; Toggle Acknowledgment

(ert-deftest monad-cycle03-inspection-implicit-ack ()
  "The implicit-argument setting changes only after backend success."
  (with-temp-buffer
    (monad-mode)
    (let (complete request)
      (setq monad-interaction-backend
            (lambda (r done) (setq request r complete done)))
      (monad-inspection-toggle-implicit)
      (should-not monad-inspection-show-implicit)
      (should (equal (plist-get (plist-get request :payload) :option)
                     "implicit-arguments"))
      (funcall complete 'ok t)
      (should monad-inspection-show-implicit))))

(ert-deftest monad-cycle03-inspection-irrelevant-error-keeps-state ()
  "An error reply does not change the irrelevant-argument setting."
  (with-temp-buffer
    (monad-mode)
    (let ((monad-interaction-info-buffer " *Cycle03 option*"))
      (unwind-protect
          (progn
            (setq monad-interaction-backend
                  (lambda (_request done) (funcall done 'error "unsupported")))
            (monad-inspection-toggle-irrelevant)
            (should-not monad-inspection-show-irrelevant))
        (when (get-buffer monad-interaction-info-buffer)
          (kill-buffer monad-interaction-info-buffer))))))

(ert-deftest monad-cycle03-inspection-keys-dont-override-toplevel ()
  "Opt-in global query bindings preserve existing Monad editing motion."
  (with-temp-buffer
    (monad-mode)
    (let ((tab (key-binding (kbd "TAB")))
          (ret (key-binding (kbd "RET"))))
      (monad-inspection-mode 1)
      (should (eq tab (key-binding (kbd "TAB"))))
      (should (eq ret (key-binding (kbd "RET"))))
      (should (eq (key-binding (kbd "C-c C-i ?"))
                  #'monad-inspection-show-goals))
      (monad-inspection-mode -1))))

;;; Package Registration

(provide 'monad-cycle03-inspection-test)
;;; monad-cycle03-inspection-test.el ends here
