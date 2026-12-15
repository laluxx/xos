;;; monad-cycle04-clauses-test.el --- Equation and fold ERT -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Test source-preserving Agda-style clause movement/folding, modifier keys,
;; lifecycle, editing invalidation, and the original mode's fallback behavior.

;;; Code:

(require 'ert)
(require 'monad-mode)
(require 'monad-declarations)
(require 'monad-clauses)

(defmacro monad-cycle04-with-clause-source (text &rest body)
  "Run BODY in a temporary Monad buffer with TEXT as its contents."
  (declare (indent 1) (debug t))
  `(with-temp-buffer
     (insert ,text)
     (goto-char (point-min))
     (monad-mode)
     ,@body))

(defconst monad-cycle04-fold-source
  "step : Nat → Nat
step zero = zero
step (suc n) =
  case n of
    zero -> zero
    suc m -> step m
other : Nat → Nat
other n = n
"
  "Fixture with one single-line and one multiline equation.")

;;; Inter-Clause Navigation

(ert-deftest monad-cycle04-clauses-next-prev-and-scoped-forward ()
  "Move among clauses without accidentally visiting another function."
  (monad-cycle04-with-clause-source monad-cycle04-fold-source
    (goto-char (point-min))
    (search-forward "step zero")
    (beginning-of-line)
    (monad-clauses-next-in-function)
    (should (looking-at-p "step (suc n)"))
    (should-error (monad-clauses-next-in-function) :type 'user-error)
    (monad-clauses-next)
    (should (looking-at-p "other n"))
    (monad-clauses-previous)
    (should (looking-at-p "step (suc n)"))))

(ert-deftest monad-cycle04-clauses-next-from-type-signature ()
  "Navigate to the first equation from its declared type."
  (monad-cycle04-with-clause-source monad-cycle04-fold-source
    (goto-char (point-min))
    (should (eq 'clause
                (monad-declarations-entry-kind
                 (monad-clauses--current))))
    (monad-clauses-next-in-function)
    (should (looking-at-p "step zero"))))

(ert-deftest monad-cycle04-clauses-prev-in-current-function ()
  "Reverse navigation does not cross function boundaries."
  (monad-cycle04-with-clause-source monad-cycle04-fold-source
    (search-forward "step (suc n)")
    (beginning-of-line)
    (monad-clauses-previous-in-function)
    (should (looking-at-p "step zero"))
    (should-error (monad-clauses-previous-in-function) :type 'user-error)))

(ert-deftest monad-cycle04-clauses-missing-equations-signal-helpfully ()
  "A file with no indexed equations cannot navigate to another clause."
  (monad-cycle04-with-clause-source "data Foo : Set where\n  a : Foo\n"
    (should-error (monad-clauses-next) :type 'user-error)
    (should-error (monad-clauses-toggle-fold) :type 'user-error)))

;;; Fold Rendering and Cleanup

(ert-deftest monad-cycle04-clauses-tab-folds-only-current-clause ()
  "Folding hides the current equation body, not subsequent declarations."
  (monad-cycle04-with-clause-source monad-cycle04-fold-source
    (goto-char (point-min))
    (search-forward "step (suc n)")
    (beginning-of-line)
    (let ((text (buffer-string))
          (tick (buffer-chars-modified-tick)))
      (monad-clauses-mode 1)
      (unwind-protect
          (progn
            (monad-clauses-tab)
            (let ((fold (car monad-clauses--folds)))
              (should (overlayp fold))
              (should (string-match-p "\\.\\.\\."
                                      (overlay-get fold 'display)))
              (should (<= (overlay-end fold)
                          (save-excursion
                            (search-forward "other :")
                            (line-beginning-position))))
              (should (= tick (buffer-chars-modified-tick)))
              (should (equal text (buffer-string))))
            (monad-clauses-tab)
            (should-not monad-clauses--folds))
        (monad-clauses-mode -1)))))

(ert-deftest monad-cycle04-clauses-tab-folds-multiline-function-bodies ()
  "TAB folds all multiline clauses together and leaves one-line clauses shown."
  (monad-cycle04-with-clause-source
      (concat
       "instruction-corresponds? : RuntimeInstruction → EffectInstruction → Bool\n"
       "instruction-corresponds? (HPrimitive (RuntimeBind id _) op args) (Compute other otherOp operands) =\n"
       "  nat-equal? id other and operation-equal op otherOp and\n"
       "  atoms-correspond? args operands\n"
       "instruction-corresponds? (HCall (RuntimeBind id _) name args) (Invoke other otherName operands) =\n"
       "  nat-equal? id other and primStringEquality name otherName and\n"
       "  atoms-correspond? args operands\n"
       "instruction-corresponds? _ _ = False\n")
    (monad-clauses-mode 1)
    (unwind-protect
        (progn
          (search-forward "instruction-corresponds? (HPrimitive")
          (beginning-of-line)
          (should (eq (key-binding (kbd "TAB")) #'monad-clauses-tab))
          (call-interactively (key-binding (kbd "TAB")))
          (should (= 2 (length monad-clauses--folds)))
          (should (cl-every
                   (lambda (overlay)
                     (equal (substring-no-properties
                             (overlay-get overlay 'display))
                            " ...\n"))
                   monad-clauses--folds))
          (should-not
           (monad-clauses--fold-for
            (nth 2 (monad-clauses--equations))))
          (call-interactively (key-binding (kbd "TAB")))
          (should-not monad-clauses--folds))
      (monad-clauses-mode -1))))

(ert-deftest monad-cycle04-clauses-edit-clears-all-folds ()
  "Any source edit discards folded overlays before they become stale."
  (monad-cycle04-with-clause-source monad-cycle04-fold-source
    (monad-clauses-mode 1)
    (unwind-protect
        (progn
          (search-forward "step (suc n)")
          (monad-clauses-toggle-fold)
          (should (= 1 (length monad-clauses--folds)))
          (goto-char (point-max))
          (insert "; added later\n")
          (should-not monad-clauses--folds))
      (monad-clauses-mode -1))))

(ert-deftest monad-cycle04-clauses-disable-releases-fold-overlays ()
  "Disabling the minor mode releases all of its buffer-local overlays."
  (monad-cycle04-with-clause-source monad-cycle04-fold-source
    (monad-clauses-mode 1)
    (search-forward "step (suc n)")
    (let ((fold (monad-clauses-toggle-fold)))
      (monad-clauses-mode -1)
      (should-not (overlay-buffer fold))
      (should-not monad-clauses--folds))))

(ert-deftest monad-cycle04-clauses-folding-does-not-edit-read-only-source ()
  "Read-only source may be folded safely because only overlays change."
  (monad-cycle04-with-clause-source monad-cycle04-fold-source
    (setq buffer-read-only t)
    (unwind-protect
        (progn
          (search-forward "step (suc n)")
          (should (overlayp (monad-clauses-toggle-fold)))
          (should buffer-read-only))
      (setq buffer-read-only nil)
      (monad-clauses-clear-folds))))

;;; Modal Integration and Compatibility

(ert-deftest monad-cycle04-clauses-original-bindings-survive-when-disabled ()
  "Never replace Monad's original j/J/TAB outside the optional minor mode."
  (monad-cycle04-with-clause-source monad-cycle04-fold-source
    (should (eq (key-binding (kbd "j")) #'monad-guard-j))
    (should (eq (key-binding (kbd "J")) #'monad-guard-shift-j))
    (should (eq (key-binding (kbd "TAB")) #'monad-tab))))

(ert-deftest monad-cycle04-clauses-enable-offers-scoped-modal-bindings ()
  "Opting in makes j/J/TAB clause-aware while keeping an escape hatch."
  (monad-cycle04-with-clause-source monad-cycle04-fold-source
    (monad-clauses-mode 1)
    (unwind-protect
        (progn
          (should (eq (key-binding (kbd "j")) #'monad-clauses-j))
          (should (eq (key-binding (kbd "J")) #'monad-clauses-j-scoped))
          (should (eq (key-binding (kbd "TAB")) #'monad-clauses-tab)))
      (monad-clauses-mode -1))
    (should (eq (key-binding (kbd "TAB")) #'monad-tab))))

(ert-deftest monad-cycle04-clauses-index-and-clause-modes-compose ()
  "Both optional editor integrations can be enabled and disabled together."
  (monad-cycle04-with-clause-source monad-cycle04-fold-source
    (unwind-protect
        (progn
          (monad-declarations-mode 1)
          (monad-clauses-mode 1)
          (should (eq (key-binding (kbd "C-c C-n d"))
                      #'monad-declarations-jump)))
      (monad-clauses-mode -1)
      (monad-declarations-mode -1))))

(provide 'monad-cycle04-clauses-test)
;;; monad-cycle04-clauses-test.el ends here
