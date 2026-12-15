;;; monad-interaction.el --- Serialized Monad compiler interactions -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Agda2's interaction mode serializes compiler requests, tracks editor
;; state, and dispatches responses to source and information buffers.  This
;; is a Monad-native transport-neutral implementation of those same editor
;; contracts.  It does not pretend that Monad accepts Agda's IOTCM wire
;; format: `monad-interaction-backend' must be explicitly provided by a
;; real Monad compiler adapter.  The backend receives a request plist and
;; a completion function (STATUS PAYLOAD).  One request is in flight at a
;; time; stale replies following reset are ignored.  Both synchronous and
;; asynchronous adapters are supported, making ERT coverage deterministic.

;;; Code:

(require 'cl-lib)
(require 'subr-x)
(require 'monad-goals)

;;; Customization

(defgroup monad-interaction nil
  "Compiler interaction and information buffers for Monad."
  :group 'monad)

(defcustom monad-interaction-info-buffer "*Monad Information*"
  "Name of the reusable buffer for interactive compiler responses."
  :type 'string
  :group 'monad-interaction)

;;; Buffer-local Session

(defvar-local monad-interaction-backend nil
  "Compiler adapter accepting (REQUEST COMPLETE).

REQUEST is a plist with :id, :kind, :payload, and :buffer.
COMPLETE is a function taking STATUS (ok or error) and PAYLOAD.
The adapter must call COMPLETE exactly once; repeated calls are ignored.")

(defvar-local monad-interaction-state-change-functions nil
  "Hook called with EVENT, REQUEST, STATUS and PAYLOAD.

EVENT is `submitted', `started', `completed' or `reset'.  The other arguments
are nil when they do not apply.  Hooks run in the original source
buffer.  A disabled observer adds no persistent hooks or advice.")

(defvar-local monad-interaction-info-render-function nil
  "Optional function to render interactive information.

When non-nil, it receives TITLE and CONTENTS in the source buffer.
The default nil keeps the original `special-mode' presentation.")

(defun monad-interaction--notify (event &optional request status payload)
  "Notify interested modules of EVENT, REQUEST, STATUS and PAYLOAD.

An observer error cannot block requests or strand a compiler session."
  (when monad-interaction-state-change-functions
    (condition-case err
        (run-hook-with-args 'monad-interaction-state-change-functions
                            event request status payload)
      (error
       (display-warning 'monad-interaction
                        (format "Compiler status observer failed: %s"
                                (error-message-string err))
                        :warning)))))

(defvar-local monad-interaction--pending nil
  "Requests waiting for dispatch, in FIFO order.")

(defvar-local monad-interaction--active nil
  "Currently active compiler request, or nil.")

(defvar-local monad-interaction--generation 0
  "Reset generation used to invalidate delayed compiler responses.")

(defvar-local monad-interaction--last-id 0
  "Last issued request identifier in this buffer.")

(defvar-local monad-interaction--dispatching nil
  "Non-nil while the serialized request dispatch loop is running.")

;;; Request State Machine

(defun monad-interaction-reset ()
  "Cancel pending requests and invalidate replies to the active request.

The compiler process is owned by the configured backend.  This command
only resets the editor-side request queue and callback state."
  (interactive)
  (cl-incf monad-interaction--generation)
  (setq monad-interaction--pending nil
        monad-interaction--active nil)
  (monad-interaction--notify 'reset))

(defun monad-interaction--complete (buffer request generation status payload)
  "Complete REQUEST from BUFFER if GENERATION is still current.

Pass STATUS and PAYLOAD to its callback, then dispatch the next request.
Stale, duplicated, and post-reset responses are ignored."
  (when (buffer-live-p buffer)
    (with-current-buffer buffer
      (when (and (= generation monad-interaction--generation)
                 (eq request monad-interaction--active))
        (setq monad-interaction--active nil)
        (monad-interaction--notify 'completed request status payload)
        (unwind-protect
            (when-let* ((callback (plist-get request :callback)))
              (funcall callback status payload))
          (monad-interaction--dispatch))))))

(defun monad-interaction--dispatch ()
  "Send queued requests without recursing for synchronous backends.

An immediate callback is allowed to enqueue another request.  The
outermost dispatch loop consumes it iteratively; nested dispatch calls
are no-ops until that loop has finished its current request."
  (unless monad-interaction--dispatching
    (let ((monad-interaction--dispatching t))
      (while (and (null monad-interaction--active)
                  monad-interaction--pending)
        (let* ((request (pop monad-interaction--pending))
               (buffer (current-buffer))
               (generation monad-interaction--generation)
               (backend monad-interaction-backend))
          (setq monad-interaction--active request)
          (monad-interaction--notify 'started request)
          (condition-case err
              (funcall backend request
                       (lambda (status payload)
                         (monad-interaction--complete
                          buffer request generation status payload)))
            (error
             (monad-interaction--complete
              buffer request generation 'error
              (error-message-string err)))))))))

(defun monad-interaction-submit (kind payload &optional callback)
  "Submit a Monad compiler request of KIND with PAYLOAD.

CALLBACK, if non-nil, receives (STATUS PAYLOAD) once for the request.
Return a monotonic request identifier.  Requests are serialized per
source buffer and are never automatically sent to an Agda executable."
  (unless (functionp monad-interaction-backend)
    (user-error "No Monad compiler interaction backend is configured"))
  (unless (and kind (symbolp kind))
    (user-error "Monad request kind must be a symbol"))
  (when (and callback (not (functionp callback)))
    (user-error "Monad request callback must be a function"))
  (let* ((id (cl-incf monad-interaction--last-id))
         (request (list :id id :kind kind :payload payload
                        :callback callback :buffer (current-buffer))))
    (setq monad-interaction--pending
          (nconc monad-interaction--pending (list request)))
    (monad-interaction--notify 'submitted request)
    (monad-interaction--dispatch)
    id))

;;; Information Buffer

(defun monad-interaction-show-info (title contents)
  "Display CONTENTS with TITLE in the configured information renderer."
  (if (functionp monad-interaction-info-render-function)
      (funcall monad-interaction-info-render-function title contents)
    (let ((buffer (get-buffer-create monad-interaction-info-buffer)))
    (with-current-buffer buffer
      (let ((inhibit-read-only t))
        (erase-buffer)
        (insert (format "%s\n%s\n\n%s\n"
                        title (make-string (length title) ?─) contents))
        (goto-char (point-min))
        (special-mode)))
      (display-buffer buffer)
      buffer)))

(defun monad-interaction--info-callback (title)
  "Return a response callback presenting information under TITLE."
  (lambda (status payload)
    (monad-interaction-show-info
     (if (eq status 'ok) title (concat title " — error"))
     (format "%s" payload))))

;;; Query Actions

(defun monad-interaction--expression-at-point ()
  "Return the selected region or the Monad symbol at point."
  (if (use-region-p)
      (buffer-substring-no-properties (region-beginning) (region-end))
    (or (thing-at-point 'symbol t)
        (user-error "No Monad expression at point"))))

(defun monad-interaction-infer-type ()
  "Request the Monad type of the selected expression or symbol."
  (interactive)
  (monad-interaction-submit
   'infer-type
   (list :expression (monad-interaction--expression-at-point)
         :file buffer-file-name)
   (monad-interaction--info-callback "Monad inferred type")))

(defun monad-interaction-normalize ()
  "Request normalization of the selected Monad expression or symbol."
  (interactive)
  (monad-interaction-submit
   'normalize
   (list :expression (monad-interaction--expression-at-point)
         :file buffer-file-name)
   (monad-interaction--info-callback "Monad normalized expression")))

(defun monad-interaction-load ()
  "Request that the configured Monad compiler load the current file."
  (interactive)
  (unless buffer-file-name
    (user-error "Save this Monad buffer before requesting a load"))
  (monad-interaction-submit
   'load (list :file (expand-file-name buffer-file-name))
   (monad-interaction--info-callback "Monad load")))

(defun monad-interaction-goal-info ()
  "Request the type and context of the Monad goal at point."
  (interactive)
  (let ((goal (or (monad-goals-at-point)
                  (user-error "No Monad goal at point"))))
    (monad-interaction-submit
     'goal-info (list :id (overlay-get goal 'monad-goals-id))
     (monad-interaction--info-callback "Monad goal"))))

(defun monad-interaction-case-split ()
  "Request a compiler case split for the active Monad goal."
  (interactive)
  (let ((goal (or (monad-goals-at-point)
                  (user-error "No Monad goal at point"))))
    (monad-interaction-submit
     'case-split (list :id (overlay-get goal 'monad-goals-id))
     (monad-interaction--info-callback "Monad case split"))))

;;; Opt-in Minor Mode

(defvar-keymap monad-interaction-mode-map
  :doc "Keymap for opt-in Monad compiler interaction."
  "C-c C-i i" #'monad-interaction-infer-type
  "C-c C-i n" #'monad-interaction-normalize
  "C-c C-i l" #'monad-interaction-load
  "C-c C-i g" #'monad-interaction-goal-info
  "C-c C-i c" #'monad-interaction-case-split
  "C-c C-i q" #'monad-interaction-reset)

;;;###autoload
(define-minor-mode monad-interaction-mode
  "Toggle serialized compiler interactions in this Monad buffer.

The mode is transport-neutral.  A Monad compiler adapter must set the
buffer-local function `monad-interaction-backend' before requests work."
  :lighter " Interact"
  :keymap monad-interaction-mode-map
  (if monad-interaction-mode
      (unless (derived-mode-p 'monad-mode)
        (setq monad-interaction-mode nil)
        (user-error "Monad interaction requires monad-mode"))
    (monad-interaction-reset)))

;;; Package Registration

(provide 'monad-interaction)
;;; monad-interaction.el ends here
