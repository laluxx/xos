;;; monad-cycle05-navigation-test.el --- Agda-style navigation ERT -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Test the contract of compiler hyperlinks, locally indexed declarations,
;; marker-based return navigation and declaration beginnings.  No live
;; compiler is required, and source navigation must never change the text.

;;; Code:

(require 'ert)
(require 'cl-lib)
(require 'monad-mode)
(require 'monad-declarations)
(require 'monad-navigation)

(defmacro monad-cycle05-with-source (source &rest body)
  "Evaluate BODY in a disposable Monad buffer holding SOURCE."
  (declare (indent 1) (debug t))
  `(with-temp-buffer
     (insert ,source)
     (goto-char (point-min))
     (monad-mode)
     (let ((monad-navigation--history nil))
       (unwind-protect (progn ,@body)
         (monad-navigation-clear-history)))))

;;; Local Definitions and History

(ert-deftest monad-cycle05-navigation-local-definition-and-back ()
  "Following a local function records an exact return marker."
  (monad-cycle05-with-source "twice : Nat → Nat\ntwice n = n + n\ncaller = twice zero\n"
    (search-forward "twice zero")
    (search-backward "twice")
    (let ((initial (point))
          (source (buffer-string)))
      (should (eq 'local (monad-navigation-goto-definition)))
      (should (looking-at-p "twice n"))
      (should (= 1 (length monad-navigation--history)))
      (should (monad-navigation-go-back))
      (should (= initial (point)))
      (should (equal source (buffer-string)))
      (should-not monad-navigation--history))))

(ert-deftest monad-cycle05-navigation-annotations-take-precedence ()
  "Compiler semantic links win over lexical names when both exist."
  (monad-cycle05-with-source "target : Nat\ntarget = zero\ncaller = target\n"
    (search-forward "target" nil t 3)
    (backward-word)
    (let* ((source (point))
           (target (save-excursion
                     (goto-char (point-min))
                     (search-forward "target =")
                     (- (point) (length "target ="))))
           (called nil))
      ;; Use a stub: annotation-goto must not be confused with lexical index.
      (put-text-property source (+ source 6) 'monad-annotation-goto
                         (cons "in-memory.mon" target))
      (cl-letf (((symbol-function 'monad-annotation-goto)
                 (lambda (filepos &optional _window)
                   (setq called filepos)
                   t)))
        (should (eq 'semantic (monad-navigation-goto-definition))))
      (should (equal (cons "in-memory.mon" target) called))
      (should (= 1 (length monad-navigation--history))))))

(ert-deftest monad-cycle05-navigation-missing-link-preserves-history ()
  "An unknown name does not create a fake return location."
  (monad-cycle05-with-source "unbound = 0\n"
    (goto-char (point-max))
    (insert "does-not-resolve\n")
    (search-backward "does-not-resolve")
    (cl-letf (((symbol-function 'xref-find-definitions)
               (lambda (&rest _) (user-error "No definitions found"))))
      (should-error (monad-navigation-goto-definition) :type 'user-error))
    (should-not monad-navigation--history)))

(ert-deftest monad-cycle05-navigation-history-tracks-insertions ()
  "Return locations are live markers, not stale numeric offsets."
  (monad-cycle05-with-source "f = 0\ng = f\n"
    (search-forward "f" nil t 2)
    (backward-char)
    (monad-navigation-goto-definition)
    (goto-char (point-min))
    (insert "; fresh comment\n")
    (should (monad-navigation-go-back))
    (should (eq ?f (char-after)))))

(ert-deftest monad-cycle05-navigation-history-limit-releases-markers ()
  "Old navigation entries are released at the configured limit."
  (monad-cycle05-with-source "f = 0\ng = f\n"
    (let ((monad-navigation-history-length 2))
      (dotimes (_ 4)
        (goto-char (point-max))
        (search-backward "f")
        (monad-navigation-goto-definition))
      (should (= 2 (length monad-navigation--history)))
      (let ((items monad-navigation--history))
        (monad-navigation-clear-history)
        (should-not (cl-some #'marker-buffer items))))))

(ert-deftest monad-cycle05-navigation-disabled-original-keys-stay ()
  "The new keymap is opt-in and restores existing Monad bindings."
  (monad-cycle05-with-source "f = 0\n"
    (let ((original-back (key-binding (kbd "M-,"))))
      (should-not monad-navigation-mode)
      (unwind-protect
          (progn
            (monad-navigation-mode 1)
            (should (eq #'monad-navigation-go-back
                        (key-binding (kbd "M-,")))))
        (monad-navigation-mode -1))
      (should (eq original-back (key-binding (kbd "M-,")))))))

(ert-deftest monad-cycle05-navigation-rejects-other-major-modes ()
  "Navigation may not leak bindings into arbitrary major modes."
  (with-temp-buffer
    (fundamental-mode)
    (should-error (monad-navigation-mode 1) :type 'user-error)
    (should-not monad-navigation-mode)))

;;; Declaration Boundaries

(ert-deftest monad-cycle05-navigation-beginning-of-clause ()
  "Declaration beginnings locate equations beneath multiline bodies."
  (monad-cycle05-with-source
      "module T where\n  step : Nat → Nat\n  step n =\n    let x = n\n    in x\n  other = n\n"
    (search-forward "in x")
    (should (monad-navigation-beginning-of-declaration))
    (should (looking-at-p "step n"))))

(ert-deftest monad-cycle05-navigation-beginning-narrowing ()
  "Navigation handles a narrowed buffer by explicitly widening to a target."
  (monad-cycle05-with-source "first = 0\nsecond = 1\n"
    (search-forward "second")
    (narrow-to-region (line-beginning-position) (line-end-position))
    (should (monad-navigation-beginning-of-declaration))
    (should (looking-at-p "second"))))

(provide 'monad-cycle05-navigation-test)
;;; monad-cycle05-navigation-test.el ends here
