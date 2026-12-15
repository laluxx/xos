;;; monad-source-edits.el --- Validated source transactions for Monad -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Editor-side counterpart of Agda's give/refine/case-split replacement
;; machinery.  A compiler adapter may propose edits, but never gets to
;; replace stale or unexpected source.  Every batch is checked in full before
;; one atomic, undoable change group is entered.  No network/process or
;; syntax-specific parsing is performed in this module.
;;
;; A source edit is a plist (:start POS :end POS :expected STRING :text STRING).
;; Positions use Emacs character offsets in the *current restriction*.
;; :expected is mandatory, including for insertions (the empty string).
;; Two edits may touch at their boundaries, but may not overlap or share a
;; starting position.  Apply from right to left to preserve original offsets.

;;; Code:

(require 'cl-lib)

;;; Validation

(defun monad-source-edits--valid-entry-p (edit)
  "Return non-nil if EDIT has the complete source-edit shape."
  (and (listp edit)
       (cl-every (lambda (key) (plist-member edit key))
                 '(:start :end :expected :text))
       (integerp (plist-get edit :start))
       (integerp (plist-get edit :end))
       (stringp (plist-get edit :expected))
       (stringp (plist-get edit :text))))

(defun monad-source-edits-validate (edits revision)
  "Validate EDITS against buffer REVISION and return descending edits.

Signal `user-error' without modifying text if a request is stale, ranges
are malformed, expected substrings disagree, or intervals overlap.
EDITS must be a list of complete source-edit plists."
  (unless (and (integerp revision)
               (= revision (buffer-chars-modified-tick)))
    (user-error "Monad source changed since the compiler request"))
  (unless (and (listp edits) edits
               (cl-every #'monad-source-edits--valid-entry-p edits))
    (user-error "Monad source edit batch is empty or malformed"))
  (let ((sorted (sort (copy-sequence edits)
                      (lambda (left right)
                        (< (plist-get left :start)
                           (plist-get right :start)))))
        previous-start
        previous-end)
    (dolist (edit sorted)
      (let ((start (plist-get edit :start))
            (end (plist-get edit :end))
            (expected (plist-get edit :expected)))
        (unless (and (<= (point-min) start end (point-max))
                     (= (length expected) (- end start)))
          (user-error "Monad source edit outside permitted range"))
        (when (and previous-end
                   (or (< start previous-end)
                       (= start previous-start)))
          (user-error "Overlapping Monad source edits"))
        (unless (string= expected (buffer-substring-no-properties start end))
          (user-error "Monad compiler edit does not match source"))
        (setq previous-start start
              previous-end end)))
    (nreverse sorted)))

;;; Atomic Application

(defun monad-source-edits-apply (edits revision)
  "Apply EDITS as one undoable change after validating REVISION.

The return value is the number of applied edits.  The source buffer's
point and restriction are preserved.  Read-only buffers remain read-only;
no `inhibit-read-only' override is used.  Buffer contents are rolled
back if any edit signals an error."
  (let ((descending (monad-source-edits-validate edits revision)))
    (atomic-change-group
      (save-excursion
        (dolist (edit descending)
          (goto-char (plist-get edit :start))
          (delete-region (plist-get edit :start) (plist-get edit :end))
          (insert (plist-get edit :text)))))
    (length descending)))

;;; Package Registration

(provide 'monad-source-edits)
;;; monad-source-edits.el ends here
