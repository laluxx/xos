;;; monad-cycle06-integration-test.el --- Compiler UI integration -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Exercise independent presentation modules together with a fake, serialized
;; Monad interaction backend.  These tests deliberately do not assert any
;; unimplemented compiler capabilities or undocumented wire compatibility.

;;; Code:

(require 'ert)
(require 'cl-lib)
(require 'monad-mode)
(require 'monad-info)
(require 'monad-status)

;;; Combined Compiler UI

(ert-deftest monad-cycle06-integration-type-query-renders-new-info-view ()
  "An actual interaction callback reaches the opt-in information buffer."
  (with-temp-buffer
    (insert "identity")
    (monad-mode)
    (let (complete)
      (setq monad-interaction-backend
            (lambda (_request done) (setq complete done)))
      (cl-letf (((symbol-function 'display-buffer)
                 (lambda (&rest _args) nil)))
        (unwind-protect
            (progn
              (monad-info-mode 1)
              (monad-status-mode 1)
              (goto-char 3)
              (monad-interaction-infer-type)
              (should (eq monad-status--phase 'busy))
              (funcall complete 'ok "Nat → Nat")
              (should (eq monad-status--phase 'idle))
              (should (= (length monad-info--entries) 1))
              (with-current-buffer monad-info--buffer
                (should (string-match-p "Nat → Nat" (buffer-string)))))
          (monad-info-mode -1)
          (monad-status-mode -1))))))

(ert-deftest monad-cycle06-integration-compiler-error-is-visible ()
  "A failed type query updates both the status and information view."
  (with-temp-buffer
    (insert "unknown")
    (monad-mode)
    (setq monad-interaction-backend
          (lambda (_request done) (funcall done 'error "not in scope")))
    (cl-letf (((symbol-function 'display-buffer)
               (lambda (&rest _args) nil)))
      (unwind-protect
          (progn
            (monad-info-mode 1)
            (monad-status-mode 1)
            (goto-char 3)
            (monad-interaction-infer-type)
            (should (eq monad-status--phase 'error))
            (should (string-match-p "error" (caar monad-info--entries)))
            (should (equal (cdar monad-info--entries) "not in scope")))
        (monad-info-mode -1)
        (monad-status-mode -1)))))

(ert-deftest monad-cycle06-integration-stale-callback-has-no-side-effects ()
  "A response after interaction reset cannot update info or status."
  (with-temp-buffer
    (insert "identity")
    (monad-mode)
    (let (complete)
      (setq monad-interaction-backend
            (lambda (_request done) (setq complete done)))
      (cl-letf (((symbol-function 'display-buffer)
                 (lambda (&rest _args) nil)))
        (unwind-protect
            (progn
              (monad-info-mode 1)
              (monad-status-mode 1)
              (goto-char 2)
              (monad-interaction-infer-type)
              (monad-interaction-reset)
              (funcall complete 'ok "incorrect stale data")
              (should (eq monad-status--phase 'idle))
              (should-not monad-info--entries)
              (should-not (buffer-live-p monad-info--buffer)))
          (monad-info-mode -1)
          (monad-status-mode -1))))))

(ert-deftest monad-cycle06-integration-keybindings-remain-untouched ()
  "Activating both modules cannot replace raw TAB or j behavior."
  (with-temp-buffer
    (monad-mode)
    (let ((tab (key-binding (kbd "TAB")))
          (j (key-binding (kbd "j")))
          (major-map monad-mode-map))
      (unwind-protect
          (progn
            (monad-info-mode 1)
            (monad-status-mode 1)
            (should (eq tab (key-binding (kbd "TAB"))))
            (should (eq j (key-binding (kbd "j"))))
            (should (eq major-map monad-mode-map)))
        (monad-info-mode -1)
        (monad-status-mode -1)))))

(ert-deftest monad-cycle06-integration-state-hooks-are-zero-cost-by-default ()
  "Without observers, interaction and information presentation stay legacy."
  (with-temp-buffer
    (monad-mode)
    (should-not monad-interaction-state-change-functions)
    (should-not monad-interaction-info-render-function)
    (should-not monad-status-mode)
    (should-not monad-info-mode)))

;;; Package Registration

(provide 'monad-cycle06-integration-test)
;;; monad-cycle06-integration-test.el ends here
