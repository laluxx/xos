;;; monad-navigation.el --- Agda-style source navigation for Monad -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Agda2 offers goto-definition, goto-declaration and go-back commands.
;; This module adapts them for Monad's two sources of editor information:
;; explicit compiler-provided annotation links and its cached lexical index.
;; It tries semantic links first, indexed definitions second, and the existing
;; Xref backend for names not indexed locally.  All navigation is opt-in.
;;
;; The history uses Emacs markers to follow edits and supports temporary
;; source buffers, unlike file-name/number stacks.  There are no buffer-local
;; listeners or font-lock hooks and no source text is changed.

;;; Code:

(require 'cl-lib)
(require 'subr-x)
(require 'thingatpt)
(require 'xref)
(require 'monad-annotation)
(require 'monad-declarations)

;;; Configuration

(defgroup monad-navigation nil
  "Agda-inspired navigation in Monad source buffers."
  :group 'monad)

(defcustom monad-navigation-history-length 64
  "Maximum number of source positions retained for return navigation."
  :type '(integer :tag "Entries" 1 1024)
  :group 'monad-navigation)

;;; Marker History

(defvar monad-navigation--history nil
  "Newest-first marker stack of successful Monad source jumps.")

(defun monad-navigation--push (marker)
  "Add a successful return MARKER, releasing entries beyond the limit."
  (push marker monad-navigation--history)
  (when (> (length monad-navigation--history)
           monad-navigation-history-length)
    (let ((excess (nthcdr monad-navigation-history-length
                          monad-navigation--history)))
      (dolist (old excess)
        (set-marker old nil))
      (setcdr (nthcdr (1- monad-navigation-history-length)
                     monad-navigation--history)
              nil))))

(defun monad-navigation-clear-history ()
  "Discard all recorded Monad return locations and release their markers."
  (interactive)
  (mapc (lambda (marker) (set-marker marker nil)) monad-navigation--history)
  (setq monad-navigation--history nil))

(defun monad-navigation-go-back ()
  "Return to the most recent live source location, or signal an error."
  (interactive)
  (let (target)
    (while (and monad-navigation--history (not target))
      (let ((marker (pop monad-navigation--history)))
        (when (buffer-live-p (marker-buffer marker))
          (setq target (cons (marker-buffer marker)
                             (marker-position marker))))
        (set-marker marker nil)))
    (unless target
      (user-error "No previous Monad source location"))
    (unless (eq (car target) (current-buffer))
      (switch-to-buffer (car target)))
    (widen)
    (goto-char (cdr target))
    t))

;;; Definition Discovery

(defun monad-navigation--identifier-at-point ()
  "Get the Monad identifier at point, including punctuation operators."
  (or (thing-at-point 'symbol t)
      (thing-at-point 'sexp t)))

(defun monad-navigation--go-to-local (entry other-window)
  "Visit local indexed ENTRY, optionally in OTHER-WINDOW."
  (when other-window
    (switch-to-buffer-other-window (current-buffer)))
  (widen)
  (goto-char (monad-declarations-entry-position entry))
  t)

(defun monad-navigation-goto-definition (&optional other-window)
  "Follow the definition at point, optionally in OTHER-WINDOW.

Prefer compiler annotations, then the indexed local declaration, and
finally the existing Xref backend for imported symbols.  A successful
jump is stored as a return marker.  Failed jumps never affect history.
The return value is `semantic', `local', or `xref' for diagnostics."
  (interactive "P")
  (unless (derived-mode-p 'monad-mode)
    (user-error "Monad definition navigation requires monad-mode"))
  (let* ((link (get-text-property (point) 'monad-annotation-goto))
         (name (monad-navigation--identifier-at-point))
         (entry (and name
                     (monad-declarations--preferred
                      (monad-declarations-entries name))))
         (marker (copy-marker (point) t))
         result)
    (condition-case err
        (progn
          (setq result
                (cond
                 ((and link (monad-annotation-goto link other-window))
                  'semantic)
                 (entry
                  (monad-navigation--go-to-local entry other-window)
                  'local)
                 (name
                  ;; Do not replace existing cross-module resolution; Xref
                  ;; remains the authoritative fallback for imported names.
                  (xref-find-definitions name)
                  'xref)
                 (t (user-error "No Monad identifier at point"))))
          (unless result
            (user-error "Definition location is not available"))
          (monad-navigation--push marker)
          result)
      (error
       (set-marker marker nil)
       (signal (car err) (cdr err))))))

;;; Declaration Boundaries

(defun monad-navigation-beginning-of-declaration ()
  "Go to the beginning of the indexed declaration containing point.

The source index is computed over the full buffer, including source
outside narrowing.  If necessary this command explicitly widens to
make the chosen declaration visible, as other jump commands do.
Return the selected declaration entry, or signal a user error."
  (interactive)
  (let ((position (point))
        best)
    (dolist (entry (monad-declarations-index))
      (when (<= (monad-declarations-entry-position entry) position)
        (setq best entry)))
    (unless best
      (user-error "No preceding Monad declaration"))
    (widen)
    (goto-char (monad-declarations-entry-position best))
    best))

;;; Optional Navigation Keys

(defvar-keymap monad-navigation-mode-map
  :doc "Opt-in Agda2 source navigation bindings."
  "M-." #'monad-navigation-goto-definition
  "M-," #'monad-navigation-go-back
  "C-c C-n b" #'monad-navigation-beginning-of-declaration
  "C-c C-n a" #'monad-navigation-clear-history)

;;;###autoload
(define-minor-mode monad-navigation-mode
  "Enable semantic-first Monad definition navigation with marker history.

Without this mode, Monad's original keybindings are unchanged."
  :lighter " Nav"
  :keymap monad-navigation-mode-map
  (when (and monad-navigation-mode
             (not (derived-mode-p 'monad-mode)))
    (setq monad-navigation-mode nil)
    (user-error "Navigation requires monad-mode")))

(provide 'monad-navigation)
;;; monad-navigation.el ends here
