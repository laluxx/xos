;;; monad-cycle04-declarations-test.el --- Indexed symbol ERT -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Characterize the new on-demand index against syntax samples already used
;; by Monad's Agda-style front end, plus the historical Lisp-style syntax.
;; These tests deliberately do not depend on a compiler subprocess.

;;; Code:

(require 'ert)
(require 'cl-lib)
(require 'imenu)
(require 'xref)
(require 'monad-mode)
(require 'monad-declarations)

(defconst monad-cycle04-sample
  "module Example where
  data 𝔹 : Set where
    true  : 𝔹
    false : 𝔹
  record Box (A : Set) : Set where
    constructor box
    field
      value : A
  step : Nat → Nat
  step zero = zero
  step (suc n) = n
  flip : 𝔹 → 𝔹
  flip true = false
  flip false = true
"
  "A small compilation-independent Agda-style Monad syntax fixture.")

(defmacro monad-cycle04-with-source (text &rest body)
  "Evaluate BODY in a temporary Monad buffer initialized with TEXT."
  (declare (indent 1) (debug t))
  `(with-temp-buffer
     (insert ,text)
     (goto-char (point-min))
     (monad-mode)
     ,@body))

;;; Original Syntax and Signatures

(ert-deftest monad-cycle04-index-agda-style-constructors-and-fields ()
  "Indexed ADT constructors and record fields have distinct kinds."
  (monad-cycle04-with-source monad-cycle04-sample
    (let ((entries (monad-declarations-index)))
      (should (cl-find-if (lambda (e)
                            (and (equal (monad-declarations-entry-name e) "𝔹")
                                 (eq (monad-declarations-entry-kind e) 'data)))
                          entries))
      (should (eq 'constructor
                  (monad-declarations-entry-kind
                   (car (monad-declarations-entries "true")))))
      (should (eq 'field
                  (monad-declarations-entry-kind
                   (car (monad-declarations-entries "value")))))
      (should (= 2 (cl-count 'clause (monad-declarations-entries "step")
                             :key #'monad-declarations-entry-kind))))))

(ert-deftest monad-cycle04-index-typed-multiclause-signature ()
  "Equations inherit their adjacent type signature for editor services."
  (monad-cycle04-with-source monad-cycle04-sample
    (dolist (entry (monad-declarations-entries "flip"))
      (should (equal "𝔹 → 𝔹"
                     (monad-declarations-entry-signature entry))))))

(ert-deftest monad-cycle04-index-preserves-legacy-defines ()
  "Legacy Scheme, bare typed define, and method syntax remain discoverable."
  (monad-cycle04-with-source
      "(define (identity x) x)\ndefine color :: Color\nmethod run :: Nat\n"
    (dolist (name '("identity" "color" "run"))
      (should (monad-declarations-entries name)))
    (should (equal "Color"
                   (monad-declarations-entry-signature
                    (car (monad-declarations-entries "color")))))))

(ert-deftest monad-cycle04-index-ignores-line-and-paragraph-comments ()
  "Commented-out declarations never become indexed symbols."
  (monad-cycle04-with-source
      "; fake : Nat\n| hidden = zero\n-|\ndata Ghost : Set where\n  specter : Ghost\n|-\nreal : Nat\nreal = zero\n"
    (dolist (name '("fake" "hidden" "Ghost" "specter"))
      (should-not (monad-declarations-entries name)))
    (should (monad-declarations-entries "real"))))

;;; Caching and Buffer Isolation

(ert-deftest monad-cycle04-index-reuses-cache-until-edit ()
  "Repeated queries do not rescan unchanged source text."
  (monad-cycle04-with-source monad-cycle04-sample
    (let ((first (monad-declarations-index)))
      (should (eq first (monad-declarations-index)))
      (should (= 1 monad-declarations--build-count))
      (goto-char (point-max))
      (insert "extra : Nat\nextra = zero\n")
      (should (monad-declarations-entries "extra"))
      (should (= 2 monad-declarations--build-count)))))

(ert-deftest monad-cycle04-index-honors-narrowing-with-global-coordinates ()
  "Narrowing does not discard declarations outside the current restriction."
  (monad-cycle04-with-source monad-cycle04-sample
    (let ((entries (monad-declarations-index)))
      (goto-char (point-min))
      (narrow-to-region (point) (line-end-position))
      (should (eq entries (monad-declarations-index)))
      (should (monad-declarations-entries "flip"))
      (should (= 1 monad-declarations--build-count)))))

(ert-deftest monad-cycle04-index-is-buffer-local ()
  "A second source buffer cannot borrow stale results from the first."
  (monad-cycle04-with-source "first : Nat\n"
    (monad-declarations-index)
    (monad-cycle04-with-source "second : Nat\n"
      (should-not (monad-declarations-entries "first"))
      (should (monad-declarations-entries "second")))))

(ert-deftest monad-cycle04-index-leaves-point-and-text-untouched ()
  "Source indexing cannot modify the user's text or point."
  (monad-cycle04-with-source monad-cycle04-sample
    (goto-char 12)
    (let ((position (point)) (text (buffer-string))
          (tick (buffer-chars-modified-tick)))
      (monad-declarations-index)
      (should (= position (point)))
      (should (equal text (buffer-string)))
      (should (= tick (buffer-chars-modified-tick))))))

;;; Navigation and Editor Adapters

(ert-deftest monad-cycle04-index-jump-prefers-equation ()
  "A jump visits an equation rather than its standalone signature."
  (monad-cycle04-with-source monad-cycle04-sample
    (monad-declarations-jump "step")
    (should (looking-at-p "step zero"))))

(ert-deftest monad-cycle04-index-imenu-covers-new-declarations ()
  "Indexed Imenu groups constructors, fields and functions."
  (monad-cycle04-with-source monad-cycle04-sample
    (let ((index (monad-declarations-imenu-index)))
      (should (assoc "step" (cdr (assoc "Functions" index))))
      (should (assoc "true" (cdr (assoc "Constructors" index))))
      (should (assoc "value" (cdr (assoc "Fields" index)))))))

(ert-deftest monad-cycle04-index-completion-offers-agda-declarations ()
  "An indexed completion table includes Wisp-style functions."
  (monad-cycle04-with-source (concat monad-cycle04-sample "ste")
    (goto-char (point-max))
    (let ((capf (monad-declarations-completion-at-point)))
      (should capf)
      (should (member "step" (nth 2 capf)))
      (should (equal 'no (plist-get (nthcdr 3 capf) :exclusive))))))

(ert-deftest monad-cycle04-index-eldoc-returns-type ()
  "A signature can be displayed without a compiler interaction."
  (monad-cycle04-with-source monad-cycle04-sample
    (monad-declarations-jump "step")
    (let ((seen nil))
      (should (monad-declarations-eldoc
               (lambda (text &rest _) (setq seen text))))
      (should (equal "step : Nat → Nat" seen)))))

(ert-deftest monad-cycle04-index-xref-finds-two-clauses ()
  "The optional Xref backend includes each actual equation location."
  (monad-cycle04-with-source monad-cycle04-sample
    (let ((locations (xref-backend-definitions 'monad-declarations "step")))
      (should (= 2 (length locations)))
      (should (cl-every #'xref-item-location locations)))))

(ert-deftest monad-cycle04-index-mode-restores-original-imenu ()
  "Enabling and disabling the index restores the previous Imenu function."
  (monad-cycle04-with-source "define one :: Nat\n"
    (let ((old imenu-create-index-function))
      (unwind-protect
          (progn
            (monad-declarations-mode 1)
            (should (eq imenu-create-index-function
                        #'monad-declarations-imenu-index))
            (should (memq #'monad-declarations-completion-at-point
                          completion-at-point-functions)))
        (monad-declarations-mode -1))
      (should (eq old imenu-create-index-function))
      (should-not (memq #'monad-declarations-completion-at-point
                        completion-at-point-functions)))))

(ert-deftest monad-cycle04-index-mode-preserves-default-legacy-xref ()
  "The legacy Xref backend is used unless the optional mode is on."
  (monad-cycle04-with-source "define one :: Nat\n"
    (should-not (monad-declarations-xref-backend))
    (should (eq (monad-xref-backend) 'monad))
    (unwind-protect
        (progn
          (monad-declarations-mode 1)
          (should (eq 'monad-declarations
                      (monad-declarations-xref-backend))))
      (monad-declarations-mode -1))))

(provide 'monad-cycle04-declarations-test)
;;; monad-cycle04-declarations-test.el ends here
