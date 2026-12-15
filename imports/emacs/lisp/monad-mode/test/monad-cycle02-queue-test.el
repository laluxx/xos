;;; monad-cycle02-queue-test.el --- Character queue contracts -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Exhaustive externally observable contracts for the Agda2 FIFO port.

;;; Code:

(require 'ert)
(require 'monad-interaction-queue)

;;; Construction and Conversion

(ert-deftest monad-cycle02-queue-empty ()
  "An empty queue converts to an empty string."
  (let ((queue (monad-interaction-queue-empty)))
    (should (equal (monad-interaction-queue-to-string queue) ""))
    (should (equal (car queue) nil))
    (should (equal (cdr queue) nil))))

(ert-deftest monad-cycle02-queue-round-trip ()
  "Queue conversion preserves each code point, including Unicode."
  (should (equal (monad-interaction-queue-to-string
                  (monad-interaction-queue-from-string "Π ∷ λ →\n"))
                 "Π ∷ λ →\n")))

;;; FIFO Append and Prefix Semantics

(ert-deftest monad-cycle02-queue-append-order ()
  "Appending several messages preserves character order."
  (let ((queue (monad-interaction-queue-empty)))
    (should (eq queue (monad-interaction-queue-enqueue queue "first")))
    (monad-interaction-queue-enqueue queue ":")
    (monad-interaction-queue-enqueue queue "second")
    (should (equal (monad-interaction-queue-to-string queue)
                   "first:second"))))

(ert-deftest monad-cycle02-queue-empty-append-is-no-op ()
  "Appending an empty string preserves both list structure and contents."
  (let* ((queue (monad-interaction-queue-from-string "abc"))
         (head (car queue))
         (tail (cdr queue)))
    (monad-interaction-queue-enqueue queue "")
    (should (eq head (car queue)))
    (should (eq tail (cdr queue)))
    (should (equal (monad-interaction-queue-to-string queue) "abc"))))

(ert-deftest monad-cycle02-queue-prefix-accepts-complete-and-empty ()
  "Both empty and complete protocol prefixes match."
  (let ((queue (monad-interaction-queue-from-string "abc")))
    (should (monad-interaction-queue-is-prefix-of "" queue))
    (should (monad-interaction-queue-is-prefix-of "abc" queue))
    (should (monad-interaction-queue-is-prefix-of "ab" queue))))

(ert-deftest monad-cycle02-queue-prefix-rejects-nonprefix ()
  "A mismatched or too-long prefix fails without consuming the queue."
  (let ((queue (monad-interaction-queue-from-string "abc")))
    (should-not (monad-interaction-queue-is-prefix-of "ax" queue))
    (should-not (monad-interaction-queue-is-prefix-of "abcd" queue))
    (should (equal (monad-interaction-queue-to-string queue) "abc"))))

(ert-deftest monad-cycle02-queue-last-cons-invariant ()
  "The tail pointer remains the physical last cell after each enqueue."
  (let ((queue (monad-interaction-queue-empty)))
    (dolist (s '("a" "bc" "def" "ghij"))
      (monad-interaction-queue-enqueue queue s)
      (should (eq (cdr queue) (last (car queue)))))))

;;; Package Registration

(provide 'monad-cycle02-queue-test)
;;; monad-cycle02-queue-test.el ends here
