;;; monad-cycle05-declarations-test.el --- Source index regressions -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; A lexical index must not mistake source text embedded in multiline
;; literals for top-level declarations.  These are characterization tests
;; for a genuine source-index bug in Cycle 04.

;;; Code:

(require 'ert)
(require 'monad-mode)
(require 'monad-declarations)

(ert-deftest monad-cycle05-index-excludes-multiline-string-contents ()
  "Strings spanning lines do not create phantom Monad definitions."
  (with-temp-buffer
    (insert "(define (text)\n  \"line one\nfake : Nat\nfake n = n\")\nreal : Nat\nreal = zero\n")
    (monad-mode)
    (should (monad-declarations-entries "real"))
    (should-not (monad-declarations-entries "fake"))))

(ert-deftest monad-cycle05-index-excludes-multiline-string-binders ()
  "A source-shaped `define' inside a string remains text."
  (with-temp-buffer
    (insert "(define (example)\n  \"note\n(define (ghost x) x)\n\")\n")
    (monad-mode)
    (should (monad-declarations-entries "example"))
    (should-not (monad-declarations-entries "ghost"))))

(ert-deftest monad-cycle05-index-queries-do-not-move-point ()
  "Syntax-aware discovery must preserve the original buffer point."
  (with-temp-buffer
    (insert "example : String\nexample = \"first\nmissing = 1\nlast\"\n")
    (monad-mode)
    (goto-char 4)
    (let ((before (point))
          (tick (buffer-chars-modified-tick)))
      (should (monad-declarations-entries "example"))
      (should-not (monad-declarations-entries "missing"))
      (should (= before (point)))
      (should (= tick (buffer-chars-modified-tick))))))

(ert-deftest monad-cycle05-index-ignores-commentary-prose ()
  "The special Commentary documentation section is not source code."
  (with-temp-buffer
    (insert ";;; Commentary:\nphantom : Nat\nphantom = zero\n;;; Code:\nreal : Nat\n")
    (monad-mode)
    (should-not (monad-declarations-entries "phantom"))
    (should (monad-declarations-entries "real"))))

(provide 'monad-cycle05-declarations-test)
;;; monad-cycle05-declarations-test.el ends here
