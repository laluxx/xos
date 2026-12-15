;;; monad-goal-overview.el --- Source goal overview for Monad -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Agda2-style editor overview of already known source goals.  The table is
;; derived from `monad-goals' overlays, not a substitute for compiler-reported
;; goals or a claim that any type-checking occurred.  No key is installed in
;; `monad-mode-map'; use the opt-in `monad-goals-mode' or invoke M-x directly.
;; The overview owns no source data.  Refreshing reads current overlay ranges,
;; so it follows buffer edits and gracefully handles deleted goals.

;;; Code:

(require 'tabulated-list)
(require 'subr-x)
(require 'monad-goals)

;;; Source Ownership

(defvar-local monad-goal-overview--source nil
  "Source buffer from which this overview was opened.")

(defvar-local monad-goal-overview--view nil
  "Overview buffer associated with this source, if still live.")

;;; Rows and Navigation

(defun monad-goal-overview--preview (overlay)
  "Return the source line holding OVERLAY without text properties."
  (save-excursion
    (goto-char (overlay-start overlay))
    (let ((text (buffer-substring-no-properties
                 (line-beginning-position) (line-end-position))))
      (truncate-string-to-width (string-trim text) 120 nil nil "…"))))

(defun monad-goal-overview--entries (source)
  "Return sorted table entries for live goals in SOURCE."
  (when (buffer-live-p source)
    (with-current-buffer source
      (mapcar (lambda (overlay)
                (let ((start (overlay-start overlay)))
                  (list overlay
                        (vector
                         (format "%s" (overlay-get overlay 'monad-goals-id))
                         (number-to-string (line-number-at-pos start))
                         (monad-goal-overview--preview overlay)))))
              (monad-goals--live)))))

(defun monad-goal-overview-refresh ()
  "Rebuild the table from the source's current overlays."
  (interactive)
  (unless (derived-mode-p 'monad-goal-overview-mode)
    (user-error "Not a Monad goal overview"))
  (setq tabulated-list-entries
        (monad-goal-overview--entries monad-goal-overview--source))
  (tabulated-list-print t))

(defun monad-goal-overview-visit ()
  "Jump to the source range represented by the current table row."
  (interactive)
  (let ((overlay (tabulated-list-get-id)))
    (unless (and (overlayp overlay)
                 (overlay-buffer overlay)
                 (buffer-live-p monad-goal-overview--source)
                 (eq (overlay-buffer overlay) monad-goal-overview--source))
      (user-error "Goal is no longer available; press g to refresh"))
    (let ((source monad-goal-overview--source)
          (start (overlay-start overlay)))
      (pop-to-buffer source)
      (goto-char start))))

;;; Presentation

(define-derived-mode monad-goal-overview-mode tabulated-list-mode "Monad Goals"
  "Major mode for reviewing source goals without assuming compiler results."
  (setq tabulated-list-format
        [ ("Goal" 20 t) ("Line" 8 t) ("Source" 65 t) ])
  (setq tabulated-list-padding 2)
  (setq tabulated-list-sort-key nil)
  (tabulated-list-init-header))

(define-key monad-goal-overview-mode-map (kbd "RET") #'monad-goal-overview-visit)
(define-key monad-goal-overview-mode-map (kbd "g") #'monad-goal-overview-refresh)

;;;###autoload
(defun monad-goal-overview-show ()
  "Display currently known goals from this Monad source buffer.

Only overlays already registered by `monad-goals-add' are displayed.
This is an editor view, not the compiler's goal or constraint command."
  (interactive)
  (unless (derived-mode-p 'monad-mode)
    (user-error "Goal overview requires a Monad source buffer"))
  (let* ((source (current-buffer))
         (view (if (buffer-live-p monad-goal-overview--view)
                   monad-goal-overview--view
                 (generate-new-buffer
                  (format "*Monad Goals: %s*" (buffer-name source))))))
    (setq-local monad-goal-overview--view view)
    (with-current-buffer view
      (unless (derived-mode-p 'monad-goal-overview-mode)
        (monad-goal-overview-mode))
      (setq-local monad-goal-overview--source source)
      (monad-goal-overview-refresh))
    (display-buffer view)
    view))

(provide 'monad-goal-overview)
;;; monad-goal-overview.el ends here
