;;; monad-goal-commands.el --- Agda-style proof actions for Monad -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Provide the editor half of Agda's goal command family, without assuming
;; that Monad speaks Agda's IOTCM protocol.  Requests are serialized by
;; `monad-interaction', and only a backend that explicitly returns validated
;; source-edit plists can modify the current buffer.  Unrecognized replies
;; remain information, not proof of a solved obligation.  The editing
;; commands preserve goal identity, source snapshots and buffer revisions.
;; All bindings are opt-in and live under C-c C-i to avoid displacing the
;; traditional Monad bindings for TAB, j/k, and C-c C-c.

;;; Code:

(require 'cl-lib)
(require 'monad-goals)
(require 'monad-interaction)
(require 'monad-source-edits)

;;; Goal Selection

(defun monad-goal-commands--goal ()
  "Return the live goal overlay at point, or signal a user error."
  (or (monad-goals-at-point)
      (user-error "Point is not in a Monad proof goal")))

(defun monad-goal-commands--snapshot (goal)
  "Capture GOAL's identity, source range and buffer revision."
  (let ((start (overlay-start goal))
        (end (overlay-end goal)))
    (list :goal-id (overlay-get goal 'monad-goals-id)
          :start start
          :end end
          :original (buffer-substring-no-properties start end)
          :revision (buffer-chars-modified-tick)
          :file buffer-file-name)))

;;; Compiler Reply Validation

(defun monad-goal-commands--apply-reply (goal snapshot reply)
  "Apply compiler REPLY to GOAL using SNAPSHOT for stale-response checks.

An accepted edit response is a plist with :goal-id and :edits.
Every source edit has :start, :end, :expected and :text.  The edit is
rejected if the goal moved, changed, or disappeared while the compiler
was working.  Only after a successful edit is the old goal removed."
  (unless (and (listp reply)
               (plist-member reply :edits)
               (equal (plist-get reply :goal-id)
                      (plist-get snapshot :goal-id)))
    (user-error "Monad compiler did not return a valid goal edit"))
  (unless (and (eq (overlay-buffer goal) (current-buffer))
               (equal (overlay-get goal 'monad-goals-id)
                      (plist-get snapshot :goal-id))
               (= (overlay-start goal) (plist-get snapshot :start))
               (= (overlay-end goal) (plist-get snapshot :end)))
    (user-error "Monad goal moved before the compiler replied"))
  (let ((count (monad-source-edits-apply
                (plist-get reply :edits)
                (plist-get snapshot :revision))))
    (monad-goals-remove (plist-get snapshot :goal-id))
    count))

(defun monad-goal-commands--on-reply (source goal snapshot title edits-p
                                           status reply)
  "Present STATUS and REPLY for SOURCE's GOAL, SNAPSHOT and TITLE.

When EDITS-P is non-nil, allow a compiler-approved source edit."
  (when (buffer-live-p source)
    (with-current-buffer source
      (cond
       ((not (eq status 'ok))
        (monad-interaction-show-info
         (concat title " — compiler error") (format "%s" reply)))
       ((and edits-p (listp reply) (plist-member reply :edits))
        (condition-case err
            (let ((count (monad-goal-commands--apply-reply goal snapshot reply)))
              (message "Monad: applied %d validated source edit(s)" count))
          (error
           (monad-interaction-show-info
            (concat title " — rejected edit")
            (error-message-string err)))))
       (t
        (monad-interaction-show-info title (format "%s" reply)))))))

;;; Goal Requests

(defun monad-goal-commands--submit (kind &optional expression edit-p)
  "Send KIND with optional EXPRESSION for the goal at point.

If EDIT-P, a successful source-edit reply may update the buffer after
full revision and expected-content validation.  Return a request ID."
  (let* ((goal (monad-goal-commands--goal))
         (snapshot (monad-goal-commands--snapshot goal))
         (source (current-buffer))
         (input (or expression (plist-get snapshot :original)))
         (title (format "Monad %s" (symbol-name kind))))
    (monad-interaction-submit
     kind
     (list :id (plist-get snapshot :goal-id)
           :range (cons (plist-get snapshot :start)
                        (plist-get snapshot :end))
           :expression input
           :file (plist-get snapshot :file))
     (lambda (status reply)
       (monad-goal-commands--on-reply source goal snapshot title edit-p
                                      status reply)))))

;;; Goal Information

(defun monad-goal-commands-type ()
  "Request the type expected at the goal under point."
  (interactive)
  (monad-goal-commands--submit 'goal-type))

(defun monad-goal-commands-context ()
  "Request the local typechecking context at the goal under point."
  (interactive)
  (monad-goal-commands--submit 'goal-context))

(defun monad-goal-commands-type-and-context ()
  "Request both the goal type and its local context."
  (interactive)
  (monad-goal-commands--submit 'goal-and-context))

(defun monad-goal-commands-helper-type ()
  "Request a helper function type suitable for the current goal."
  (interactive)
  (monad-goal-commands--submit 'helper-function-type))

;;; Proof Construction

(defun monad-goal-commands-give (expression)
  "Ask the compiler to check EXPRESSION for the current goal.

Unlike `monad-goals-give', this never changes source before a validated
compiler response."
  (interactive (list (read-string "Give Monad term: ")))
  (monad-goal-commands--submit 'give expression t))

(defun monad-goal-commands-elaborate-give (expression)
  "Ask the compiler to elaborate EXPRESSION and give it at this goal."
  (interactive (list (read-string "Elaborate and give Monad term: ")))
  (monad-goal-commands--submit 'elaborate-give expression t))

(defun monad-goal-commands-refine (expression)
  "Ask the compiler to refine the goal using EXPRESSION."
  (interactive (list (read-string "Refine Monad term: ")))
  (monad-goal-commands--submit 'refine expression t))

(defun monad-goal-commands-case-split ()
  "Ask the compiler for case-splitting source edits at the goal."
  (interactive)
  (monad-goal-commands--submit 'case-split nil t))

(defun monad-goal-commands-auto ()
  "Request proof search for the goal at point."
  (interactive)
  (monad-goal-commands--submit 'auto nil t))

(defun monad-goal-commands-solve ()
  "Request a solver-generated expression for the current goal."
  (interactive)
  (monad-goal-commands--submit 'solve nil t))

;;; Optional Goal Command Keymap

(defvar-keymap monad-goal-commands-mode-map
  :doc "Compiler-checked, opt-in Monad proof commands."
  "C-c C-i t" #'monad-goal-commands-type
  "C-c C-i e" #'monad-goal-commands-context
  "C-c C-i ." #'monad-goal-commands-type-and-context
  "C-c C-i h" #'monad-goal-commands-helper-type
  "C-c C-i SPC" #'monad-goal-commands-give
  "C-c C-i m" #'monad-goal-commands-elaborate-give
  "C-c C-i r" #'monad-goal-commands-refine
  "C-c C-i a" #'monad-goal-commands-auto
  "C-c C-i s" #'monad-goal-commands-solve
  "C-c C-i C" #'monad-goal-commands-case-split)

;;;###autoload
(define-minor-mode monad-goal-commands-mode
  "Toggle compiler-checked, Agda-style goal commands in Monad buffers.

This mode requires a configured `monad-interaction-backend' before
commands can execute.  It never runs a compiler implicitly."
  :lighter " Proof"
  :keymap monad-goal-commands-mode-map
  (when (and monad-goal-commands-mode
             (not (derived-mode-p 'monad-mode)))
    (setq monad-goal-commands-mode nil)
    (user-error "Monad proof actions require monad-mode")))

;;; Package Registration

(provide 'monad-goal-commands)
;;; monad-goal-commands.el ends here
