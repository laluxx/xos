;;; monad-diagnostics.el --- Compiler diagnostics for Monad -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Source-range diagnostics, next-error navigation and a tabulated overview.
;; Reports are buffer-local and transactional: invalid compiler intervals
;; never erase a previously valid report.  An opt-in minor mode attaches to
;; the optional JSON editor server's "diagnostics" notification, without
;; interfering with Monad's syntax-only font-lock or compiler command keys.

;;; Code:

(require 'cl-lib)
(require 'tabulated-list)
(require 'monad-process)

;;; Faces and Configuration

(defgroup monad-diagnostics nil
  "Compiler diagnostics and source navigation for Monad."
  :group 'monad)

(defface monad-diagnostics-error-face
  '((t :underline (:style wave :color "red")))
  "Face for a compiler-reported Monad error."
  :group 'monad-diagnostics)

(defface monad-diagnostics-warning-face
  '((t :underline (:style wave :color "orange")))
  "Face for a compiler-reported Monad warning."
  :group 'monad-diagnostics)

(defface monad-diagnostics-note-face
  '((t :inherit shadow :underline t))
  "Face for an informational Monad compiler message."
  :group 'monad-diagnostics)

(defcustom monad-diagnostics-wrap-navigation t
  "Whether source diagnostic navigation wraps around the buffer."
  :type 'boolean
  :group 'monad-diagnostics)

;;; Buffer State

(defvar-local monad-diagnostics--overlays nil
  "Diagnostic overlays owned by the source buffer.")

(defvar-local monad-diagnostics--prior-next-error nil
  "Previous local `next-error-function' value, if any.")

(defvar-local monad-diagnostics--prior-next-error-local-p nil
  "Whether `next-error-function' was local before enabling diagnostics.")

(defvar-local monad-diagnostics--source nil
  "Original source buffer for a diagnostics list buffer.")

;;; Validation and Storage

(defun monad-diagnostics--severity (severity)
  "Normalize SEVERITY from an Elisp or JSON transport value."
  (let ((name (if (symbolp severity) (symbol-name severity) severity)))
    (unless (and (stringp name)
                 (member name '("error" "warning" "info")))
      (user-error "Unknown Monad diagnostic severity: %S" severity))
    (intern name)))

(defun monad-diagnostics--validate (spec)
  "Return a normalized diagnostic SPEC, or raise a user error."
  (unless (and (listp spec)
               (cl-every (lambda (key) (plist-member spec key))
                         '(:severity :start :end :message))
               (integerp (plist-get spec :start))
               (integerp (plist-get spec :end))
               (stringp (plist-get spec :message))
               (<= (point-min) (plist-get spec :start)
                   (plist-get spec :end) (point-max)))
    (user-error "Invalid Monad compiler diagnostic: %S" spec))
  (list :severity (monad-diagnostics--severity
                   (plist-get spec :severity))
        :start (plist-get spec :start)
        :end (plist-get spec :end)
        :message (plist-get spec :message)))

(defun monad-diagnostics--face (severity)
  "Return the display face for diagnostic SEVERITY."
  (pcase severity
    ('error 'monad-diagnostics-error-face)
    ('warning 'monad-diagnostics-warning-face)
    (_ 'monad-diagnostics-note-face)))

(defun monad-diagnostics--live ()
  "Return the current buffer's diagnostics in source order."
  (sort (cl-remove-if-not #'overlay-buffer
                          (copy-sequence monad-diagnostics--overlays))
        (lambda (left right)
          (< (overlay-start left) (overlay-start right)))))

(defun monad-diagnostics-clear ()
  "Delete the compiler diagnostic overlays from the source buffer."
  (interactive)
  (mapc #'delete-overlay monad-diagnostics--overlays)
  (setq monad-diagnostics--overlays nil))

(defun monad-diagnostics-replace (specs)
  "Replace compiler diagnostics with validated SPECS.

Each specification contains :severity, :start, :end and :message.
No source text is modified.  All entries are validated before any old
highlighting is discarded.  Return the new overlays in source order."
  (unless (listp specs)
    (user-error "Monad diagnostics must be a list"))
  (let ((normalized (mapcar #'monad-diagnostics--validate specs)))
    (monad-diagnostics-clear)
    (dolist (spec normalized)
      (let ((overlay (make-overlay (plist-get spec :start)
                                   (plist-get spec :end) nil t nil)))
        (overlay-put overlay 'monad-diagnostics t)
        (overlay-put overlay 'monad-diagnostics-severity
                     (plist-get spec :severity))
        (overlay-put overlay 'face
                     (monad-diagnostics--face (plist-get spec :severity)))
        (overlay-put overlay 'help-echo (plist-get spec :message))
        (overlay-put overlay 'priority 50)
        (push overlay monad-diagnostics--overlays)))
    (monad-diagnostics--live)))

;;; Navigation

(defun monad-diagnostics-at-point (&optional position)
  "Return a diagnostic overlay at POSITION, or at point."
  (cl-find-if (lambda (overlay) (overlay-get overlay 'monad-diagnostics))
              (overlays-at (or position (point)))))

(defun monad-diagnostics-next (&optional count reset)
  "Visit COUNT diagnostics forward or backward, optionally RESET position.

A negative COUNT searches backward.  This is also a valid local
`next-error-function' implementation for the standard Emacs interface."
  (interactive "p")
  (let* ((count (or count 1))
         (forward (>= count 0))
         (ordered (if forward (monad-diagnostics--live)
                    (reverse (monad-diagnostics--live))))
         (position (if reset
                       (if forward (1- (point-min)) (1+ (point-max)))
                     (point)))
         target)
    (dotimes (_ (abs count))
      (setq target
            (cl-find-if
             (lambda (overlay)
               (if forward
                   (> (overlay-start overlay) position)
                 (< (overlay-start overlay) position)))
             ordered))
      (unless target
        (when monad-diagnostics-wrap-navigation
          (setq target (car ordered))))
      (unless target
        (user-error "No more Monad compiler diagnostics"))
      (setq position (overlay-start target)))
    (when target
      (goto-char (overlay-start target))
      (message "%s: %s"
               (upcase (symbol-name
                        (overlay-get target 'monad-diagnostics-severity)))
               (overlay-get target 'help-echo)))
    target))

(defun monad-diagnostics-previous (&optional count)
  "Visit COUNT compiler diagnostics backward from point."
  (interactive "p")
  (monad-diagnostics-next (- (or count 1))))

;;; Tabulated Diagnostic List

(defun monad-diagnostics--entries (source)
  "Build `tabulated-list-entries' for diagnostic overlays in SOURCE."
  (when (buffer-live-p source)
    (with-current-buffer source
      (mapcar
       (lambda (overlay)
         (list overlay
               (vector
                (upcase (symbol-name
                         (overlay-get overlay 'monad-diagnostics-severity)))
                (number-to-string
                 (line-number-at-pos (overlay-start overlay)))
                (overlay-get overlay 'help-echo))))
       (monad-diagnostics--live)))))

(define-derived-mode monad-diagnostics-list-mode tabulated-list-mode
  "Monad Diagnostics"
  "Tabulated list of compiler messages for a Monad source buffer."
  (setq tabulated-list-format
        [("Severity" 10 t) ("Line" 8 t) ("Message" 64 t)])
  (setq tabulated-list-padding 2)
  (tabulated-list-init-header))

(defun monad-diagnostics-list-visit ()
  "Visit the source range of the diagnostic on the current row."
  (interactive)
  (let ((overlay (tabulated-list-get-id)))
    (unless (and (overlayp overlay) (overlay-buffer overlay))
      (user-error "No active Monad diagnostic on this row"))
    (pop-to-buffer (overlay-buffer overlay))
    (goto-char (overlay-start overlay))))

(define-key monad-diagnostics-list-mode-map (kbd "RET")
            #'monad-diagnostics-list-visit)

(defun monad-diagnostics-show ()
  "Display an indexed list of compiler diagnostics for this source buffer."
  (interactive)
  (let* ((source (current-buffer))
         (buffer (get-buffer-create
                  (format "*Monad Diagnostics: %s*" (buffer-name source)))))
    (with-current-buffer buffer
      (monad-diagnostics-list-mode)
      (setq monad-diagnostics--source source)
      (setq tabulated-list-entries (monad-diagnostics--entries source))
      (tabulated-list-print t))
    (display-buffer buffer)
    buffer))

;;; Optional Server Notifications

(defun monad-diagnostics-handle-notification (method params)
  "Apply compiler diagnostic PARAMS when notification METHOD matches.

The optional JSON-line editor server emits a list of diagnostic objects
in its `diagnostics' event.  Unsupported notifications are ignored."
  (when (equal method "diagnostics")
    (monad-diagnostics-replace params)))

;;; Minor Mode

;;;###autoload
(define-minor-mode monad-diagnostics-mode
  "Toggle live Monad compiler diagnostics in the current source buffer.

The mode does not start the compiler.  If a JSON-line server is
connected, its validated diagnostics notifications update source
highlights automatically."
  :lighter " Diag"
  (when (and monad-diagnostics-mode
             (not (derived-mode-p 'monad-mode)))
    (setq monad-diagnostics-mode nil)
    (user-error "Monad diagnostics require monad-mode"))
  (if monad-diagnostics-mode
      (progn
        (setq monad-diagnostics--prior-next-error-local-p
              (local-variable-p 'next-error-function))
        (setq monad-diagnostics--prior-next-error
              (and monad-diagnostics--prior-next-error-local-p
                   next-error-function))
        (setq-local next-error-function #'monad-diagnostics-next)
        (add-hook 'monad-process-notification-functions
                  #'monad-diagnostics-handle-notification nil t))
    (remove-hook 'monad-process-notification-functions
                 #'monad-diagnostics-handle-notification t)
    (if monad-diagnostics--prior-next-error-local-p
        (setq-local next-error-function
                    monad-diagnostics--prior-next-error)
      (kill-local-variable 'next-error-function))
    (monad-diagnostics-clear)))

;;; Package Registration

(provide 'monad-diagnostics)
;;; monad-diagnostics.el ends here
