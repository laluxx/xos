;;; monad-goals.el --- Interactive proof goals for Monad -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Adapt Agda2's numbered goals, navigation, and give/replacement operations
;; to Monad using source-range overlays.  The editor never manufactures a
;; compiler protocol: a future Monad backend can pass accepted source ranges
;; to `monad-goals-replace-all'.  All operations are buffer local, while
;; explicit source editing remains undoable through ordinary Emacs commands.
;; This feature is opt-in.  It never overrides Monad's existing j/k/TAB keys.

;;; Code:

(require 'cl-lib)
(require 'subr-x)

;;; Customization and Faces

(defgroup monad-goals nil
  "Source goals and holes for Monad."
  :group 'monad)

(defface monad-goals-face
  '((t :inherit highlight))
  "Face for an active Monad proof goal."
  :group 'monad-goals)

(defcustom monad-goals-wrap-navigation t
  "Whether goal navigation wraps at the beginning and end of a buffer."
  :type 'boolean
  :group 'monad-goals)

;;; Buffer-local State

(defvar-local monad-goals--overlays nil
  "Overlays owned by the current buffer's goal subsystem.")

(defun monad-goals--live ()
  "Return currently active goals sorted by source position."
  (sort (cl-remove-if-not #'overlay-buffer (copy-sequence monad-goals--overlays))
        (lambda (left right)
          (< (overlay-start left) (overlay-start right)))))

(defun monad-goals--valid-range-p (begin end)
  "Return non-nil when BEGIN and END are valid buffer positions."
  (and (integerp begin)
       (integerp end)
       (<= (point-min) begin end (point-max))))

;;; Goal Creation and Cleanup

(defun monad-goals-add (id begin end &optional help)
  "Mark goal ID in the source interval BEGIN to END, with optional HELP.

The interval is expressed in Emacs buffer positions and does not alter
source text.  Duplicate IDs are replaced without touching other goals."
  (unless (monad-goals--valid-range-p begin end)
    (user-error "Invalid Monad goal range: %S..%S" begin end))
  (when-let* ((old (cl-find id monad-goals--overlays
                           :key (lambda (overlay)
                                  (overlay-get overlay 'monad-goals-id))
                           :test #'equal)))
    (setq monad-goals--overlays (delq old monad-goals--overlays))
    (delete-overlay old))
  (let ((overlay (make-overlay begin end nil t nil)))
    (overlay-put overlay 'monad-goals-id id)
    (overlay-put overlay 'face 'monad-goals-face)
    (overlay-put overlay 'help-echo (or help (format "Monad goal %s" id)))
    (overlay-put overlay 'evaporate nil)
    (push overlay monad-goals--overlays)
    overlay))

(defun monad-goals-clear ()
  "Delete every Monad goal overlay in the current buffer."
  (interactive)
  (mapc #'delete-overlay monad-goals--overlays)
  (setq monad-goals--overlays nil))

(defun monad-goals-replace-all (specs)
  "Replace all active goals with SPECS from the compiler.

Each element is (ID BEGIN END &optional HELP).  Validate all intervals
before changing the current overlays, so a malformed response does not
remove correct goals.  Return the new overlays in source order."
  (unless (and (listp specs)
               (cl-every (lambda (spec)
                           (and (listp spec)
                                (>= (length spec) 3)
                                (monad-goals--valid-range-p
                                 (nth 1 spec) (nth 2 spec))))
                         specs))
    (user-error "Invalid Monad goal specification: %S" specs))
  (monad-goals-clear)
  (dolist (spec specs)
    (apply #'monad-goals-add spec))
  (monad-goals--live))

;;; Goal Removal

(defun monad-goals-remove (id)
  "Remove the goal identified by ID without disturbing other goals.

Return non-nil if a live goal was removed.  This is used after a
compiler-validated give/refine/source edit, never as proof checking."
  (let ((goal (cl-find id (monad-goals--live)
                       :key (lambda (overlay)
                              (overlay-get overlay 'monad-goals-id))
                       :test #'equal)))
    (when goal
      (setq monad-goals--overlays (delq goal monad-goals--overlays))
      (delete-overlay goal)
      t)))

;;; Goal Lookup and Navigation

(defun monad-goals-at-point (&optional position)
  "Return the Monad goal overlay at POSITION, defaulting to point."
  (cl-find-if (lambda (overlay)
                (overlay-get overlay 'monad-goals-id))
              (overlays-at (or position (point)))))

(defun monad-goals--navigate (forward)
  "Move to the next goal if FORWARD, otherwise the previous goal."
  (let* ((goals (monad-goals--live))
         (position (point))
         (ordered (if forward goals (reverse goals)))
         (candidate
          (cl-find-if (lambda (overlay)
                        (if forward
                            (> (overlay-start overlay) position)
                          (< (overlay-start overlay) position)))
                      ordered)))
    (unless candidate
      (when monad-goals-wrap-navigation
        (setq candidate (car ordered))))
    (when candidate
      (goto-char (overlay-start candidate)))
    candidate))

(defun monad-goals-next ()
  "Jump to the next Monad proof goal, optionally wrapping."
  (interactive)
  (or (monad-goals--navigate t)
      (user-error "No next Monad goal")))

(defun monad-goals-previous ()
  "Jump to the previous Monad proof goal, optionally wrapping."
  (interactive)
  (or (monad-goals--navigate nil)
      (user-error "No previous Monad goal")))

(defun monad-goals-show-info ()
  "Display the goal identifier and compiler-provided help at point."
  (interactive)
  (let ((overlay (monad-goals-at-point)))
    (unless overlay
      (user-error "No Monad goal at point"))
    (message "%s" (overlay-get overlay 'help-echo))))

;;; Source Editing

(defun monad-goals-give (replacement)
  "Replace the Monad goal at point with REPLACEMENT as one undoable edit.

This is a source-level replacement, not a claim that a proof term has
been typechecked.  Compiler-backed checking must be implemented by the
backend before any such result can be marked solved."
  (interactive (list (read-string "Give Monad expression: ")))
  (unless (stringp replacement)
    (user-error "Monad replacement must be a string"))
  (let ((overlay (monad-goals-at-point)))
    (unless overlay
      (user-error "No Monad goal at point"))
    (let ((begin (overlay-start overlay))
          (end (overlay-end overlay)))
      (atomic-change-group
        (delete-region begin end)
        (goto-char begin)
        (insert replacement))
      (setq monad-goals--overlays (delq overlay monad-goals--overlays))
      (delete-overlay overlay)
      replacement)))

;;; Opt-in Minor Mode

(declare-function monad-goal-overview-show "monad-goal-overview" ())

(defun monad-goals-overview ()
  "Show the editor's locally known goal overlays in a source table."
  (interactive)
  (require 'monad-goal-overview)
  (monad-goal-overview-show))


(defvar-keymap monad-goals-mode-map
  :doc "Keymap for opt-in Monad source-goal interaction."
  "C-c C-g n" #'monad-goals-next
  "C-c C-g p" #'monad-goals-previous
  "C-c C-g g" #'monad-goals-give
  "C-c C-g i" #'monad-goals-show-info
  "C-c C-g c" #'monad-goals-clear
  "C-c C-g l" #'monad-goals-overview)

;;;###autoload
(define-minor-mode monad-goals-mode
  "Toggle numbered proof-goal navigation for the current Monad buffer.

Goal markers are installed explicitly by `monad-goals-add' or through a
future compiler adapter.  Turning the mode off always removes them."
  :lighter " Goals"
  :keymap monad-goals-mode-map
  (when (and monad-goals-mode
             (not (derived-mode-p 'monad-mode)))
    (setq monad-goals-mode nil)
    (user-error "Monad goals require a monad-mode buffer"))
  (unless monad-goals-mode
    (monad-goals-clear)))

;;; Package Registration

(provide 'monad-goals)
;;; monad-goals.el ends here
