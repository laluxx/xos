;;; monad-clauses.el --- Clause navigation and folding for Monad -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Agda-style movement among equations of the same function, with explicit
;; clause boundaries, safe visual folding, and optional j/J/TAB integration.
;; The existing major-mode commands remain untouched until this minor mode is
;; deliberately enabled.  Folds use disposable overlays, not source edits.
;; Any buffer change removes folded regions so editing never operates on stale
;; hidden text.  The source index is shared with optional Imenu/Xref/Eldoc.

;;; Code:

(require 'cl-lib)
(require 'monad-declarations)

(declare-function monad-guard-j "monad-mode" ())
(declare-function monad-guard-shift-j "monad-mode" ())
(declare-function monad-tab "monad-mode" ())

;;; Configuration and State

(defgroup monad-clauses nil
  "Equation navigation and visual folding for Monad source."
  :group 'monad)

(defface monad-clauses-fold-face
  '((t :inherit shadow :slant italic))
  "Face of the ellipsis replacing a folded Monad equation body."
  :group 'monad-clauses)

(defvar-local monad-clauses--folds nil
  "Fold overlays owned by the current Monad source buffer.")

;;; Clause Discovery

(defun monad-clauses--equations ()
  "Return all indexed Monad equation entries in source order."
  (cl-remove-if-not (lambda (entry)
                      (eq (monad-declarations-entry-kind entry) 'clause))
                    (monad-declarations-index)))

(defun monad-clauses--current ()
  "Return the equation at point or the closest surrounding equation.

When point is on a signature, select the first equation of that name.
When point is inside an equation body, select its preceding clause."
  (let* ((position (point))
         (line (line-number-at-pos))
         (entries (monad-declarations-index))
         (on-line (cl-find-if
                   (lambda (entry)
                     (= (monad-declarations-entry-line entry) line))
                   entries))
         (equations (monad-clauses--equations)))
    (cond
     ((and on-line
           (eq (monad-declarations-entry-kind on-line) 'clause))
      on-line)
     ((and on-line
           (eq (monad-declarations-entry-kind on-line) 'signature))
      (cl-find (monad-declarations-entry-name on-line) equations
               :key #'monad-declarations-entry-name :test #'equal))
     (t
      (let ((closest nil))
        (dolist (entry entries)
          (when (<= (monad-declarations-entry-position entry) position)
            (if (eq (monad-declarations-entry-kind entry) 'clause)
                (setq closest entry)
              ;; A different declaration closes the previous body.
              (unless (or (memq (monad-declarations-entry-kind entry)
                                 '(constructor field))
                          (and closest
                               (> (monad-declarations-entry-indent entry)
                                  (monad-declarations-entry-indent closest))))
                (setq closest nil)))))
        closest)))))

(defun monad-clauses--find (direction same-name)
  "Find the next equation in DIRECTION, optionally restricted to SAME-NAME."
  (let* ((current (monad-clauses--current))
         (position (point))
         (ordered (if (> direction 0)
                      (monad-clauses--equations)
                    (reverse (monad-clauses--equations)))))
    (cl-find-if
     (lambda (entry)
       (and (if (> direction 0)
                (> (monad-declarations-entry-position entry) position)
              (< (monad-declarations-entry-position entry) position))
            (or (not same-name)
                (and current
                     (equal (monad-declarations-entry-name current)
                            (monad-declarations-entry-name entry))))))
     ordered)))

;;; Navigating Equations

(defun monad-clauses-next ()
  "Move to the next Monad equation, including another function."
  (interactive)
  (if-let* ((entry (monad-clauses--find 1 nil)))
      (goto-char (monad-declarations-entry-position entry))
    (user-error "No following Monad equation")))

(defun monad-clauses-previous ()
  "Move to the preceding Monad equation."
  (interactive)
  (if-let* ((entry (monad-clauses--find -1 nil)))
      (goto-char (monad-declarations-entry-position entry))
    (user-error "No preceding Monad equation")))

(defun monad-clauses-next-in-function ()
  "Move to the next equation belonging to the current Monad function."
  (interactive)
  (unless (monad-clauses--current)
    (user-error "Point is not within a Monad equation"))
  (if-let* ((entry (monad-clauses--find 1 t)))
      (goto-char (monad-declarations-entry-position entry))
    (user-error "No following clause of this function")))

(defun monad-clauses-previous-in-function ()
  "Move to the preceding equation of the current Monad function."
  (interactive)
  (unless (monad-clauses--current)
    (user-error "Point is not within a Monad equation"))
  (if-let* ((entry (monad-clauses--find -1 t)))
      (goto-char (monad-declarations-entry-position entry))
    (user-error "No preceding clause of this function")))

;;; Visual Clause Folding

(defun monad-clauses--body-end (entry)
  "Return the end of the source body belonging to clause ENTRY."
  (let ((start (monad-declarations-entry-position entry))
        (indent (monad-declarations-entry-indent entry)))
    (save-excursion
      (save-restriction
        (widen)
        (or (cl-loop for next in (monad-declarations-index)
                     when (and (> (monad-declarations-entry-position next) start)
                               (<= (monad-declarations-entry-indent next) indent)
                               (memq (monad-declarations-entry-kind next)
                                     '(clause signature function macro data record
                                       module type layout instance class)))
                     return (progn
                              (goto-char (monad-declarations-entry-position next))
                              (line-beginning-position)))
            (point-max))))))

(defun monad-clauses--body-start (entry)
  "Return the position after the equals sign of clause ENTRY, or nil."
  (save-excursion
    (save-restriction
      (widen)
      (goto-char (monad-declarations-entry-position entry))
      (let ((end (line-end-position)))
        (when (re-search-forward "[ \t]=\\(?:[ \t]\\|$\\)" end t)
          (save-excursion
            (goto-char (match-beginning 0))
            (search-forward "=" end t)
            (point)))))))

(defun monad-clauses--fold-for (entry)
  "Return the live visual fold for ENTRY, or nil."
  (cl-find-if
   (lambda (overlay)
     (and (overlay-buffer overlay)
          (= (overlay-get overlay 'monad-clauses-start)
             (monad-declarations-entry-position entry))))
   monad-clauses--folds))

(defun monad-clauses--make-fold (entry)
  "Create and return a visual fold for ENTRY."
  (let ((start (monad-clauses--body-start entry))
        (end (monad-clauses--body-end entry)))
    (when (and start (< start end))
      (let ((overlay (make-overlay start end nil nil t)))
        (overlay-put overlay 'monad-clauses-start
                     (monad-declarations-entry-position entry))
        (overlay-put overlay 'display
                     (propertize " ...\n" 'face 'monad-clauses-fold-face))
        (overlay-put overlay 'evaporate t)
        (overlay-put overlay 'priority 90)
        (push overlay monad-clauses--folds)
        overlay))))

(defun monad-clauses--multiline-body-p (entry)
  "Return non-nil when ENTRY has body content on a later line."
  (let ((start (monad-clauses--body-start entry))
        (end (monad-clauses--body-end entry)))
    (when (and start (< start end))
      (save-excursion
        (goto-char start)
        (forward-line 1)
        (skip-chars-forward " \t\n" end)
        (< (point) end)))))

(defun monad-clauses--function-entries (entry)
  "Return the contiguous equations for ENTRY's function."
  (let ((remaining (monad-declarations-index))
        (position (monad-declarations-entry-position entry))
        (name (monad-declarations-entry-name entry))
        before after seen done)
    (while (and remaining (not done))
      (let ((candidate (pop remaining)))
        (cond
         ((= (monad-declarations-entry-position candidate) position)
          (setq seen t))
         ((not seen)
          (if (and (eq (monad-declarations-entry-kind candidate) 'clause)
                   (equal name (monad-declarations-entry-name candidate)))
              (push candidate before)
            (setq before nil)))
         ((and (eq (monad-declarations-entry-kind candidate) 'clause)
               (equal name (monad-declarations-entry-name candidate)))
          (push candidate after))
         (t
          (setq done t)))))
    (when seen
      (append (nreverse before) (list entry) (nreverse after)))))

(defun monad-clauses-clear-folds ()
  "Remove all visual clause folds owned by this source buffer."
  (interactive)
  (mapc #'delete-overlay monad-clauses--folds)
  (setq monad-clauses--folds nil))

(defun monad-clauses--invalidate (_start _end _old-length)
  "Remove folds following any source change, avoiding stale displays."
  (when monad-clauses--folds
    (monad-clauses-clear-folds)))

(defun monad-clauses-toggle-fold ()
  "Show or hide the current equation's body, without changing text.

A folded clause displays three dots after its equals sign.  Editing
any part of the source invalidates folds before another edit can reuse
outdated ranges.  The fallback `monad-tab' remains available when this
optional mode is disabled."
  (interactive)
  (let ((entry (monad-clauses--current)))
    (unless entry
      (user-error "No Monad clause at point"))
    (if-let* ((existing (monad-clauses--fold-for entry)))
        (progn
          (setq monad-clauses--folds (delq existing monad-clauses--folds))
          (delete-overlay existing)
          nil)
      (or (monad-clauses--make-fold entry)
          (user-error "Clause has no foldable body")))))

(defun monad-clauses--toggle-function-fold (entry)
  "Fold or unfold multiline equations of ENTRY's function.

Return non-nil when the function has at least one multiline equation."
  (let* ((entries (monad-clauses--function-entries entry))
         (foldable (cl-remove-if-not
                    #'monad-clauses--multiline-body-p entries))
         (folds (mapcar #'monad-clauses--fold-for foldable)))
    (when foldable
      (if (cl-every #'identity folds)
          (dolist (equation entries)
            (when-let* ((overlay (monad-clauses--fold-for equation)))
              (setq monad-clauses--folds
                    (delq overlay monad-clauses--folds))
              (delete-overlay overlay)))
        (dolist (equation foldable)
          (unless (monad-clauses--fold-for equation)
            (monad-clauses--make-fold equation))))
      t)))

;;; Contextual Modal Keys

(defun monad-clauses-j ()
  "Navigate to the next equation, falling back to Monad's original j."
  (interactive)
  (if (monad-clauses--current)
      (monad-clauses-next)
    (monad-guard-j)))

(defun monad-clauses-j-scoped ()
  "Navigate within the current function, or use Monad's original J."
  (interactive)
  (if (monad-clauses--current)
      (monad-clauses-next-in-function)
    (monad-guard-shift-j)))

(defun monad-clauses-tab ()
  "Toggle folds for multiline clauses of the current function.

Single-line clauses remain visible.  Outside a function with multiline
clauses, perform the original Monad TAB behavior."
  (interactive)
  (let ((entry (monad-clauses--current)))
    (unless (and entry (monad-clauses--toggle-function-fold entry))
      (monad-tab))))

(defvar-keymap monad-clauses-mode-map
  :doc "Optional clause navigation and fold bindings."
  "j" #'monad-clauses-j
  "J" #'monad-clauses-j-scoped
  "TAB" #'monad-clauses-tab
  "<tab>" #'monad-clauses-tab
  "C-c C-n d" #'monad-declarations-jump
  "C-c C-n j" #'monad-clauses-next
  "C-c C-n k" #'monad-clauses-previous
  "C-c C-n J" #'monad-clauses-next-in-function
  "C-c C-n K" #'monad-clauses-previous-in-function
  "C-c C-n f" #'monad-clauses-toggle-fold
  "C-c C-n u" #'monad-clauses-clear-folds)

;;;###autoload
(define-minor-mode monad-clauses-mode
  "Toggle equation navigation and TAB folding in Monad source buffers.

With the mode off, original major-mode j/J/TAB bindings are untouched.
With the mode on, these keys operate on a recognized equation, falling
back to legacy navigation when no equation is selected."
  :lighter " Clauses"
  :keymap monad-clauses-mode-map
  (if monad-clauses-mode
      (progn
        (unless (derived-mode-p 'monad-mode)
          (setq monad-clauses-mode nil)
          (user-error "Clause navigation requires monad-mode"))
        (add-hook 'after-change-functions #'monad-clauses--invalidate nil t))
    (remove-hook 'after-change-functions #'monad-clauses--invalidate t)
    (monad-clauses-clear-folds)))

(provide 'monad-clauses)
;;; monad-clauses.el ends here
