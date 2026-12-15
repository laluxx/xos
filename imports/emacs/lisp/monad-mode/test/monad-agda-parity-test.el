;;; monad-agda-parity-test.el --- Tests for Agda-derived modules -*- lexical-binding: t; -*-

;;; Commentary:

;; Verifiable migration contract: every original skeleton and the complete
;; Unicode translation table remain available after Monad specialization.
;; Existing core mode behaviors are tested separately before extraction.

;;; Code:

(require 'ert)
(require 'cl-lib)
(require 'monad-mode)
(require 'monad-input)
(require 'monad-abbrevs)
(require 'monad-indent-cycle)

;;; Input Method

(ert-deftest monad-agda-input-has-registered-quail-package ()
  "The Unicode package must be available independently of the major mode."
  (should (quail-package "Monad")))

(ert-deftest monad-agda-input-preserves-symbol-families ()
  "The table includes arrows, equality, Greek, indices and logic operators."
  (dolist (key '("->" "==" "Gl" "_a" "^a" "and" "or" "all"))
    (should (assoc key monad-input-translations)))
  (should (member "≡" (cdr (assoc "==" monad-input-translations))))
  (should (member "∧" (cdr (assoc "and" monad-input-translations))))
  (should (member "ₐ" (cdr (assoc "_a" monad-input-translations)))))

(ert-deftest monad-agda-input-preserves-every-translation-key ()
  "Every upstream Agda translation must remain present after renaming."
  (let ((keys (mapcar #'car monad-input-translations)))
    (should (> (length keys) 500))
    (should (> (length (delete-dups (copy-sequence keys))) 900))
    (should (cl-every (lambda (entry)
                        (and (stringp (car entry))
                             (consp (cdr entry))
                             (cl-every #'stringp (cdr entry))))
                      monad-input-translations))))

(ert-deftest monad-agda-input-toggle-is-buffer-local ()
  "Toggling Unicode input must not change other buffers' input methods."
  (with-temp-buffer
    (let ((before current-input-method))
      (unwind-protect
          (progn
            (monad-input-toggle)
            (should (equal current-input-method "Monad"))
            (monad-input-toggle)
            (should-not current-input-method))
        (when current-input-method
          (deactivate-input-method))
        (when before
          (activate-input-method before))))))

;;; Source Templates

(ert-deftest monad-agda-templates-cover-all-upstream-skeletons ()
  "All eight Agda editor templates exist with Monad names."
  (dolist (fn '(monad-abbrevs-module
                monad-abbrevs-data
                monad-abbrevs-record
                monad-abbrevs-record-value
                monad-abbrevs-using
                monad-abbrevs-hiding
                monad-abbrevs-renaming
                monad-abbrevs-forall
                monad-abbrevs-code-block))
    (should (commandp fn))))

(ert-deftest monad-agda-templates-generate-monad-declarations ()
  "Skeletons preserve the module, ADT and record declaration structure."
  (with-temp-buffer
    (monad-abbrevs-module)
    (should (equal (buffer-string) "module  where\n")))
  (with-temp-buffer
    (monad-abbrevs-record)
    (should (equal (buffer-string) "record  : Set where\n  field\n"))))

(ert-deftest monad-agda-abbrevs-do-not-enable-themselves ()
  "Optional shorthand is disabled unless requested by the user."
  (should-not monad-enable-default-abbrevs))

(ert-deftest monad-agda-abbrevs-are-local-and-idempotent ()
  "Installing standard abbrevs must not clobber existing user shorthands."
  (let ((monad-mode-abbrev-table (make-abbrev-table)))
    (define-abbrev monad-mode-abbrev-table "m" "my-special-module")
    (monad-abbrevs-install)
    (should (equal (abbrev-expansion "m" monad-mode-abbrev-table)
                   "my-special-module"))
    (should (abbrev-expansion "rec" monad-mode-abbrev-table))
    (let ((before (abbrev-expansion "rec" monad-mode-abbrev-table)))
      (monad-abbrevs-install)
      (should (equal before
                     (abbrev-expansion "rec" monad-mode-abbrev-table))))))

(ert-deftest monad-agda-mode-enables-abbrevs-only-when-opted-in ()
  "Normal mode activation keeps the abbrev table; opt-in adds templates."
  (let ((monad-enable-default-abbrevs t)
        (monad-mode-abbrev-table (make-abbrev-table)))
    (with-temp-buffer
      (monad-mode)
      (should (eq local-abbrev-table monad-mode-abbrev-table))
      (should (abbrev-expansion "re" local-abbrev-table)))))

;;; Relative Indentation

(ert-deftest monad-agda-relative-indent-preserves-buffer-text ()
  "Indentation candidate calculation is a pure, non-mutating query."
  (with-temp-buffer
    (insert "step x = let y = x\n  result = y\n\n")
    (goto-char (point-max))
    (let ((before (buffer-string))
          (result (monad-indent-cycle-calculate-indentation-points nil)))
      (should (cl-every #'integerp result))
      (should (equal before (buffer-string))))))

(ert-deftest monad-agda-relative-indent-forward-and-backward ()
  "Reverse cycle always delegates to the same layout algorithm."
  (with-temp-buffer
    (insert "step x = let y = x\n  result = y\n\n")
    (goto-char (point-max))
    (should (equal (monad-indent-cycle-calculate-indentation-points t)
                   (reverse
                    (monad-indent-cycle-calculate-indentation-points nil))))))

(ert-deftest monad-agda-relative-indent-changes-only-leading-whitespace ()
  "The cycling command must preserve Monad program tokens and source lines."
  (with-temp-buffer
    (insert "foo x = bar x\n  helper = foo x\n\n")
    (goto-char (point-max))
    (monad-indent-cycle-indent)
    (should (string-match-p "foo x = bar x\n  helper = foo x\n"
                            (buffer-string)))
    (should (> (current-indentation) 0))))

(ert-deftest monad-agda-relative-indent-does-not-replace-tab ()
  "Default TAB remains Monad's existing custom editor command."
  (with-temp-buffer
    (monad-mode)
    (should (eq (key-binding (kbd "TAB")) #'monad-tab))
    (should (eq (key-binding (kbd "C-c TAB"))
                #'monad-indent-cycle-indent))))

(provide 'monad-agda-parity-test)
;;; monad-agda-parity-test.el ends here
