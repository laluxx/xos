;;; monad-cycle03-source-edits-test.el --- Safe source edit tests -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Test the compiler edit contract independently of a running compiler.
;; Each failure must leave the original source unchanged.

;;; Code:

(require 'ert)
(require 'monad-source-edits)

;;; Validation

(ert-deftest monad-cycle03-edits-reject-stale-tick ()
  "A modified source cannot receive an old compiler edit."
  (with-temp-buffer
    (insert "x = ?")
    (let ((tick (buffer-chars-modified-tick)))
      (insert "!")
      (should-error (monad-source-edits-apply
                     '((:start 5 :end 6 :expected "?" :text "zero")) tick)
                    :type 'user-error)
      (should (equal (buffer-string) "x = ?!")))))

(ert-deftest monad-cycle03-edits-reject-unexpected-substring ()
  "Equal-length but different source snippets are rejected."
  (with-temp-buffer
    (insert "f = zero")
    (let ((tick (buffer-chars-modified-tick)))
      (should-error (monad-source-edits-apply
                     '((:start 5 :end 9 :expected "True" :text "suc")) tick)
                    :type 'user-error)
      (should (equal (buffer-string) "f = zero")))))

(ert-deftest monad-cycle03-edits-reject-overlaps ()
  "Overlapping proposals do not partially change source."
  (with-temp-buffer
    (insert "abcdef")
    (let ((tick (buffer-chars-modified-tick)))
      (should-error
       (monad-source-edits-apply
        '((:start 1 :end 4 :expected "abc" :text "x")
          (:start 3 :end 5 :expected "cd" :text "y")) tick)
       :type 'user-error)
      (should (equal (buffer-string) "abcdef")))))

(ert-deftest monad-cycle03-edits-reject-duplicate-insertions ()
  "Two insertions at the same position have ambiguous ordering."
  (with-temp-buffer
    (insert "ab")
    (should-error
     (monad-source-edits-apply
      '((:start 2 :end 2 :expected "" :text "x")
        (:start 2 :end 2 :expected "" :text "y"))
      (buffer-chars-modified-tick))
     :type 'user-error)))

(ert-deftest monad-cycle03-edits-reject-incomplete-entry ()
  "All source edit fields are mandatory."
  (with-temp-buffer
    (insert "a")
    (should-error
     (monad-source-edits-apply '((:start 1 :end 2 :text "z"))
                               (buffer-chars-modified-tick))
     :type 'user-error)))

(ert-deftest monad-cycle03-edits-respect-narrowing ()
  "The compiler cannot edit text hidden by buffer narrowing."
  (with-temp-buffer
    (insert "abc\nxyz")
    (narrow-to-region 5 8)
    (should-error
     (monad-source-edits-apply
      '((:start 1 :end 2 :expected "a" :text "A"))
      (buffer-chars-modified-tick))
     :type 'user-error)
    (widen)
    (should (equal (buffer-string) "abc\nxyz"))))

;;; Successful Transactions

(ert-deftest monad-cycle03-edits-apply-right-to-left ()
  "Source offsets remain valid through a multi-edit transaction."
  (with-temp-buffer
    (insert "a + b")
    (let ((tick (buffer-chars-modified-tick)))
      (should (= 2 (monad-source-edits-apply
                    '((:start 1 :end 2 :expected "a" :text "alpha")
                      (:start 5 :end 6 :expected "b" :text "beta")) tick)))
      (should (equal (buffer-string) "alpha + beta")))))

(ert-deftest monad-cycle03-edits-accept-adjacent-and-unicode ()
  "Adjacent Unicode replacements preserve character offsets."
  (with-temp-buffer
    (insert "λ→?")
    (let ((tick (buffer-chars-modified-tick)))
      (monad-source-edits-apply
       '((:start 1 :end 2 :expected "λ" :text "Π")
         (:start 2 :end 3 :expected "→" :text "⇒")) tick)
      (should (equal (buffer-string) "Π⇒?")))))

(ert-deftest monad-cycle03-edits-refuse-read-only ()
  "A read-only buffer cannot be rewritten by a compiler response."
  (with-temp-buffer
    (insert "?")
    (setq buffer-read-only t)
    (let ((tick (buffer-chars-modified-tick)))
      (should-error
       (monad-source-edits-apply
        '((:start 1 :end 2 :expected "?" :text "zero")) tick))
      (should (equal (buffer-string) "?")))))

;;; Package Registration

(provide 'monad-cycle03-source-edits-test)
;;; monad-cycle03-source-edits-test.el ends here
