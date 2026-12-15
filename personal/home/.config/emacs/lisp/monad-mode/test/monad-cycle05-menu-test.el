;;; monad-cycle05-menu-test.el --- Agda2 menu parity checks -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Context-aware Agda2-inspired menu commands must use the existing Monad
;; interaction backend and goal overlays, not fabricate compiler responses.

;;; Code:

(require 'ert)
(require 'monad-mode)
(require 'monad-goals)
(require 'monad-agda-menu)

(ert-deftest monad-cycle05-menu-contains-each-feature-family ()
  "The menu exposes editor, goal, inspection and compiler sections."
  (dolist (category '("Goals" "Inspect" "Navigate" "Compiler" "Edit"))
    (should (assoc category (cdr monad-agda-menu--spec)))))

(ert-deftest monad-cycle05-menu-disabled-without-compiler ()
  "Compiler actions stay disabled without a configured backend."
  (with-temp-buffer
    (monad-mode)
    (let ((monad-interaction-backend nil))
      (should-not (monad-agda-menu--backend-ready-p))
      (should-not (monad-agda-menu--goal-ready-p)))))

(ert-deftest monad-cycle05-menu-goal-requires-backend-and-overlay ()
  "An annotated goal alone does not falsely enable checked commands."
  (with-temp-buffer
    (insert "?\n")
    (monad-mode)
    (monad-goals-add 1 1 2)
    (goto-char 1)
    (let ((monad-interaction-backend nil))
      (should-not (monad-agda-menu--goal-ready-p)))
    (let ((monad-interaction-backend #'ignore))
      (should (monad-agda-menu--goal-ready-p)))
    (monad-goals-clear)))

(ert-deftest monad-cycle05-menu-is-opt-in ()
  "Installing the menu does not mutate the major mode's keymap."
  (with-temp-buffer
    (monad-mode)
    (let ((old (lookup-key monad-mode-map (kbd "C-c C-i"))))
      (unwind-protect
          (progn
            (monad-agda-menu-mode 1)
            (should monad-agda-menu-mode))
        (monad-agda-menu-mode -1))
      (should (equal old (lookup-key monad-mode-map (kbd "C-c C-i")))))))

(ert-deftest monad-cycle05-menu-requires-monad-buffer ()
  "The menu does not activate in arbitrary non-Monad buffers."
  (with-temp-buffer
    (should-error (monad-agda-menu-mode 1) :type 'user-error)
    (should-not monad-agda-menu-mode)))

(ert-deftest monad-cycle05-menu-actions-have-implementations ()
  "Every advertised menu action resolves to a real Elisp command."
  (dolist (section (cdr monad-agda-menu--spec))
    (dolist (item (cdr section))
      (should (vectorp item))
      (should (commandp (aref item 1))))))

(provide 'monad-cycle05-menu-test)
;;; monad-cycle05-menu-test.el ends here
