;;; witness-consult.el --- Consult UI for Witness -*- lexical-binding: t; -*-

;; Copyright (C) 2026 witness contributors

;; Author: witness contributors
;; Keywords: convenience, files, tools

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

;; Rich minibuffer navigation for Witness.  When Consult is available,
;; `witness-jump' uses `consult--read' and therefore composes naturally
;; with Vertico or any other standard completing-read frontend.  Moving among
;; candidates previews the corresponding live marker in the source window.
;; Candidate names are colorized by global availability state and annotated with
;; line, column, state, and source context.
;;
;; Consult is deliberately optional.  The core package remains usable with
;; plain `completing-read', while `witness-jump-interface' can require
;; Consult explicitly when desired.

;;; Code:

(require 'cl-lib)
(require 'subr-x)
(require 'witness-core)
(require 'witness-index)

(declare-function consult--read "consult" (table &rest options))
(defvar consult--completion-refresh-hook)

(defface witness-live-face
  '((t :inherit success :weight semi-bold))
  "Face for live witnesses."
  :group 'witness)

(defface witness-exact-face
  '((t :inherit font-lock-keyword-face :weight semi-bold))
  "Face for witnesses restored against an identical file."
  :group 'witness)

(defface witness-verified-face
  '((t :inherit success))
  "Face for witnesses verified after an external file change."
  :group 'witness)

(defface witness-relocated-face
  '((t :inherit warning :weight semi-bold))
  "Face for contextually relocated witnesses."
  :group 'witness)

(defface witness-cached-face
  '((t :inherit font-lock-constant-face))
  "Face for witnesses known from the persistent global index."
  :group 'witness)

(defface witness-stale-face
  '((t :inherit error :weight bold))
  "Face for ambiguous or unresolved witnesses."
  :group 'witness)

(defface witness-file-face
  '((t :inherit shadow))
  "Face for source-file paths in witness candidates."
  :group 'witness)

(defface witness-position-face
  '((t :inherit shadow))
  "Face for line and column annotations."
  :group 'witness)

(defface witness-context-face
  '((t :inherit shadow :slant italic))
  "Face for source context shown beside witness candidates."
  :group 'witness)

(defface witness-preview-line-face
  '((t :inherit highlight :extend t))
  "Face used to highlight the witness line during Consult preview."
  :group 'witness)

(defcustom witness-jump-completion-styles '(flex basic)
  "Completion styles used for witness selection.

The default provides fuzzy subsequence matching via Emacs's built-in `flex'
style while retaining `basic' as a conservative fallback.  Set this to nil to
inherit `completion-styles' and `completion-category-overrides' unchanged; for
example Orderless users may prefer to do that."
  :type '(choice (const :tag "Inherit user completion styles" nil)
                 (repeat :tag "Completion styles" symbol))
  :group 'witness)

(defcustom witness-jump-preview-key 'any
  "Consult preview key specification for `witness-jump'.

The default `any' previews immediately whenever the selected candidate changes,
which makes moving through a Vertico list navigate the source buffer live.
Set this to nil to disable preview, or to another Consult preview-key value for
manual or debounced preview."
  :type 'sexp
  :group 'witness)

(defcustom witness-jump-context-width 72
  "Maximum width of source context displayed beside a witness candidate."
  :type '(integer :tag "Columns")
  :group 'witness)

(defcustom witness-jump-name-column-max-width 48
  "Maximum display width of the witness-name column.

The actual width is computed from the current candidate set and capped here.
Longer names are truncated only for display; completion still searches the
complete witness name."
  :type '(integer :tag "Columns")
  :group 'witness)

(defcustom witness-jump-file-column-max-width 72
  "Maximum display width of the source-file column.

The actual width is computed from the current candidate set and capped here.
Long paths are left-truncated so the filename and nearest directories remain
visible.  Completion still searches the complete path."
  :type '(integer :tag "Columns")
  :group 'witness)

(defvar witness-jump-history nil
  "Minibuffer history for witness navigation.")


(defun witness-consult--column-width (strings maximum &optional minimum)
  "Return a display width for STRINGS capped at MAXIMUM.

MINIMUM defaults to one column.  Widths use `string-width', so the resulting
layout stays aligned with non-ASCII witness names and paths as well."
  (min maximum
       (max (or minimum 1)
            (if strings
                (apply #'max (mapcar #'string-width strings))
              0))))

(defun witness-consult--truncate-left (string width)
  "Return STRING fitted to WIDTH columns, preserving its right-hand end."
  (let ((width (max 1 width)))
    (if (<= (string-width string) width)
        string
      (let* ((ellipsis "…")
             (body-width (max 0 (- width (string-width ellipsis))))
             (total (string-width string))
             (start (max 0 (- total body-width))))
        (concat ellipsis
                (truncate-string-to-width string total start nil nil))))))

(defun witness-consult--fit-cell (string width &optional right truncate-left)
  "Fit STRING into exactly WIDTH display columns.

RIGHT means pad on the left instead of the right.  TRUNCATE-LEFT means preserve
the end of an overlong string, which is useful for filesystem paths."
  (let* ((width (max 1 width))
         (fitted
          (if truncate-left
              (witness-consult--truncate-left string width)
            (truncate-string-to-width string width nil nil "…")))
         (padding (make-string (max 0 (- width (string-width fitted))) ?\s)))
    (if right
        (concat padding fitted)
      (concat fitted padding))))

(defun witness-consult--align-spec (column)
  "Return a display specification aligned to completion COLUMN."
  `(space :align-to (+ left ,column)))

(defun witness-consult--align-to (column)
  "Return a display-space which advances to absolute completion COLUMN."
  (propertize " " 'display (witness-consult--align-spec column)))

(defun witness-consult--position-string (line column)
  "Return an unpadded LINE:COLUMN display string."
  (if line
      (format "%d:%d" line (or column 0))
    "-:-"))

(defun witness-consult--state-string (status)
  "Return the glyph and STATUS text used by the state column."
  (format "%s %s" (witness-consult--status-glyph status) status))

(defun witness-consult--status-face (status)
  "Return the presentation face corresponding to STATUS."
  (pcase status
    ('live 'witness-live-face)
    ('exact 'witness-exact-face)
    ('verified 'witness-verified-face)
    ('relocated 'witness-relocated-face)
    ('cached 'witness-cached-face)
    ('stale 'witness-stale-face)
    (_ 'default)))

(defun witness-consult--status-glyph (status)
  "Return a compact glyph corresponding to STATUS."
  (pcase status
    ('live "●")
    ('exact "◆")
    ('verified "✓")
    ('relocated "↪")
    ('cached "◇")
    ('stale "!")
    (_ "·")))

(defun witness-consult--entry-line-data (entry)
  "Return (LINE COLUMN CONTEXT) describing ENTRY's live marker."
  (let ((marker (witness--entry-marker entry)))
    (when (and (markerp marker) (marker-position marker)
               (buffer-live-p (marker-buffer marker)))
      (with-current-buffer (marker-buffer marker)
        (save-restriction
          (widen)
          (save-excursion
            (goto-char marker)
            (let* ((line (line-number-at-pos nil t))
                   (column (current-column))
                   (context (string-trim
                             (buffer-substring-no-properties
                              (line-beginning-position)
                              (line-end-position)))))
              (list line column
                    (truncate-string-to-width
                     context witness-jump-context-width nil nil "…")))))))))

(defun witness-consult--candidates ()
  "Return propertized local candidates with table-column metadata."
  (let* ((entries (witness--entry-list))
         (rows
          (mapcar
           (lambda (entry)
             (let* ((data (or (witness-consult--entry-line-data entry)
                              '(nil nil "<detached>")))
                    (status (witness--entry-status entry)))
               (list :entry entry
                     :name (witness--entry-name entry)
                     :status status
                     :line (nth 0 data)
                     :column (nth 1 data)
                     :context (nth 2 data))))
           entries))
         (name-width
          (witness-consult--column-width
           (mapcar (lambda (row) (plist-get row :name)) rows)
           witness-jump-name-column-max-width))
         (position-width
          (witness-consult--column-width
           (mapcar (lambda (row)
                     (witness-consult--position-string
                      (plist-get row :line) (plist-get row :column)))
                   rows)
           32 3))
         (state-width
          (witness-consult--column-width
           (mapcar (lambda (row)
                     (witness-consult--state-string
                      (plist-get row :status)))
                   rows)
           32 3))
         ;; Leave room for Vertico's own selection prefix before the first
         ;; absolute annotation column.  Subsequent columns use fixed starts.
         (position-start (+ name-width 4))
         (state-start (+ position-start position-width 2))
         (context-start (+ state-start state-width 2))
         (layout (list :name-width name-width
                       :position-width position-width
                       :state-width state-width
                       :position-start position-start
                       :state-start state-start
                       :context-start context-start)))
    (mapcar
     (lambda (row)
       (let* ((entry (plist-get row :entry))
              (status (plist-get row :status))
              (name (plist-get row :name))
              (candidate (copy-sequence name))
              (shown-name
               (propertize
                (truncate-string-to-width name name-width nil nil "…")
                'face (witness-consult--status-face status))))
         (add-text-properties
          0 (length candidate)
          `(witness-entry ,entry
            witness-layout ,layout
            display ,shown-name)
          candidate)
         candidate))
     rows)))

(defun witness-consult--lookup (selected candidates &rest _)
  "Resolve SELECTED back to its live entry in CANDIDATES."
  (when-let* ((candidate
               (cl-find selected candidates :test #'string=)))
    (get-text-property 0 'witness-entry candidate)))

(defun witness-consult--annotation (candidates selected)
  "Return an absolutely aligned table annotation for SELECTED."
  (when-let* ((candidate (cl-find selected candidates :test #'string=))
              (entry (get-text-property 0 'witness-entry candidate))
              (layout (get-text-property 0 'witness-layout candidate))
              (status (witness--entry-status entry)))
    (pcase-let ((`(,line ,column ,context)
                 (or (witness-consult--entry-line-data entry)
                     '(nil nil "<detached>"))))
      (let* ((face (witness-consult--status-face status))
             (position-string
              (witness-consult--position-string line column))
             (position
              (propertize position-string 'face 'witness-position-face))
             (state
              (propertize (witness-consult--state-string status)
                          'face face))
             (source
              (propertize
               (truncate-string-to-width
                (or context "") witness-jump-context-width nil nil "…")
               'face 'witness-context-face))
             (position-column
              (+ (plist-get layout :position-start)
                 (- (plist-get layout :position-width)
                    (string-width position-string)))))
        (concat
         (witness-consult--align-to position-column)
         position
         (witness-consult--align-to (plist-get layout :state-start))
         state
         (if (string-empty-p source)
             ""
           (concat
            (witness-consult--align-to (plist-get layout :context-start))
            source)))))))

(defun witness-consult--source-window (source-buffer)
  "Return the best live window displaying SOURCE-BUFFER."
  (let ((origin (minibuffer-selected-window)))
    (cond
     ((and (window-live-p origin)
           (eq (window-buffer origin) source-buffer))
      origin)
     ((get-buffer-window source-buffer t)))))

(defun witness-consult--preview-state (source-buffer allow-stale)
  "Construct Consult preview state for SOURCE-BUFFER.

ALLOW-STALE controls whether stale fallback positions are previewed."
  (let ((origin (with-current-buffer source-buffer (point-marker)))
        overlay)
    (lambda (action entry)
      (pcase action
        ('preview
         (when (overlayp overlay)
             (delete-overlay overlay)
             (setq overlay nil))
           (when (and entry
                      (or allow-stale
                          (not (eq (witness--entry-status entry) 'stale))))
             (let ((marker (witness--entry-marker entry)))
               (when (and (markerp marker)
                          (marker-position marker)
                          (eq (marker-buffer marker) source-buffer))
                 (when-let* ((window
                              (witness-consult--source-window source-buffer)))
                   (with-selected-window window
                     (with-current-buffer source-buffer
                       (save-restriction
                         (widen)
                         (goto-char marker)
                         (setq overlay
                               (make-overlay (line-beginning-position)
                                             (min (point-max)
                                                  (1+ (line-end-position)))
                                             source-buffer nil t))
                         (overlay-put overlay 'face
                                      'witness-preview-line-face)
                         (recenter)))))))))
        ((or 'return 'exit)
         (when (overlayp overlay)
           (delete-overlay overlay)
           (setq overlay nil))
         (when (and (markerp origin) (marker-position origin)
                    (buffer-live-p (marker-buffer origin)))
           (with-current-buffer (marker-buffer origin)
             (goto-char origin)))
         (set-marker origin nil))))))

(defun witness-consult--completion-overrides ()
  "Return completion category overrides for witness fuzzy matching."
  (if (null witness-jump-completion-styles)
      completion-category-overrides
    (cons `(witness
            (styles ,@witness-jump-completion-styles))
          (assq-delete-all 'witness
                           (copy-tree completion-category-overrides)))))

(defun witness-consult-available-p ()
  "Return non-nil when Consult can be loaded."
  (or (featurep 'consult)
      (locate-library "consult")))

(defun witness-consult-read (&optional prompt allow-stale)
  "Read a witness name through Consult and return it.

PROMPT defaults to \"Witness: \".  ALLOW-STALE controls previewing of stale
historical fallback positions.  The final stale-witness safety check remains
in `witness-jump'."
  (unless (require 'consult nil t)
    (user-error
     "Consult is not installed; customize `witness-jump-interface' or install Consult"))
  (let* ((source-buffer (current-buffer))
         (candidates (witness-consult--candidates)))
    (unless candidates
      (user-error "No witnesses in %s" (buffer-name source-buffer)))
    (let ((completion-category-overrides
           (witness-consult--completion-overrides)))
      (let ((entry
             (consult--read
              candidates
              :prompt (or prompt "Witness: ")
              :require-match t
              :category 'witness
              :history 'witness-jump-history
              :add-history (thing-at-point 'symbol t)
              :lookup #'witness-consult--lookup
              :annotate (lambda (candidate)
                          (witness-consult--annotation
                           candidates candidate))
              :state (witness-consult--preview-state
                      source-buffer allow-stale)
              :preview-key witness-jump-preview-key
              :command 'witness-jump)))
        (unless entry
          (user-error "No witness selected"))
        (witness--entry-name entry)))))


(defun witness-consult--refresh-completion-ui ()
  "Ask Consult/completion frontends to redisplay current candidates.

Run refresh hooks in the active minibuffer, where completion frontends keep
their buffer-local redisplay state."
  (when (boundp 'consult--completion-refresh-hook)
    (if-let* ((window (active-minibuffer-window))
              (buffer (window-buffer window)))
        (with-current-buffer buffer
          (run-hooks 'consult--completion-refresh-hook))
      (run-hooks 'consult--completion-refresh-hook))))

(defun witness-consult--replace-global-candidate-record
    (candidates old-record new-record)
  "Replace OLD-RECORD with NEW-RECORD in CANDIDATES in place.

This keeps an active Consult/Vertico session coherent when previewing a cached
file opens it and therefore changes the witness from `cached' to `live'."
  (when-let* ((candidate
               (cl-find-if
                (lambda (item)
                  (eq (get-text-property 0 'witness-index-record item)
                      old-record))
                candidates)))
    (let* ((layout (get-text-property 0 'witness-layout candidate))
           (name (witness-index-record-name new-record))
           (name-width (plist-get layout :name-width))
           (separator-start (length name)))
      (put-text-property 0 (length candidate)
                         'witness-index-record new-record candidate)
      (when (> separator-start 0)
        (put-text-property
         0 separator-start 'display
         (propertize
          (truncate-string-to-width name name-width nil nil "…")
          'face
          (witness-consult--status-face
           (witness-index-record-status new-record)))
         candidate))
      candidate)))

(defun witness-consult--global-candidates ()
  "Return globally searchable candidates rendered as aligned table rows."
  (let* ((records (witness-index-records))
         (names (mapcar #'witness-index-record-name records))
         (files
          (mapcar (lambda (record)
                    (witness-index--display-file
                     (witness-index-record-file record)))
                  records))
         (positions
          (mapcar (lambda (record)
                    (witness-consult--position-string
                     (witness-index-record-line record)
                     (witness-index-record-column record)))
                  records))
         (states
          (mapcar (lambda (record)
                    (witness-consult--state-string
                     (witness-index-record-status record)))
                  records))
         (name-width
          (witness-consult--column-width
           names witness-jump-name-column-max-width))
         (file-width
          (witness-consult--column-width
           files witness-jump-file-column-max-width))
         (position-width
          (witness-consult--column-width positions 32 3))
         (state-width
          (witness-consult--column-width states 32 3))
         ;; `left' is the completion window's left edge.  Four columns after
         ;; the widest name leaves room for Vertico's selection prefix and a
         ;; visible gutter without baking spaces into the searchable key.
         (file-start (+ name-width 4))
         (position-start (+ file-start file-width 2))
         (state-start (+ position-start position-width 2))
         (context-start (+ state-start state-width 2))
         (layout (list :name-width name-width
                       :file-width file-width
                       :position-width position-width
                       :state-width state-width
                       :file-start file-start
                       :position-start position-start
                       :state-start state-start
                       :context-start context-start)))
    (cl-mapcar
     (lambda (record name file)
       ;; The raw completion key retains the full witness name and absolute
       ;; path for fuzzy matching and uniqueness.  Display properties render
       ;; the compact table without weakening the searchable information.
       (let* ((status (witness-index-record-status record))
              (full-file (witness-index-record-file record))
              (candidate (copy-sequence (concat name " " full-file)))
              (separator-start (length name))
              (file-start-index (1+ separator-start))
              (shown-name
               (propertize
                (truncate-string-to-width name name-width nil nil "…")
                'face (witness-consult--status-face status)))
              (shown-file
               (propertize
                (witness-consult--truncate-left file file-width)
                'face 'witness-file-face)))
         (add-text-properties
          0 (length candidate)
          `(witness-index-record ,record
            witness-layout ,layout)
          candidate)
         (when (> separator-start 0)
           (put-text-property 0 separator-start 'display shown-name candidate))
         (put-text-property separator-start file-start-index
                            'display
                            (witness-consult--align-spec file-start)
                            candidate)
         (when (< file-start-index (length candidate))
           (put-text-property file-start-index (length candidate)
                              'display shown-file candidate))
         candidate))
     records names files)))

(defun witness-consult--global-lookup (selected candidates &rest _)
  "Resolve SELECTED to its global record from CANDIDATES."
  (when-let* ((candidate (cl-find selected candidates :test #'string=)))
    (get-text-property 0 'witness-index-record candidate)))

(defun witness-consult--global-annotation (candidates selected)
  "Return absolutely aligned global witness columns for SELECTED."
  (when-let* ((candidate (cl-find selected candidates :test #'string=))
              (record (get-text-property 0 'witness-index-record candidate))
              (layout (get-text-property 0 'witness-layout candidate))
              (status (witness-index-record-status record)))
    (let* ((face (witness-consult--status-face status))
           (position-string
            (witness-consult--position-string
             (witness-index-record-line record)
             (witness-index-record-column record)))
           (position
            (propertize position-string 'face 'witness-position-face))
           (state
            (propertize (witness-consult--state-string status)
                        'face face))
           (context
            (propertize
             (truncate-string-to-width
              (or (witness-index-record-context record) "")
              witness-jump-context-width nil nil "…")
             'face 'witness-context-face))
           (position-column
            (+ (plist-get layout :position-start)
               (- (plist-get layout :position-width)
                  (string-width position-string)))))
      (concat
       (witness-consult--align-to position-column)
       position
       (witness-consult--align-to (plist-get layout :state-start))
       state
       (if (string-empty-p context)
           ""
         (concat
          (witness-consult--align-to (plist-get layout :context-start))
          context))))))

(defun witness-consult--global-preview-state (candidates allow-stale)
  "Construct global cross-file Consult preview state.

CANDIDATES is the active mutable candidate list.  ALLOW-STALE permits
preview of a witness which reconstructs as stale."
  (let* ((origin-window (minibuffer-selected-window))
         (origin-buffer (and (window-live-p origin-window)
                             (window-buffer origin-window)))
         (origin-point
          (and (buffer-live-p origin-buffer)
               (with-current-buffer origin-buffer (point-marker))))
         (created-buffers nil)
         overlay)
    (lambda (action record)
      (pcase action
        ('preview
         (when (overlayp overlay)
           (delete-overlay overlay)
           (setq overlay nil))
         (when (and record (window-live-p origin-window))
           (let* ((file (witness-index-record-file record))
                  (name (witness-index-record-name record))
                  (existing (find-buffer-visiting file))
                  (buffer
                   (condition-case nil
                       (find-file-noselect file)
                     (file-error nil))))
             (when (buffer-live-p buffer)
               (unless existing
                 (cl-pushnew buffer created-buffers))
               (with-current-buffer buffer
                 (unless witness-mode
                   (witness-mode 1))
                 (let ((marker (witness-marker name))
                       (status (witness-status name)))
                   ;; Previewing a retained closed-file candidate makes the
                   ;; source buffer live.  Promote the candidate immediately
                   ;; so Vertico's state/face reflects reality during the same
                   ;; completion session, not only on the next `witness-jump'.
                   (when-let* ((entry (gethash name witness--entries))
                               (fresh (witness-index--live-record buffer entry)))
                     (witness-consult--replace-global-candidate-record
                      candidates record fresh)
                     (setq record fresh)
                     (witness-consult--refresh-completion-ui))
                   (when (and marker (marker-position marker)
                              (or allow-stale (not (eq status 'stale))))
                     (set-window-buffer origin-window buffer)
                     (with-selected-window origin-window
                       (goto-char marker)
                       (setq overlay
                             (make-overlay
                              (line-beginning-position)
                              (min (point-max) (1+ (line-end-position)))
                              buffer nil t))
                       (overlay-put overlay 'face
                                    'witness-preview-line-face)
                       (recenter)))))))))
        ((or 'return 'exit)
         (when (overlayp overlay)
           (delete-overlay overlay)
           (setq overlay nil))
         (when (and (window-live-p origin-window)
                    (buffer-live-p origin-buffer))
           (set-window-buffer origin-window origin-buffer)
           (when (and (markerp origin-point)
                      (marker-position origin-point))
             (with-selected-window origin-window
               (goto-char origin-point))))
         (dolist (buffer created-buffers)
           (when (and (buffer-live-p buffer)
                      (not (buffer-modified-p buffer)))
             (kill-buffer buffer)))
         (setq created-buffers nil)
         (when (markerp origin-point)
           (set-marker origin-point nil)))))))

(defun witness-consult-read-global (&optional prompt allow-stale)
  "Read a witness from the complete persistent global index with Consult.

PROMPT defaults to \"Witness: \".  ALLOW-STALE controls whether an unresolved
fallback may be previewed.  Vertico, when enabled, renders the completion
frontend; moving its selection previews witnesses across source files."
  (unless (require 'consult nil t)
    (user-error "Consult is not installed"))
  (witness-index-load)
  (let ((candidates (witness-consult--global-candidates)))
    (unless candidates
      (user-error "No witnesses in the global Witness index"))
    (let ((completion-category-overrides
           (witness-consult--completion-overrides)))
      (let ((record
             (consult--read
              candidates
              :prompt (or prompt "Witness: ")
              :require-match t
              :category 'witness
              :history 'witness-jump-history
              :add-history (thing-at-point 'symbol t)
              :lookup #'witness-consult--global-lookup
              :annotate (lambda (candidate)
                          (witness-consult--global-annotation
                           candidates candidate))
              :state (witness-consult--global-preview-state
                      candidates allow-stale)
              :preview-key witness-jump-preview-key
              :command 'witness-jump)))
        (unless record
          (user-error "No witness selected"))
        record))))

(provide 'witness-consult)
;;; witness-consult.el ends here
