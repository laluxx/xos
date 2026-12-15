;;; witness-org.el --- Witness links -*- lexical-binding: t; -*-

;; Copyright (C) 2026 witness contributors

;; Author: witness contributors
;; Keywords: convenience, files, hypermedia, outlines

;; This file is not part of GNU Emacs.

;; This program is free software: you can redistribute it and/or modify
;; it under the terms of the GNU General Public License as published by
;; the Free Software Foundation, either version 3 of the License, or
;; (at your option) any later version.

;; This program is distributed in the hope that it will be useful,
;; but WITHOUT ANY WARRANTY; without even the implied warranty of
;; MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
;; GNU General Public License for more details.

;; You should have received a copy of the GNU General Public License
;; along with this program.  If not, see <https://www.gnu.org/licenses/>.

;;; Commentary:

;; Defines the Org link type `witness:'.  Links have the form
;;
;;   [[witness:../src/codegen.c::purity-check][purity check]]
;;
;; The file path is resolved relative to the Org file containing the link.
;; The witness name is stable; no line or column is encoded in the link.

;;; Code:

(require 'witness-core)
(require 'ol)

(defun witness-org--split-path (path)
  "Split witness link PATH into (FILE . NAME)."
  (if (string-match "\\`\\(.*\\)::\\([^:]+\\)\\'" path)
      (let ((file (match-string 1 path))
            (name (match-string 2 path)))
        (unless (and (not (string-empty-p file))
                     (witness--valid-name-p name))
          (user-error "Malformed witness link `%s'" path))
        (cons file name))
    (user-error "Witness links must have the form FILE::NAME")))

(defun witness-org--base-directory ()
  "Return the directory against which a witness link should resolve."
  (if buffer-file-name
      (file-name-directory (expand-file-name buffer-file-name))
    default-directory))

(defun witness-org-follow (path argument)
  "Follow witness link PATH.

PATH has the form FILE::NAME.  FILE is resolved relative to the Org buffer
containing the link.  ARGUMENT allows deliberate inspection of a stale
witness's historical fallback position."
  (let* ((parts (witness-org--split-path path))
         (base (witness-org--base-directory))
         (file (expand-file-name (car parts) base))
         (name (cdr parts)))
    (find-file file)
    (unless witness-mode
      (witness-mode 1))
    (unless (witness-marker name)
      (user-error "No witness `%s' exists for %s" name file))
    (witness-jump name argument)
    (when (get-buffer-window (current-buffer) t)
      (recenter))))

(defun witness-org--witnesses-at-point ()
  "Return witness names whose live markers are exactly at point."
  (let ((position (point)) names)
    (dolist (name (witness-names))
      (when-let* ((marker (witness-marker name)))
        (when-let* ((marker-position (marker-position marker)))
          (when (= marker-position position)
            (push name names)))))
    (nreverse names)))

(defun witness-org--link-for (file name &optional base-directory)
  "Return an Org witness link target for FILE and NAME.

When BASE-DIRECTORY is non-nil, use a relative file path from it."
  (let ((path (if base-directory
                  (file-relative-name (expand-file-name file)
                                      base-directory)
                (expand-file-name file))))
    (concat "witness:" path "::" name)))

(defun witness-org-store-link (&optional interactive)
  "Store a witness link when point is already on a live witness.

When INTERACTIVE is non-nil and several witnesses occupy point, prompt for
which one to store.  Return the stored link, or nil when this buffer is not a
Witness target."
  (when (and buffer-file-name witness-mode)
    (let ((names (witness-org--witnesses-at-point)))
      (when names
        (let* ((name (if (and interactive (> (length names) 1))
                         (completing-read "Witness at point: " names nil t)
                       (car names)))
               (link (witness-org--link-for buffer-file-name name)))
          (org-link-store-props
           :type "witness"
           :link link
           :description name)
          link)))))

;;;###autoload
(defun witness-org-store-new (name)
  "Create witness NAME at point and store an Org link to it."
  (interactive
   (list (read-string "Witness name: " (thing-at-point 'symbol t))))
  (witness-set name)
  (let ((link (witness-org--link-for buffer-file-name name)))
    (org-link-store-props
     :type "witness"
     :link link
     :description name)
    (unless (member (list link name) org-stored-links)
      (push (list link name) org-stored-links))
    (when (called-interactively-p 'interactive)
      (message "Stored: %s" name))
    link))

(defun witness-org-complete-link ()
  "Complete and return a `witness:' Org link."
  (let* ((base (witness-org--base-directory))
         (file (read-file-name "Witness file: " base nil t))
         (records (witness-read-records-for-file file))
         (names (sort (delq nil (mapcar (lambda (record)
                                         (plist-get record :name))
                                       records))
                      #'string-lessp)))
    (unless names
      (user-error "No witnesses recorded for %s" file))
    (let ((name (completing-read "Witness: " names nil t)))
      (witness-org--link-for file name base))))

(defun witness-org-export (path description backend _info)
  "Export witness PATH with DESCRIPTION for BACKEND.

Dynamic witness resolution is an Emacs feature and cannot be represented in
static output.  Exports therefore preserve the human description, falling
back to PATH when no description exists.  _INFO is accepted for Org's export
API."
  (ignore backend)
  (or description path))

(org-link-set-parameters
 "witness"
 :follow #'witness-org-follow
 :store #'witness-org-store-link
 :complete #'witness-org-complete-link
 :export #'witness-org-export)

(provide 'witness-org)
;;; witness-org.el ends here
