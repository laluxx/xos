;;; monad-status.el --- Agda-style compiler status for Monad -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Port Agda2's external compiler status and mode-line presentation to the
;; transport-neutral Monad interaction architecture.  Session state comes
;; from real request callbacks and server status notifications, never from
;; guessed compiler responses.  Enabling the mode does not start a server.
;; Hooks and mode-line entries are buffer-local and removed on disable.

;;; Code:

(require 'subr-x)
(require 'monad-interaction)
(require 'monad-process)

;;; Customization

(defgroup monad-status nil
  "Status reporting for interactive Monad compiler sessions."
  :group 'monad-interaction)

(defcustom monad-status-show-external t
  "When non-nil, show the compiler-reported external status text."
  :type 'boolean
  :group 'monad-status)

(defcustom monad-status-max-message-length 80
  "Maximum number of characters displayed from a server status message."
  :type 'integer
  :group 'monad-status)

;;; Session State

(defvar-local monad-status--phase 'disconnected
  "Current observed compiler phase: disconnected, idle, busy or error.")

(defvar-local monad-status--external ""
  "Most recent validated external compiler status string.")

(defvar-local monad-status--last-error nil
  "Most recent compiler request error, or nil.")

(defvar-local monad-status--inflight nil
  "Request ID currently observed by the status mode.")

;;; Mode-Line Presentation

(defun monad-status--label ()
  "Return a short mode-line string for this buffer's status."
  (let* ((phase (pcase monad-status--phase
                  ('busy "checking")
                  ('idle "ready")
                  ('error "error")
                  (_ "offline")))
         (external (and monad-status-show-external
                        (not (string-empty-p monad-status--external))
                        monad-status--external)))
    (concat " Monad[" phase (if external (concat ":" external) "") "]")))

(defun monad-status--refresh ()
  "Refresh the buffer-local mode-line status without redisplaying windows."
  (force-mode-line-update))

(defun monad-status--clean-message (message)
  "Validate and shorten external compiler status MESSAGE."
  (unless (stringp message)
    (user-error "Monad status must be a string"))
  (let ((text (string-trim
               (replace-regexp-in-string "[[:cntrl:]\n\r\t]+" " " message))))
    (substring text 0 (min (length text)
                            (max 8 monad-status-max-message-length)))))

;;; Interaction and Transport Events

(defun monad-status--interaction-event (event request status payload)
  "Update status after interaction EVENT with REQUEST, STATUS and PAYLOAD."
  (pcase event
    ('submitted
     (setq monad-status--phase 'busy))
    ('started
     (setq monad-status--phase 'busy
           monad-status--inflight (plist-get request :id)
           monad-status--last-error nil))
    ('completed
     (setq monad-status--inflight nil)
     (if (eq status 'ok)
         (setq monad-status--phase
               (if monad-interaction--pending 'busy 'idle)
               monad-status--last-error nil)
       (setq monad-status--phase 'error
             monad-status--last-error payload)))
    ('reset
     (setq monad-status--phase
           (if (functionp monad-interaction-backend) 'idle 'disconnected)
           monad-status--inflight nil
           monad-status--last-error nil)))
  (monad-status--refresh))

(defun monad-status--notification (method params)
  "Handle optional compiler status METHOD and PARAMS notifications.

The JSON-line transport uses METHOD `status'.  PARAMS must be a string
or a plist with a string :text value.  Invalid notifications are ignored."
  (when (equal method "status")
    (let ((text (cond ((stringp params) params)
                      ((and (listp params)
                            (stringp (plist-get params :text)))
                       (plist-get params :text)))))
      (when text
        (setq monad-status--external (monad-status--clean-message text))
        (monad-status--refresh)))))

;;; User Commands

(defun monad-status-describe ()
  "Describe the locally observed Monad session without querying a server."
  (interactive)
  (message "Monad status: %s%s"
           monad-status--phase
           (if monad-status--last-error
               (format " (%s)" monad-status--last-error)
             "")))

;;; Opt-in Minor Mode

;;;###autoload
(define-minor-mode monad-status-mode
  "Show Agda-style compiler activity and external status in the mode line.

No process is started, and original major-mode bindings are preserved."
  :lighter (:eval (monad-status--label))
  (if monad-status-mode
      (if (not (derived-mode-p 'monad-mode))
          (progn
            (setq monad-status-mode nil)
            (user-error "Monad status requires monad-mode"))
        (setq monad-status--phase
              (cond (monad-interaction--active 'busy)
                    ((functionp monad-interaction-backend) 'idle)
                    (t 'disconnected)))
        (add-hook 'monad-interaction-state-change-functions
                  #'monad-status--interaction-event nil t)
        (add-hook 'monad-process-notification-functions
                  #'monad-status--notification nil t))
    (remove-hook 'monad-interaction-state-change-functions
                 #'monad-status--interaction-event t)
    (remove-hook 'monad-process-notification-functions
                 #'monad-status--notification t)
    (setq monad-status--phase 'disconnected
          monad-status--external ""
          monad-status--last-error nil
          monad-status--inflight nil))
  (monad-status--refresh))

;;; Package Registration

(provide 'monad-status)
;;; monad-status.el ends here
