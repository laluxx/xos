;;; monad-cycle03-goal-commands-test.el --- Compiler goal request tests -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Characterize Agda-style goal actions, request serialization and safe
;; compiler edits with a deterministic fake Monad backend.

;;; Code:

(require 'ert)
(require 'monad-mode)
(require 'monad-goal-commands)

;;; Fixture

(defmacro monad-cycle03-with-goal (&rest body)
  "Run BODY with an active goal containing a question mark."
  (declare (indent 0) (debug t))
  `(with-temp-buffer
     (insert "f : Nat\nf = ?\n")
     (monad-mode)
     (monad-goals-add 17 13 14 "? : Nat")
     (goto-char 13)
     ,@body))

;;; Request Selection

(ert-deftest monad-cycle03-goal-context-payload ()
  "Context queries retain goal identity, range and expression."
  (monad-cycle03-with-goal
    (let (request)
      (setq monad-interaction-backend
            (lambda (r _done) (setq request r)))
      (monad-goal-commands-context)
      (should (eq (plist-get request :kind) 'goal-context))
      (should (equal (plist-get (plist-get request :payload) :id) 17))
      (should (equal (plist-get (plist-get request :payload) :range)
                     '(13 . 14)))
      (should (equal (plist-get (plist-get request :payload) :expression)
                     "?")))))

(ert-deftest monad-cycle03-goal-info-commands ()
  "Goal inspection sends the corresponding Monad request kinds."
  (dolist (entry '((monad-goal-commands-type . goal-type)
                   (monad-goal-commands-type-and-context . goal-and-context)
                   (monad-goal-commands-helper-type . helper-function-type)))
    (monad-cycle03-with-goal
      (let (seen)
        (setq monad-interaction-backend
              (lambda (r _done) (setq seen (plist-get r :kind))))
        (funcall (car entry))
        (should (eq seen (cdr entry)))))))

(ert-deftest monad-cycle03-goal-construction-kinds ()
  "Give, elaborate, refine, auto, solve and split preserve distinct kinds."
  (dolist (entry '((monad-goal-commands-give give "zero")
                   (monad-goal-commands-elaborate-give elaborate-give "zero")
                   (monad-goal-commands-refine refine "suc ?")
                   (monad-goal-commands-auto auto nil)
                   (monad-goal-commands-solve solve nil)
                   (monad-goal-commands-case-split case-split nil)))
    (monad-cycle03-with-goal
      (let (seen)
        (setq monad-interaction-backend
              (lambda (request _done)
                (setq seen (plist-get request :kind))))
        (if (nth 2 entry)
            (funcall (car entry) (nth 2 entry))
          (funcall (car entry)))
        (should (eq seen (cadr entry)))))))

(ert-deftest monad-cycle03-goal-commands-require-goal ()
  "No proof command can silently submit outside a goal."
  (with-temp-buffer
    (insert "f = zero")
    (monad-mode)
    (setq monad-interaction-backend (lambda (_r _done) (error "Sent")))
    (should-error (monad-goal-commands-give "zero") :type 'user-error)))

;;; Compiler-approved Source Edits

(ert-deftest monad-cycle03-give-accepted-edit ()
  "A checked result replaces only the goal and removes its overlay."
  (monad-cycle03-with-goal
    (setq monad-interaction-backend
          (lambda (_request done)
            (funcall done 'ok
                     '(:goal-id 17
                       :edits ((:start 13 :end 14 :expected "?"
                                :text "zero"))))))
    (monad-goal-commands-give "zero")
    (should (equal (buffer-string) "f : Nat\nf = zero\n"))
    (should-not (monad-goals--live))))

(ert-deftest monad-cycle03-give-plain-success-does-not-edit ()
  "A success string is not itself authority to change the program."
  (monad-cycle03-with-goal
    (let ((monad-interaction-info-buffer " *Cycle03 goal info*"))
      (unwind-protect
          (progn
            (setq monad-interaction-backend
                  (lambda (_request done) (funcall done 'ok "accepted")))
            (monad-goal-commands-give "zero")
            (should (equal (buffer-string) "f : Nat\nf = ?\n"))
            (should (= 1 (length (monad-goals--live)))))
        (when (get-buffer monad-interaction-info-buffer)
          (kill-buffer monad-interaction-info-buffer))))))

(ert-deftest monad-cycle03-give-rejects-stale-reply ()
  "An edit arriving after source changes is rejected without mutation."
  (monad-cycle03-with-goal
    (let ((monad-interaction-info-buffer " *Cycle03 stale*"))
      (unwind-protect
          (let (complete)
            (setq monad-interaction-backend
                  (lambda (_request done) (setq complete done)))
            (monad-goal-commands-give "zero")
            (goto-char (point-max))
            (insert "\n")
            (funcall complete 'ok
                     '(:goal-id 17
                       :edits ((:start 13 :end 14 :expected "?"
                                :text "zero"))))
            (should (string-match-p "f = ?" (buffer-string)))
            (should (= 1 (length (monad-goals--live)))))
        (when (get-buffer monad-interaction-info-buffer)
          (kill-buffer monad-interaction-info-buffer))))))

(ert-deftest monad-cycle03-give-rejects-other-goal-id ()
  "A response for a different proof obligation cannot edit this one."
  (monad-cycle03-with-goal
    (let ((monad-interaction-info-buffer " *Cycle03 goal mismatch*"))
      (unwind-protect
          (progn
            (setq monad-interaction-backend
                  (lambda (_request done)
                    (funcall done 'ok
                             '(:goal-id 99
                               :edits ((:start 13 :end 14 :expected "?"
                                        :text "zero"))))))
            (monad-goal-commands-give "zero")
            (should (equal (buffer-string) "f : Nat\nf = ?\n")))
        (when (get-buffer monad-interaction-info-buffer)
          (kill-buffer monad-interaction-info-buffer))))))

(ert-deftest monad-cycle03-goal-remove-by-id ()
  "Accepted replacements remove one goal without removing neighbors."
  (monad-cycle03-with-goal
    (monad-goals-add 23 1 2)
    (should (monad-goals-remove 17))
    (should-not (monad-goals-remove 17))
    (should (= 1 (length (monad-goals--live))))
    (should (= (overlay-get (car (monad-goals--live)) 'monad-goals-id) 23))))

;;; Bindings

(ert-deftest monad-cycle03-goal-keys-are-opt-in ()
  "New proof commands do not displace original Monad editing keys."
  (with-temp-buffer
    (monad-mode)
    (let ((tab (key-binding (kbd "TAB")))
          (motion (key-binding (kbd "j"))))
      (monad-goal-commands-mode 1)
      (should (eq (key-binding (kbd "TAB")) tab))
      (should (eq (key-binding (kbd "j")) motion))
      (should (eq (key-binding (kbd "C-c C-i r"))
                  #'monad-goal-commands-refine))
      (monad-goal-commands-mode -1))))

;;; Package Registration

(provide 'monad-cycle03-goal-commands-test)
;;; monad-cycle03-goal-commands-test.el ends here
