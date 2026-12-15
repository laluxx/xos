;;; monad-cycle02-annotation-test.el --- Annotation contracts -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Characterization tests for every public family of Agda's annotation.el,
;; with buffer-owned property names adapted for Monad.

;;; Code:

(require 'ert)
(require 'cl-lib)
(require 'monad-annotation)

;;; Semantic Annotation Properties

(ert-deftest monad-cycle02-annotation-ranges-and-faces ()
  "Only the nominated interval receives its semantic category face."
  (with-temp-buffer
    (insert "abcdef")
    (setq monad-annotation-bindings
          '((function . font-lock-function-name-face)))
    (monad-annotation-annotate 2 4 '(function) t "Function" nil)
    (should-not (get-text-property 1 'monad-annotation-annotated))
    (should (get-text-property 2 'monad-annotation-annotated))
    (should (equal (get-text-property 2 'help-echo) "Function"))
    (should (get-text-property 3 'monad-annotation-token-based))
    (should-not (get-text-property 4 'monad-annotation-annotated))))

(ert-deftest monad-cycle02-annotation-merges-overlaps ()
  "Two annotation kinds remain present over their common interval."
  (with-temp-buffer
    (insert "abcdef")
    (setq monad-annotation-bindings
          '((datatype . font-lock-type-face)
            (function . font-lock-function-name-face)))
    (monad-annotation-annotate 2 5 '(datatype))
    (monad-annotation-annotate 3 6 '(function))
    (let ((faces (get-text-property 3 'monad-annotation-faces)))
      (should (memq 'font-lock-type-face faces))
      (should (memq 'font-lock-function-name-face faces)))
    (should (equal (get-text-property 2 'monad-annotation-faces)
                   '(font-lock-type-face)))))

(ert-deftest monad-cycle02-annotation-out-of-bounds-is-no-op ()
  "Invalid source spans do not annotate text."
  (with-temp-buffer
    (insert "xyz")
    (setq monad-annotation-bindings
          '((function . font-lock-function-name-face)))
    (monad-annotation-annotate 0 2 '(function))
    (monad-annotation-annotate 2 999 '(function))
    (monad-annotation-annotate 3 3 '(function))
    (should-not (get-text-property 1 'monad-annotation-annotated))
    (should-not (get-text-property 2 'monad-annotation-annotated))))

(ert-deftest monad-cycle02-annotation-hyperlink-and-help ()
  "A definition target and hover text are stored as local properties."
  (with-temp-buffer
    (insert "definition")
    (monad-annotation-annotate 1 5 '(unknown) nil "Go to declaration"
                               '("/tmp/example.mon" . 4))
    (should (equal (get-text-property 2 'monad-annotation-goto)
                   '("/tmp/example.mon" . 4)))
    (should (eq (get-text-property 2 'mouse-face) 'highlight))
    (should (equal (get-text-property 2 'help-echo)
                   "Go to declaration"))
    (should (keymapp (get-text-property 2 'keymap)))
    (should (get-text-property 2 'follow-link))))

;;; Cleanup, Token Boundaries, and Batch Updates

(ert-deftest monad-cycle02-annotation-remove-restores-unannotated ()
  "Cleanup removes owned annotation properties without removing text."
  (with-temp-buffer
    (insert "abcdef")
    (setq monad-annotation-bindings
          '((function . font-lock-function-name-face)))
    (monad-annotation-annotate 2 5 '(function) t "Tooltip")
    (let ((before (buffer-string)))
      (monad-annotation-remove-annotations)
      (should (equal (buffer-string) before))
      (should-not (get-text-property 2 'face))
      (should-not (get-text-property 2 'help-echo))
      (should-not (get-text-property 2 'monad-annotation-annotated)))))

(ert-deftest monad-cycle02-annotation-remove-only-token-based ()
  "Token cleanup preserves non-token annotations on disjoint spans."
  (with-temp-buffer
    (insert "abcdefgh")
    (setq monad-annotation-bindings
          '((function . font-lock-function-name-face)))
    (monad-annotation-annotate 1 3 '(function) t)
    (monad-annotation-annotate 5 7 '(function))
    (monad-annotation-remove-annotations t)
    (should-not (get-text-property 1 'monad-annotation-annotated))
    (should (get-text-property 5 'monad-annotation-annotated))))

(ert-deftest monad-cycle02-annotation-batch-ordered-replacement ()
  "A later token pass replaces previous compiler token ranges."
  (with-temp-buffer
    (insert "abcdefgh")
    (setq monad-annotation-bindings
          '((datatype . font-lock-type-face)
            (function . font-lock-function-name-face)))
    (monad-annotation-load "Jump" nil '(1 4 (datatype) t))
    (monad-annotation-load "Jump" t '(5 7 (function) t))
    (should-not (get-text-property 1 'monad-annotation-annotated))
    (should (get-text-property 5 'monad-annotation-annotated))))

(ert-deftest monad-cycle02-annotation-keeps-buffer-clean ()
  "Semantic property changes never mark a clean source buffer as modified."
  (with-temp-buffer
    (insert "abcdef")
    (set-buffer-modified-p nil)
    (setq monad-annotation-bindings
          '((function . font-lock-function-name-face)))
    (monad-annotation-annotate 1 4 '(function) t)
    (monad-annotation-remove-annotations)
    (should-not (buffer-modified-p))))

(ert-deftest monad-cycle02-annotation-clears-hyperlink-keymap ()
  "Clearing owned annotations also clears mouse navigation properties."
  (with-temp-buffer
    (insert "xyz")
    (monad-annotation-annotate 1 3 '(unknown) nil nil
                               '("/tmp/example.mon" . 2))
    (should (get-text-property 1 'keymap))
    (monad-annotation-remove-annotations)
    (should-not (get-text-property 1 'keymap))
    (should-not (get-text-property 1 'follow-link))))

;;; Navigation Safety

(ert-deftest monad-cycle02-annotation-invalid-target ()
  "Jumping to a missing file signals an explicit error."
  (should-error (monad-annotation-goto
                 '("/nonexistent/monad/no-such-file.mon" . 1))))

(ert-deftest monad-cycle02-annotation-navigation-empty-stack ()
  "An empty jump stack does not alter the active position."
  (let ((monad-annotation-goto-stack nil))
    (with-temp-buffer
      (insert "abc")
      (goto-char 2)
      (monad-annotation-go-back)
      (should (= (point) 2)))))

(ert-deftest monad-cycle02-annotation-indirect-jump-dispatches ()
  "A text-property link routes through the shared navigation entry point."
  (with-temp-buffer
    (insert "symbol")
    (monad-annotation-annotate 1 4 '(unknown) nil nil
                               '("/tmp/example.mon" . 17))
    (let (observed)
      (cl-letf (((symbol-function 'monad-annotation-goto-and-push)
                 (lambda (_buffer _point target &optional _other)
                   (setq observed target)
                   t)))
        (should (monad-annotation-goto-indirect 2))
        (should (equal observed '("/tmp/example.mon" . 17)))))))

;;; Package Registration

(provide 'monad-cycle02-annotation-test)
;;; monad-cycle02-annotation-test.el ends here
