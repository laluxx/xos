;;; monad-cycle02-goals-test.el --- Proof-goal regression tests -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Source overlay and navigation contracts ported from Agda's interactive
;; goals; deliberately avoid claiming absent compiler protocol operations.

;;; Code:

(require 'ert)
(require 'monad-mode)
(require 'monad-goals)

;;; Goal Storage

(ert-deftest monad-cycle02-goals-no-markers-on-mode-start ()
  "Starting Monad mode does not inject Agda-style holes into source."
  (with-temp-buffer
    (insert "f : Nat\nf = ?\n")
    (monad-mode)
    (should-not monad-goals-mode)
    (should-not monad-goals--overlays)))

(ert-deftest monad-cycle02-goals-add-and-lookup ()
  "A compiler goal spans the requested source region."
  (with-temp-buffer
    (insert "f = ?")
    (monad-mode)
    (let ((overlay (monad-goals-add 42 5 6 "? : Nat")))
      (should (= (overlay-start overlay) 5))
      (should (= (overlay-end overlay) 6))
      (goto-char 5)
      (should (eq (monad-goals-at-point) overlay))
      (should (equal (overlay-get overlay 'help-echo) "? : Nat"))
      (monad-goals-clear)
      (should-not (overlay-buffer overlay)))))

(ert-deftest monad-cycle02-goals-reject-malformed-ranges ()
  "The editor rejects invalid compiler source intervals."
  (with-temp-buffer
    (insert "abc")
    (monad-mode)
    (should-error (monad-goals-add 0 0 2))
    (should-error (monad-goals-add 0 3 2))
    (should-error (monad-goals-add 0 2 999))
    (should-not monad-goals--overlays)))

(ert-deftest monad-cycle02-goals-duplicate-id-replaces ()
  "A repeated goal ID does not leak the old overlay."
  (with-temp-buffer
    (insert "abcde")
    (monad-mode)
    (let ((old (monad-goals-add 'g 1 2)))
      (monad-goals-add 'g 4 5)
      (should-not (overlay-buffer old))
      (should (= (length (monad-goals--live)) 1))
      (should (= (overlay-start (car monad-goals--overlays)) 4)))))

(ert-deftest monad-cycle02-goals-update-validates-before-clearing ()
  "Malformed batch updates do not destroy existing compiler goals."
  (with-temp-buffer
    (insert "abcdef")
    (monad-mode)
    (let ((old (monad-goals-add 1 2 3)))
      (should-error (monad-goals-replace-all '((2 0 4))))
      (should (overlay-buffer old))
      (should (= (length (monad-goals--live)) 1)))))

(ert-deftest monad-cycle02-goals-batch-replacement ()
  "A valid compiler batch replaces the entire set in source order."
  (with-temp-buffer
    (insert "abcdefgh")
    (monad-mode)
    (monad-goals-add 1 1 2)
    (let ((goals (monad-goals-replace-all '((20 6 7) (10 2 3)))))
      (should (= (length goals) 2))
      (should (= (overlay-start (car goals)) 2))
      (should (= (overlay-start (cadr goals)) 6)))))

;;; Navigation and Editing

(ert-deftest monad-cycle02-goals-next-previous-and-wrap ()
  "Navigation is ordered and wraps without editing source."
  (with-temp-buffer
    (insert "a? b? c?")
    (monad-mode)
    (monad-goals-add 'first 2 3)
    (monad-goals-add 'second 5 6)
    (monad-goals-add 'third 8 9)
    (goto-char 2)
    (monad-goals-next)
    (should (= (point) 5))
    (monad-goals-next)
    (should (= (point) 8))
    (monad-goals-next)
    (should (= (point) 2))
    (monad-goals-previous)
    (should (= (point) 8))))

(ert-deftest monad-cycle02-goals-no-wrap-signals ()
  "Disabling wrap makes the end-of-goals condition explicit."
  (with-temp-buffer
    (insert "a?")
    (monad-mode)
    (monad-goals-add 1 2 3)
    (let ((monad-goals-wrap-navigation nil))
      (goto-char 2)
      (should-error (monad-goals-next)))))

(ert-deftest monad-cycle02-goals-give-edits-text-only-on-command ()
  "Explicit give replaces a source hole and retires its overlay."
  (with-temp-buffer
    (insert "f = ?")
    (monad-mode)
    (monad-goals-add 1 5 6)
    (goto-char 5)
    (monad-goals-give "zero")
    (should (equal (buffer-string) "f = zero"))
    (should-not monad-goals--overlays)))

(ert-deftest monad-cycle02-goals-give-without-target-does-not-edit ()
  "An accidental give outside a goal never modifies the buffer."
  (with-temp-buffer
    (insert "f = zero")
    (monad-mode)
    (should-error (monad-goals-give "suc zero"))
    (should (equal (buffer-string) "f = zero"))))

;;; Opt-in Editing Keys

(ert-deftest monad-cycle02-goals-existing-keymap-is-unchanged ()
  "Opt-in goal commands do not override Monad's default j/k/TAB."
  (with-temp-buffer
    (monad-mode)
    (let ((j (key-binding (kbd "j")))
          (tab (key-binding (kbd "TAB"))))
      (monad-goals-mode 1)
      (should (eq j (key-binding (kbd "j"))))
      (should (eq tab (key-binding (kbd "TAB"))))
      (should (eq (key-binding (kbd "C-c C-g n")) #'monad-goals-next))
      (monad-goals-mode -1))))

(ert-deftest monad-cycle02-goals-disable-clears-owned-overlays ()
  "Disabling the goal minor mode frees its temporary source overlays."
  (with-temp-buffer
    (insert "? ?")
    (monad-mode)
    (monad-goals-mode 1)
    (let ((overlay (monad-goals-add 1 1 2)))
      (monad-goals-mode -1)
      (should-not (overlay-buffer overlay))
      (should-not monad-goals--overlays))))

;;; Package Registration

(provide 'monad-cycle02-goals-test)
;;; monad-cycle02-goals-test.el ends here
