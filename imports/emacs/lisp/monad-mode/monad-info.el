;;; monad-info.el --- Agda-style information windows for Monad -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Agda2's information buffer retains a readable compilation transcript,
;; supports navigation to source locations, and does not steal focus from
;; the source window.  This Monad version adds bounded per-source history,
;; copy/append actions, and explicit resource cleanup.  It replaces the
;; existing information renderer only while `monad-info-mode' is enabled.
;; A backend cannot cause source navigation without a user click.

;;; Code:

(require 'button)
(require 'cl-lib)
(require 'subr-x)
(require 'monad-interaction)

;;; Customization

(defgroup monad-info nil
  "Compiler information presentation for Monad source buffers."
  :group 'monad-interaction)

(defcustom monad-info-history-limit 32
  "Maximum number of information entries kept per Monad source buffer."
  :type 'integer
  :group 'monad-info)

(defcustom monad-info-window-max-height 0.35
  "Maximum fraction of the frame height used for the information window."
  :type 'number
  :group 'monad-info)

;;; Source Buffer State

(defvar-local monad-info--entries nil
  "Chronological entries, each a (TITLE . CONTENTS) cons.")

(defvar-local monad-info--index -1
  "Zero-based index of the displayed information entry.")

(defvar-local monad-info--buffer nil
  "Information buffer owned by this Monad source buffer.")

(defvar-local monad-info--prior-presenter nil
  "Interaction renderer used before enabling `monad-info-mode'.")

(defvar-local monad-info--prior-presenter-local-p nil
  "Whether the prior interaction renderer was buffer-local.")

(defvar-local monad-info--installed nil
  "Non-nil after this source installs its optional presenter.")

;;; Information View State

(defvar-local monad-info--source nil
  "Owning Monad source buffer for this information view.")

(defconst monad-info--location-regexp
  "\\(\\(?:/\\|~/\\)[^[:space:]:\n]+\\.mon\\):\\([0-9]+\\):\\([0-9]+\\)"
  "Recognize clickable Monad source references in compiler output.")

(define-derived-mode monad-info-view-mode special-mode "Monad Info"
  "Read-only compiler information with source links and entry history."
  (setq-local truncate-lines nil))

(define-key monad-info-view-mode-map (kbd "p") #'monad-info-previous)
(define-key monad-info-view-mode-map (kbd "n") #'monad-info-next)
(define-key monad-info-view-mode-map (kbd "c") #'monad-info-copy)
(define-key monad-info-view-mode-map (kbd "TAB") #'forward-button)
(define-key monad-info-view-mode-map (kbd "<backtab>") #'backward-button)
(define-key monad-info-view-mode-map (kbd "RET") #'push-button)

;;; Location Links

(defun monad-info--visit-button (button)
  "Visit the file and location recorded on BUTTON."
  (let ((file (button-get button 'monad-info-file))
        (line (button-get button 'monad-info-line))
        (column (button-get button 'monad-info-column)))
    (unless (and (stringp file) (file-regular-p file)
                 (integerp line) (> line 0)
                 (integerp column) (> column 0))
      (user-error "Invalid or unavailable Monad source location"))
    (let ((buffer (find-file-other-window file)))
      (with-current-buffer buffer
        (widen)
        (goto-char (point-min))
        (forward-line (1- line))
        (move-to-column (1- column)))
      buffer)))

(defun monad-info--link-locations (start end)
  "Make compiler-reported locations clickable between START and END."
  (save-excursion
    (goto-char start)
    (while (re-search-forward monad-info--location-regexp end t)
      (let ((file (match-string-no-properties 1))
            (line (string-to-number (match-string-no-properties 2)))
            (column (string-to-number (match-string-no-properties 3)))
            (beg (match-beginning 0))
            (finish (match-end 0)))
        (make-text-button
         beg finish
         'follow-link t
         'help-echo "Visit Monad source location"
         'monad-info-file (expand-file-name file)
         'monad-info-line line
         'monad-info-column column
         'action #'monad-info--visit-button)))))

;;; History Storage

(defun monad-info--record (title contents append)
  "Record TITLE and CONTENTS, updating the current entry when APPEND.

Called in the owning Monad source buffer.  Return the selected entry."
  (unless (and (stringp title) (stringp contents))
    (user-error "Monad information title and contents must be strings"))
  (if (and append (>= monad-info--index 0)
           (< monad-info--index (length monad-info--entries)))
      (let ((entry (nth monad-info--index monad-info--entries)))
        (setcdr entry (concat (cdr entry) contents)))
    ;; Like a browser, new output after moving back discards forward entries.
    (setq monad-info--entries
          (append (cl-subseq monad-info--entries 0 (1+ monad-info--index))
                  (list (cons title contents))))
    (let ((limit (max 1 monad-info-history-limit)))
      (when (> (length monad-info--entries) limit)
        (setq monad-info--entries
              (last monad-info--entries limit))))
    (setq monad-info--index (1- (length monad-info--entries))))
  (nth monad-info--index monad-info--entries))

(defun monad-info--view-buffer ()
  "Return or create the information buffer owned by the current source."
  (unless (buffer-live-p monad-info--buffer)
    (let ((source (current-buffer)))
      (setq monad-info--buffer
            (generate-new-buffer (format "*Monad Info: %s*" (buffer-name))))
      (with-current-buffer monad-info--buffer
        (monad-info-view-mode)
        (setq-local monad-info--source source))))
  monad-info--buffer)

;;; Rendering and Window Lifecycle

(defun monad-info--render ()
  "Render the selected entry in the current source's information view."
  (let* ((entry (nth monad-info--index monad-info--entries))
         (buffer (monad-info--view-buffer))
         (source (current-buffer))
         (position (1+ monad-info--index))
         (count (length monad-info--entries)))
    (with-current-buffer buffer
      (let ((inhibit-read-only t))
        (erase-buffer)
        (insert (propertize (car entry) 'face 'bold)
                (propertize (format "   [%d/%d]\n" position count)
                            'face 'shadow)
                (propertize (make-string (length (car entry)) ?─)
                            'face 'shadow)
                "\n\n")
        (let ((start (point)))
          (insert (cdr entry))
          (monad-info--link-locations start (point-max)))
        (goto-char (point-min))
        (setq-local monad-info--source source)))
    (save-selected-window
      (let ((split-width-threshold nil)
            (window (display-buffer buffer
                                    '(display-buffer-reuse-window
                                      display-buffer-below-selected
                                      (inhibit-same-window . t)))))
        (when (and (window-live-p window)
                   (not (eq window (selected-window))))
          (fit-window-to-buffer window
                                (max 4 (floor (* (frame-height)
                                                 (max 0.1 (min 0.9
                                                               monad-info-window-max-height)))))))))
    buffer))

(defun monad-info-show (title contents &optional append)
  "Display compiler CONTENTS under TITLE and add them to history.

With APPEND, extend the selected entry instead of creating a new one.
This is the optional renderer for `monad-interaction-show-info'."
  (unless (derived-mode-p 'monad-mode)
    (user-error "Monad information requires a Monad source buffer"))
  (monad-info--record title contents append)
  (monad-info--render))

(defun monad-info-copy ()
  "Copy the current information entry's contents to the kill ring."
  (interactive)
  (unless (and (derived-mode-p 'monad-info-view-mode)
               (buffer-live-p monad-info--source))
    (user-error "Not in an active Monad information view"))
  (let* ((source monad-info--source)
         (contents (with-current-buffer source
                     (cdr (nth monad-info--index monad-info--entries)))))
    (kill-new contents)
    (message "Copied Monad information")))

(defun monad-info--step (step)
  "Advance STEP history entries, preserving selection on errors."
  (unless (and (derived-mode-p 'monad-info-view-mode)
               (buffer-live-p monad-info--source))
    (user-error "Not in an active Monad information view"))
  (with-current-buffer monad-info--source
    (let ((next (+ monad-info--index step)))
      (unless (<= 0 next (1- (length monad-info--entries)))
        (user-error "No more Monad information history"))
      (setq monad-info--index next)
      (monad-info--render))))

(defun monad-info-previous ()
  "Show the previous entry in this Monad information view."
  (interactive)
  (monad-info--step -1))

(defun monad-info-next ()
  "Show the next entry in this Monad information view."
  (interactive)
  (monad-info--step 1))

(defun monad-info-clear ()
  "Clear source-local information history and release its view buffer."
  (interactive)
  (if (derived-mode-p 'monad-info-view-mode)
      (if (buffer-live-p monad-info--source)
          (with-current-buffer monad-info--source
            (monad-info-clear))
        (kill-buffer (current-buffer)))
    (setq monad-info--entries nil
          monad-info--index -1)
    (when (buffer-live-p monad-info--buffer)
      (kill-buffer monad-info--buffer))
    (setq monad-info--buffer nil)))

;;; Opt-in Source Integration

(defun monad-info--source-mode-changing ()
  "Release owned views before the source changes major modes."
  (when monad-info--installed
    (monad-info-mode -1)))

;;;###autoload
(define-minor-mode monad-info-mode
  "Present compiler output using a navigable Agda-style information view.

This mode preserves the original `monad-interaction-show-info' behavior
when disabled and does not install advice or alter the global keymap."
  :lighter " Info"
  (if monad-info-mode
      (if (not (derived-mode-p 'monad-mode))
          (progn
            (setq monad-info-mode nil)
            (user-error "Monad information requires monad-mode"))
        (unless monad-info--installed
          (setq monad-info--prior-presenter-local-p
                (local-variable-p 'monad-interaction-info-render-function)
                monad-info--prior-presenter
                monad-interaction-info-render-function)
          (setq-local monad-interaction-info-render-function #'monad-info-show)
          (add-hook 'kill-buffer-hook #'monad-info-clear nil t)
          (add-hook 'change-major-mode-hook
                    #'monad-info--source-mode-changing nil t)
          (setq monad-info--installed t)))
    (when monad-info--installed
      (when (eq monad-interaction-info-render-function #'monad-info-show)
        (if monad-info--prior-presenter-local-p
            (setq-local monad-interaction-info-render-function
                        monad-info--prior-presenter)
          (kill-local-variable 'monad-interaction-info-render-function)))
      (remove-hook 'kill-buffer-hook #'monad-info-clear t)
      (remove-hook 'change-major-mode-hook
                   #'monad-info--source-mode-changing t)
      (monad-info-clear)
      (setq monad-info--installed nil))))

;;; Package Registration

(provide 'monad-info)
;;; monad-info.el ends here
