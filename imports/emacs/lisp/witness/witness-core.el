;;; witness-core.el --- Durable markers -*- lexical-binding: t; -*-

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

;; `witness-mode' gives file-visiting buffers named, durable Emacs
;; markers.  While a buffer is alive, real markers follow edits exactly.
;; Their final positions and relocation anchors are persisted in a small
;; sidecar file and reconstructed when the file is visited again.
;;
;; The default persistence policy writes when a witness buffer is killed (and
;; at Emacs shutdown), not on every ordinary save.  Kill-time checkpoints may
;; snapshot modified buffer text deliberately; if source edits are discarded,
;; contextual relocation reconciles the witness on the next visit.
;;
;; The sidecar is data, never executable Lisp.  It is read with `read-eval'
;; disabled and written atomically through a nearby temporary file.

;;; Code:

(require 'cl-lib)
(require 'pp)
(require 'subr-x)

(defgroup witness nil
  "Durable file-local markers backed by sidecar data."
  :group 'files
  :prefix "witness-")

(defcustom witness-persist-policy 'kill
  "When live witness positions are written to the sidecar.

`kill' writes a dirty witness set when its buffer is killed and when Emacs
exits.  Kill-time checkpoints may snapshot modified buffer text; reopening
against different on-disk text uses contextual relocation.  This is the
default and avoids metadata churn on ordinary saves.

`save' writes after saving the visited file, but not merely because the
buffer is killed.

`save-and-kill' writes at both lifecycle boundaries.

`manual' writes only when `witness-save' is called."
  :type '(choice (const :tag "On buffer kill / Emacs exit" kill)
                 (const :tag "After saving the file" save)
                 (const :tag "After save and buffer kill"
                        save-and-kill)
                 (const :tag "Only explicitly" manual))
  :group 'witness)

(defcustom witness-protect-kill-checkpoint t
  "Whether kill-time witness checkpoint failures abort buffer killing.

When non-nil, a buffer using the `kill' or `save-and-kill' persistence policy
will not be allowed to disappear if Witness cannot durably checkpoint its
witness state.  This prevents a live marker set from silently vanishing merely
because its source buffer was killed.

Kill-time checkpoints deliberately snapshot the current buffer text even when
that text is modified.  If those source edits are then discarded, reopening
the file uses normal contextual relocation against the on-disk contents."
  :type 'boolean
  :group 'witness)

(defcustom witness-persist-on-mode-disable t
  "Whether disabling `witness-mode' persists dirty clean state.

This does not override a `manual' `witness-persist-policy'."
  :type 'boolean
  :group 'witness)

(defcustom witness-jump-interface 'auto
  "Completion interface used by `witness-jump'.

`auto' uses Consult when the Witness Consult integration and Consult are
available, otherwise it falls back to normal `completing-read'.  `consult'
requires the Consult interface.  `completion' always uses plain
`completing-read'.  Vertico renders either interface automatically when it is
enabled globally."
  :type '(choice (const :tag "Consult when available" auto)
                 (const :tag "Require Consult" consult)
                 (const :tag "Plain completing-read" completion))
  :group 'witness)

(defcustom witness-push-mark-before-jump t
  "Whether `witness-jump' pushes the previous point onto the mark ring."
  :type 'boolean
  :group 'witness)

(defcustom witness-default-insertion-type t
  "Default insertion type for newly created witness markers.

Non-nil means that text inserted exactly at a witness pushes the witness
forward.  This is usually desirable for a witness placed at the beginning
of a syntactic construct: inserting a comment or annotation before that
construct leaves the witness attached to the construct."
  :type 'boolean
  :group 'witness)

(defcustom witness-context-size 96
  "Number of characters of context stored on each side of a witness."
  :type '(integer :tag "Characters")
  :group 'witness)

(defcustom witness-line-fragment-size 240
  "Maximum size of the same-line fragment stored around a witness."
  :type '(integer :tag "Characters")
  :group 'witness)

(defcustom witness-relocation-fragment-size 40
  "Maximum prefix or suffix size used to discover relocation candidates."
  :type '(integer :tag "Characters")
  :group 'witness)

(defcustom witness-relocation-threshold 0.82
  "Minimum contextual score accepted as a relocated witness.

The score is based primarily on matching text immediately before and after
the witness.  Values near 2 mean both sides match very strongly."
  :type 'number
  :group 'witness)

(defcustom witness-relocation-minimum-margin 0.15
  "Minimum score lead required over the second relocation candidate.

This rejects ambiguous relocation after duplicated or heavily rearranged
source code.  A witness is safer when marked `stale' than when attached to an
arbitrary copy of similar text."
  :type 'number
  :group 'witness)

(defcustom witness-max-relocation-candidates 96
  "Maximum candidate positions inspected for one relocated witness."
  :type '(integer :tag "Candidates")
  :group 'witness)

(defun witness-default-sidecar-file (file)
  "Return the default sidecar path for FILE.

For `/path/codegen.c', this returns `/path/.codegen.c.witnesses'."
  (let ((expanded (expand-file-name file)))
    (expand-file-name
     (concat "." (file-name-nondirectory expanded) ".witnesses")
     (file-name-directory expanded))))

(defcustom witness-sidecar-file-function
  #'witness-default-sidecar-file
  "Function used to derive a witness sidecar path from a visited file.

The function receives one absolute file name and must return an absolute
sidecar file name.  Keeping this as a function makes repository-local,
centralized, encrypted, or project-specific storage policies possible
without changing the marker engine."
  :type 'function
  :group 'witness)

(define-error 'witness-error "Witness error")
(define-error 'witness-state-error "Invalid Witness state"
  'witness-error)
(define-error 'witness-conflict "Witness sidecar changed externally"
  'witness-error)

(defconst witness--format-version 1
  "Current on-disk sidecar format version.")

(defconst witness--legacy-format-key
  (intern (concat ":file-" "witness-format"))
  "Private pre-1.1 sidecar format key accepted for one-way migration.

This is deliberately not part of the public API.  New sidecars are always
written with `:witness-format'.")

(defun witness--state-format-version (state)
  "Return the recognized format version encoded by sidecar STATE.

The pre-1.1 key is accepted only so existing durable witnesses survive the
package rename.  Every subsequent write uses the canonical Witness schema."
  (or (plist-get state :witness-format)
      (plist-get state witness--legacy-format-key)))

(defun witness--legacy-state-p (state)
  "Return non-nil when STATE uses the private pre-1.1 sidecar schema.

Legacy state remains readable for one-way migration, but loading it must mark
the buffer persistence state dirty so the next checkpoint rewrites the
sidecar canonically even when every witness position reconstructs exactly."
  (and state
       (null (plist-get state :witness-format))
       (eq (plist-get state witness--legacy-format-key)
           witness--format-version)))

(cl-defstruct (witness--entry
               (:constructor witness--entry-create))
  "One live witness.

NAME is its stable file-local identifier.  MARKER is the live Emacs marker.
CREATED-AT is an informational ISO-8601 timestamp.  STATUS describes how the
position was reconstructed: `exact', `verified', `relocated', `stale', or
`live'."
  name marker created-at status)

(defvar-local witness--entries nil
  "Hash table mapping witness names to `witness--entry' objects.")

(defvar-local witness--dirty nil
  "Non-nil when the in-memory witness state needs persistence.")

(defvar-local witness--schema-migration-needed nil
  "Non-nil when the loaded sidecar must be rewritten in canonical schema.

This is intentionally separate from marker-position dirtiness.  A legacy
sidecar may reconstruct every witness exactly while still requiring a one-way
schema rewrite at the next persistence boundary.")

(defvar-local witness--checkpoint-tick nil
  "Buffer modification tick at the last witness load or persistence.")

(defvar-local witness--loaded-sidecar-fingerprint nil
  "SHA-256 of the sidecar from which this buffer loaded its state.")

(defvar-local witness--loaded-state nil
  "Validated sidecar state used as the baseline for optimistic reconciliation.

This is a private snapshot of the sidecar as it existed when the buffer last
loaded or successfully persisted Witness state.  It enables a true
three-way merge when another Emacs instance updates the same sidecar.")

(defvar-local witness--visited-file nil
  "Visited file name associated with the currently loaded witness state.")

(defvar-local witness--deleted-names nil
  "Witness names explicitly deleted or renamed away in this live buffer.

This is an in-memory tombstone set.  It lets the global index distinguish an
intentional live deletion from the mere absence of a cached witness in an open
buffer.  The list is cleared after an authoritative sidecar load or successful
persistence boundary.")


(defvar witness--live-buffers nil
  "Buffers currently running `witness-mode'.")

(defvar witness-after-persist-hook nil
  "Hook run after a sidecar is successfully written or deleted.

The hook runs in the corresponding source buffer after the sidecar conflict
check and atomic update have completed.  Global indexes and other derived
caches can update themselves here without becoming part of the persistence
engine.")

(defvar witness-before-buffer-detach-hook nil
  "Hook run during buffer kill after checkpointing, before live state detaches.

The source buffer is still live and `witness--entries' still contains the
current marker set.  Global indexes can use this boundary to verify that the
durable sidecar has been retained before the live overlay disappears.")

(defvar witness-after-load-hook nil
  "Hook run after witness state has been reconstructed for a visited file.

The hook runs in the source buffer after all persisted witnesses have become
live Emacs markers.  Derived caches may use it to retain an already durable
sidecar in their own indexes.  The persistence engine itself does not depend
on this hook.")

(defun witness--timestamp ()
  "Return the current UTC timestamp in ISO-8601 form."
  (format-time-string "%Y-%m-%dT%H:%M:%SZ" nil t))

(defun witness--require-file-buffer ()
  "Signal a user error unless the current buffer visits a file."
  (unless buffer-file-name
    (user-error "Witness requires a file-visiting buffer")))

(defun witness-sidecar-file (&optional file)
  "Return the sidecar path for FILE or the current visited file."
  (let ((target (or file buffer-file-name)))
    (unless target
      (user-error "No visited file is associated with this buffer"))
    (funcall witness-sidecar-file-function
             (expand-file-name target))))

(defun witness--buffer-hash ()
  "Return a SHA-256 digest of the entire widened current buffer."
  (save-restriction
    (widen)
    (secure-hash 'sha256 (current-buffer) (point-min) (point-max))))

(defun witness--file-fingerprint (file)
  "Return a SHA-256 digest of FILE's literal bytes, or nil if absent."
  (when (file-readable-p file)
    (with-temp-buffer
      (set-buffer-multibyte nil)
      (insert-file-contents-literally file)
      (secure-hash 'sha256 (current-buffer) (point-min) (point-max)))))

(defun witness--valid-name-p (name)
  "Return non-nil when NAME is a valid witness identifier."
  (and (stringp name)
       (not (string-empty-p name))
       (not (string-match-p "[\n\r]" name))
       (not (string-match-p ":" name))))

(defun witness--check-name (name)
  "Return NAME if valid, otherwise signal a user error."
  (unless (witness--valid-name-p name)
    (user-error
     "Witness names must be non-empty and contain neither newlines nor `:'"))
  name)

(defun witness--ensure-table ()
  "Create the current buffer's witness table when needed."
  (unless (hash-table-p witness--entries)
    (setq witness--entries (make-hash-table :test #'equal))))

(defun witness--text-changed-p ()
  "Return non-nil when source edits may have moved live witnesses."
  (and (integerp witness--checkpoint-tick)
       (hash-table-p witness--entries)
       (> (hash-table-count witness--entries) 0)
       (/= witness--checkpoint-tick (buffer-chars-modified-tick))))

(defun witness--needs-write-p ()
  "Return non-nil when witness state differs from its last checkpoint."
  (or witness--dirty
      witness--schema-migration-needed
      (witness--text-changed-p)))

(defun witness--entry-list ()
  "Return the current witness entries sorted by name."
  (witness--ensure-table)
  (let (entries)
    (maphash (lambda (_name entry) (push entry entries))
             witness--entries)
    (sort entries
          (lambda (a b)
            (string-lessp (witness--entry-name a)
                          (witness--entry-name b))))))

(defun witness-names ()
  "Return all witness names in the current buffer, sorted lexically."
  (mapcar #'witness--entry-name (witness--entry-list)))

(defun witness-marker (name)
  "Return the live marker named NAME in the current buffer, or nil."
  (witness--ensure-table)
  (when-let* ((entry (gethash name witness--entries)))
    (witness--entry-marker entry)))

(defun witness-status (name)
  "Return reconstruction status for witness NAME, or nil if absent."
  (witness--ensure-table)
  (when-let* ((entry (gethash name witness--entries)))
    (witness--entry-status entry)))

(defun witness--read-name-basic (&optional prompt)
  "Read an existing witness name using plain completion.

PROMPT defaults to `\"Witness: \"'."
  (let ((names (witness-names)))
    (unless names
      (user-error "No witnesses in %s" (buffer-name)))
    (completing-read (or prompt "Witness: ") names nil t)))

(defun witness--consult-reader-available-p ()
  "Return non-nil when the optional Consult witness reader is usable."
  (and (or (fboundp 'witness-consult-read)
           (require 'witness-consult nil t))
       (fboundp 'witness-consult-available-p)
       (funcall #'witness-consult-available-p)))

(defun witness--read-name (&optional prompt allow-stale)
  "Read an existing witness name through the configured interface.

PROMPT is the minibuffer prompt.  ALLOW-STALE is forwarded to rich preview
interfaces so they may preview historical stale fallback positions."
  (pcase witness-jump-interface
    ('completion (witness--read-name-basic prompt))
    ('consult
     (unless (witness--consult-reader-available-p)
       (user-error "Consult is required by `witness-jump-interface'"))
     (funcall #'witness-consult-read prompt allow-stale))
    ('auto
     (if (witness--consult-reader-available-p)
         (funcall #'witness-consult-read prompt allow-stale)
       (witness--read-name-basic prompt)))
    (_ (user-error "Unknown Witness jump interface: %S"
                   witness-jump-interface))))

(defun witness--clamp-position (position)
  "Clamp POSITION to the widened current buffer."
  (save-restriction
    (widen)
    (max (point-min) (min (point-max) (or position (point-min))))))

(defun witness--capture-anchor (position)
  "Capture relocation data around POSITION in the current buffer."
  (save-restriction
    (widen)
    (let* ((position (witness--clamp-position position))
           (before-start (max (point-min)
                              (- position witness-context-size)))
           (after-end (min (point-max)
                           (+ position witness-context-size)))
           (line-begin (save-excursion
                         (goto-char position)
                         (line-beginning-position)))
           (line-end (save-excursion
                       (goto-char position)
                       (line-end-position)))
           (half (/ witness-line-fragment-size 2))
           (fragment-begin (max line-begin (- position half)))
           (fragment-end (min line-end
                              (+ fragment-begin
                                 witness-line-fragment-size)))
           (fragment-begin (max line-begin
                                (- fragment-end
                                   witness-line-fragment-size))))
      (list :before (buffer-substring-no-properties before-start position)
            :after (buffer-substring-no-properties position after-end)
            :line-fragment
            (buffer-substring-no-properties fragment-begin fragment-end)
            :line-fragment-offset (- position fragment-begin)
            :line-number (line-number-at-pos position t)
            :column (- position line-begin)))))

(defun witness--entry-record (entry)
  "Return a serializable plist for live ENTRY."
  (let* ((marker (witness--entry-marker entry))
         (position (marker-position marker)))
    (unless position
      (signal 'witness-state-error
              (list (format "Witness `%s' is detached"
                            (witness--entry-name entry)))))
    (append
     (list :name (witness--entry-name entry)
           :position position
           :insertion-type (and (marker-insertion-type marker) t)
           :created-at (witness--entry-created-at entry))
     (witness--capture-anchor position))))

(defun witness--state-data ()
  "Return the complete serializable state for the current buffer."
  (list :witness-format witness--format-version
        :content-sha256 (witness--buffer-hash)
        :saved-at (witness--timestamp)
        :witnesses (mapcar #'witness--entry-record
                           (witness--entry-list))))

(defun witness--validate-record (record)
  "Validate one sidecar witness RECORD and return it."
  (unless (and (listp record)
               (witness--valid-name-p (plist-get record :name))
               (integerp (plist-get record :position))
               (> (plist-get record :position) 0)
               (stringp (or (plist-get record :before) ""))
               (stringp (or (plist-get record :after) ""))
               (stringp (or (plist-get record :line-fragment) ""))
               (integerp (or (plist-get record :line-fragment-offset) 0)))
    (signal 'witness-state-error
            (list "Malformed witness record" record)))
  record)

(defun witness--validate-state (state)
  "Validate sidecar STATE and return it."
  (unless (and (listp state)
               (eq (witness--state-format-version state)
                   witness--format-version)
               (stringp (plist-get state :content-sha256))
               (listp (plist-get state :witnesses)))
    (signal 'witness-state-error
            (list "Unsupported or malformed sidecar" state)))
  (let ((names (make-hash-table :test #'equal)))
    (dolist (record (plist-get state :witnesses))
      (witness--validate-record record)
      (let ((name (plist-get record :name)))
        (when (gethash name names)
          (signal 'witness-state-error
                  (list "Duplicate witness name" name)))
        (puthash name t names))))
  state)

(defun witness--read-state-file (file)
  "Read and validate witness state from FILE.

No Lisp in FILE is evaluated.  Exactly one data object is permitted."
  (cond
   ((not (file-exists-p file)) nil)
   ((not (file-readable-p file))
    (signal 'witness-state-error
            (list "Witness sidecar is not readable" file)))
   (t
    (with-temp-buffer
      (insert-file-contents file)
      (goto-char (point-min))
      (let ((read-eval nil)
            (read-circle nil))
        (let ((state (witness--validate-state (read (current-buffer)))))
          (condition-case nil
              (progn
                (read (current-buffer))
                (signal 'witness-state-error
                        (list "Trailing data in witness sidecar" file)))
            (end-of-file state))))))))

(defun witness-read-records-for-file (file)
  "Return serialized witness records associated with FILE.

If FILE is already visited with `witness-mode' enabled, return records
captured from its live markers.  Otherwise read its sidecar without visiting
FILE."
  (let* ((absolute (expand-file-name file))
         (buffer (find-buffer-visiting absolute)))
    (if (and (buffer-live-p buffer)
             (buffer-local-value 'witness-mode buffer))
        (with-current-buffer buffer
          (mapcar #'witness--entry-record
                  (witness--entry-list)))
      (let ((state (witness--read-state-file
                    (funcall witness-sidecar-file-function absolute))))
        (copy-tree (plist-get state :witnesses))))))

(defun witness--common-prefix-length (a b)
  "Return the number of equal leading characters in strings A and B."
  (let ((limit (min (length a) (length b)))
        (index 0))
    (while (and (< index limit)
                (= (aref a index) (aref b index)))
      (setq index (1+ index)))
    index))

(defun witness--common-suffix-length (a b)
  "Return the number of equal trailing characters in strings A and B."
  (let ((limit (min (length a) (length b)))
        (count 0))
    (while (and (< count limit)
                (= (aref a (- (length a) count 1))
                   (aref b (- (length b) count 1))))
      (setq count (1+ count)))
    count))

(defun witness--ratio (matched total)
  "Return MATCHED divided by TOTAL, or zero when TOTAL is zero."
  (if (zerop total) 0.0 (/ (float matched) total)))

(defun witness--candidate-score (position record)
  "Return a contextual relocation score for POSITION against RECORD."
  (save-restriction
    (widen)
    (let* ((position (witness--clamp-position position))
           (before (or (plist-get record :before) ""))
           (after (or (plist-get record :after) ""))
           (before-length (length before))
           (after-length (length after))
           (current-before
            (buffer-substring-no-properties
             (max (point-min) (- position before-length)) position))
           (current-after
            (buffer-substring-no-properties
             position (min (point-max) (+ position after-length))))
           (before-score
            (witness--ratio
             (witness--common-suffix-length before current-before)
             before-length))
           (after-score
            (witness--ratio
             (witness--common-prefix-length after current-after)
             after-length))
           (expected (witness--clamp-position
                      (plist-get record :position)))
           (distance (/ (float (abs (- position expected)))
                        (max 1 (buffer-size))))
           (distance-penalty (min 0.18 (* 0.18 distance))))
      (- (+ before-score after-score) distance-penalty))))

(defun witness--add-candidate (position candidates)
  "Add POSITION to CANDIDATES when valid and not already present."
  (when (and position
             (< (hash-table-count candidates)
                witness-max-relocation-candidates))
    (puthash (witness--clamp-position position) t candidates)))

(defun witness--search-candidates (needle offset candidates)
  "Find NEEDLE and add match positions plus OFFSET to CANDIDATES."
  (when (and (stringp needle)
             (>= (length needle) 4)
             (< (hash-table-count candidates)
                witness-max-relocation-candidates))
    (save-excursion
      (save-restriction
        (widen)
        (goto-char (point-min))
        (let ((case-fold-search nil))
          (while (and (< (hash-table-count candidates)
                         witness-max-relocation-candidates)
                      (search-forward needle nil t))
            (witness--add-candidate
             (+ (match-beginning 0) offset) candidates)))))))

(defun witness--relocate (record)
  "Return (POSITION . STATUS) for serialized witness RECORD."
  (save-restriction
    (widen)
    (let* ((expected (witness--clamp-position
                      (plist-get record :position)))
           (before (or (plist-get record :before) ""))
           (after (or (plist-get record :after) ""))
           (line-fragment (or (plist-get record :line-fragment) ""))
           (line-offset (or (plist-get record :line-fragment-offset) 0))
           (fragment-size witness-relocation-fragment-size)
           (before-fragment
            (substring before (max 0 (- (length before) fragment-size))))
           (after-fragment
            (substring after 0 (min (length after) fragment-size)))
           (combined (concat before after))
           (candidates (make-hash-table :test #'eql))
           best-position
           (best-score -1.0)
           (second-score -1.0))
      (witness--add-candidate expected candidates)
      (when (and (not (string-empty-p combined))
                 (>= (length combined) 8))
        (witness--search-candidates combined (length before) candidates))
      (witness--search-candidates line-fragment line-offset candidates)
      (witness--search-candidates before-fragment
                                       (length before-fragment)
                                       candidates)
      (witness--search-candidates after-fragment 0 candidates)
      (maphash
       (lambda (candidate _)
         (let ((score (witness--candidate-score candidate record)))
           (cond
            ((> score best-score)
             (setq second-score best-score
                   best-score score
                   best-position candidate))
            ((> score second-score)
             (setq second-score score)))))
       candidates)
      (if (and (>= best-score witness-relocation-threshold)
               (>= (- best-score second-score)
                   witness-relocation-minimum-margin))
          (cons best-position
                (if (= best-position expected) 'verified 'relocated))
        (cons expected 'stale)))))

(defun witness--detach-all ()
  "Detach every live marker in the current buffer and clear the table."
  (when (hash-table-p witness--entries)
    (maphash
     (lambda (_name entry)
       (set-marker (witness--entry-marker entry) nil))
     witness--entries)
    (clrhash witness--entries)))

(defun witness--install-record (record content-unchanged)
  "Install one serialized RECORD.

When CONTENT-UNCHANGED is non-nil, trust its saved absolute position."
  (let* ((name (plist-get record :name))
         (saved-position (plist-get record :position))
         (reconstruction
          (if content-unchanged
              (cons (witness--clamp-position saved-position) 'exact)
            (witness--relocate record)))
         (position (car reconstruction))
         (status (cdr reconstruction))
         (marker (copy-marker position
                              (and (plist-get record :insertion-type) t)))
         (entry
          (witness--entry-create
           :name name
           :marker marker
           :created-at (or (plist-get record :created-at)
                           (witness--timestamp))
           :status status)))
    (puthash name entry witness--entries)
    (when (memq status '(verified relocated))
      (setq witness--dirty t))))

(defun witness--load ()
  "Load the current visited file's witness sidecar into live markers."
  (witness--require-file-buffer)
  (witness--ensure-table)
  (let* ((sidecar (witness-sidecar-file))
         (fingerprint (witness--file-fingerprint sidecar))
         (read-failed nil)
         (state
          (condition-case err
              (witness--read-state-file sidecar)
            (error
             (setq read-failed t)
             (display-warning
              'witness
              (format "Cannot read %s: %s"
                      sidecar (error-message-string err))
              :error)
             nil)))
         (current-hash (and state (witness--buffer-hash)))
         (content-unchanged
          (and state
               (stringp (plist-get state :content-sha256))
               (string= current-hash (plist-get state :content-sha256)))))
    (witness--detach-all)
    ;; A legacy sidecar can reconstruct every marker exactly while still
    ;; requiring a canonical schema rewrite.  Keep schema migration as an
    ;; independent persistence reason so no later marker-status transition can
    ;; accidentally cancel it before the next checkpoint.
    (setq witness--schema-migration-needed (witness--legacy-state-p state)
          witness--dirty witness--schema-migration-needed)
    (dolist (record (plist-get state :witnesses))
      (witness--install-record record content-unchanged))
    (setq witness--loaded-sidecar-fingerprint
          (if read-failed :invalid fingerprint)
          witness--loaded-state (and state (copy-tree state))
          witness--visited-file (expand-file-name buffer-file-name)
          witness--checkpoint-tick (buffer-chars-modified-tick)
          witness--deleted-names nil)
    (run-hooks 'witness-after-load-hook)))

(defun witness--atomic-write (file data)
  "Atomically write Lisp DATA to FILE as non-executable sidecar data."
  (let ((temporary nil)
        (existing-modes (and (file-exists-p file) (file-modes file)))
        (coding-system-for-write 'utf-8-unix)
        (print-length nil)
        (print-level nil)
        (print-circle nil))
    (unwind-protect
        (progn
          (setq temporary (make-nearby-temp-file
                           (concat file ".tmp-") nil ".witnesses"))
          (with-temp-buffer
            (insert ";; Witness state.  Data only; do not load.\n")
            (insert ";; Format version: "
                    (number-to-string witness--format-version) "\n")
            (pp data (current-buffer))
            (write-region (point-min) (point-max) temporary nil 'silent))
          (when existing-modes
            (set-file-modes temporary existing-modes))
          (rename-file temporary file t)
          (setq temporary nil))
      (when (and temporary (file-exists-p temporary))
        (ignore-errors (delete-file temporary))))))

(defun witness--state-record-table (state)
  "Return a hash table mapping witness names to records in STATE."
  (let ((table (make-hash-table :test #'equal)))
    (dolist (record (plist-get state :witnesses))
      (puthash (plist-get record :name) record table))
    table))

(defun witness--record-changed-p (record baseline)
  "Return non-nil when RECORD differs from BASELINE.

Nil is a meaningful value: a witness added or deleted relative to the
baseline counts as a change."
  (not (equal record baseline)))

(defun witness--merge-sidecar-states (baseline ours theirs sidecar)
  "Three-way merge BASELINE, OURS, and THEIRS for SIDECAR.

OURS is generated from the current live markers, THEIRS is the sidecar now on
disk, and BASELINE is the validated state that this buffer originally loaded.

Concurrent updates are merged per witness name when both writers are based on
identical source contents and do not make incompatible changes to the same
witness.  A real overlapping edit signals `witness-conflict' instead of
silently choosing a winner."
  (unless (and (listp theirs)
               (stringp (plist-get theirs :content-sha256))
               (string= (plist-get ours :content-sha256)
                        (plist-get theirs :content-sha256)))
    (signal
     'witness-conflict
     (list
      (format
       "Sidecar %s changed against different source contents; reload/reconcile first"
       sidecar))))
  (let* ((base-table (witness--state-record-table baseline))
         (our-table (witness--state-record-table ours))
         (their-table (witness--state-record-table theirs))
         (names (make-hash-table :test #'equal))
         merged)
    (dolist (table (list base-table our-table their-table))
      (maphash (lambda (name _record) (puthash name t names)) table))
    (maphash
     (lambda (name _present)
       (let* ((base (gethash name base-table))
              (our (gethash name our-table))
              (their (gethash name their-table))
              (our-changed (witness--record-changed-p our base))
              (their-changed (witness--record-changed-p their base))
              chosen)
         (cond
          ((and our-changed their-changed (not (equal our their)))
           (signal
            'witness-conflict
            (list
             (format
              "Witness `%s' was changed concurrently in %s"
              name sidecar))))
          (our-changed (setq chosen our))
          (their-changed (setq chosen their))
          (t (setq chosen (or our their base))))
         (when chosen
           (push chosen merged))))
     names)
    (list :witness-format witness--format-version
          :content-sha256 (plist-get ours :content-sha256)
          :saved-at (witness--timestamp)
          :witnesses
          (sort merged
                (lambda (left right)
                  (string-lessp (plist-get left :name)
                                (plist-get right :name)))))))

(defun witness--prepare-persisted-state (sidecar)
  "Return the state that may safely be persisted to SIDECAR.

When SIDECAR still has the fingerprint observed at the last checkpoint, this
is simply the current live state.  When another writer changed the sidecar,
perform a safe three-way merge against `witness--loaded-state'.  Only a
genuine overlapping update or different source snapshot remains a conflict."
  (when (eq witness--loaded-sidecar-fingerprint :invalid)
    (signal
     'witness-conflict
     (list
      (format
       "Refusing to overwrite unreadable or invalid sidecar %s"
       sidecar))))
  (let* ((ours (witness--state-data))
         (current-fingerprint (witness--file-fingerprint sidecar)))
    (if (equal current-fingerprint witness--loaded-sidecar-fingerprint)
        ours
      (unless (file-readable-p sidecar)
        (signal
         'witness-conflict
         (list
          (format
           "Sidecar %s was removed or became unreadable after this buffer loaded it"
           sidecar))))
      (let ((theirs
             (condition-case err
                 (witness--read-state-file sidecar)
               (error
                (signal
                 'witness-conflict
                 (list
                  (format "Cannot reconcile externally changed sidecar %s: %s"
                          sidecar (error-message-string err))))))))
        (witness--merge-sidecar-states
         witness--loaded-state ours theirs sidecar)))))

(defun witness--adopt-persisted-state (state)
  "Make validated persisted STATE the current live baseline.

STATE is known to describe the current buffer contents.  Rebuilding the
markers after a successful concurrent merge exposes externally added or
updated witnesses immediately, rather than waiting for the next reopen."
  (witness--detach-all)
  (witness--ensure-table)
  (dolist (record (plist-get state :witnesses))
    (witness--install-record record t))
  (setq witness--dirty nil
        witness--schema-migration-needed nil
        witness--deleted-names nil))

(defun witness--stale-names ()
  "Return names of witnesses whose relocation is unresolved."
  (let (names)
    (dolist (entry (witness--entry-list))
      (when (eq (witness--entry-status entry) 'stale)
        (push (witness--entry-name entry) names)))
    (nreverse names)))

(defun witness--write (&optional allow-modified)
  "Persist the current witness set when it needs a checkpoint.

Normally refuse to serialize against modified source text.  When
ALLOW-MODIFIED is non-nil, snapshot the current buffer contents anyway.  The
kill-time policy uses this deliberately: if the user discards source edits,
normal contextual relocation reconciles the witness sidecar with the on-disk
file on the next visit.

Return non-nil when a write or deletion was performed."
  (witness--require-file-buffer)
  (witness--ensure-table)
  (when (and (witness--needs-write-p)
             (or allow-modified (not (buffer-modified-p))))
    (let ((stale (witness--stale-names)))
      (when stale
        (signal 'witness-state-error
                (list
                 (format
                  "Resolve or delete stale witnesses before persistence: %s"
                  (mapconcat #'identity stale ", "))))))
    (let* ((sidecar (witness-sidecar-file))
           (state (witness--prepare-persisted-state sidecar))
           (records (plist-get state :witnesses)))
      (if (null records)
          (when (file-exists-p sidecar)
            (delete-file sidecar))
        (witness--atomic-write sidecar state))
      (witness--adopt-persisted-state state)
      (setq witness--loaded-sidecar-fingerprint
            (witness--file-fingerprint sidecar)
            witness--loaded-state
            (and records (copy-tree state))
            witness--checkpoint-tick (buffer-chars-modified-tick)
            witness--dirty nil
            witness--schema-migration-needed nil
            witness--deleted-names nil)
      (run-hooks 'witness-after-persist-hook)
      t)))

(defun witness--safe-write (reason &optional allow-modified strict)
  "Try to persist current state, reporting failures tagged with REASON.

ALLOW-MODIFIED is forwarded to `witness--write'.  When STRICT is
non-nil, re-signal persistence errors after reporting them so the caller can
prevent a destructive lifecycle transition."
  (condition-case err
      (witness--write allow-modified)
    (witness-conflict
     (display-warning 'witness
                      (format "%s (%s)" (error-message-string err) reason)
                      :warning)
     (when strict
       (signal (car err) (cdr err))))
    (error
     (display-warning
      'witness
      (format "Could not persist witnesses during %s: %s"
              reason (error-message-string err))
      :error)
     (when strict
       (signal (car err) (cdr err))))))

(defun witness--refresh-visited-file ()
  "Notice when the buffer starts visiting a different file name."
  (when (and buffer-file-name
             witness--visited-file
             (not (equal (expand-file-name buffer-file-name)
                         witness--visited-file)))
    (let ((new-sidecar (witness-sidecar-file buffer-file-name)))
      (setq witness--visited-file (expand-file-name buffer-file-name)
            ;; A new name may already own a sidecar.  In that case leave a
            ;; deliberate mismatch so reconciliation refuses to treat the old
            ;; file's baseline as belonging to the new path.
            witness--loaded-sidecar-fingerprint
            (unless (file-exists-p new-sidecar) nil)
            witness--loaded-state nil
            witness--dirty t)
      (when (file-exists-p new-sidecar)
        (display-warning
         'witness
         (format "New visited file already has witness state: %s" new-sidecar)
         :warning)))))

(defun witness--after-save ()
  "Handle file renames and optional save-time persistence."
  (witness--refresh-visited-file)
  (when (memq witness-persist-policy '(save save-and-kill))
    (witness--safe-write "save")))

(defun witness--revert-restore ()
  "Return a restorer that reconstructs witnesses after `revert-buffer'.

A clean unpersisted witness set is checkpointed before the revert.  The
returned closure survives normal major-mode reinitialization and re-enables
the local minor mode if that reinitialization turned it off."
  (when (and (witness--needs-write-p)
             (not (buffer-modified-p)))
    (witness--safe-write "revert"))
  (lambda ()
    (if witness-mode
        (witness--load)
      (witness-mode 1))))

(defun witness--remove-shutdown-hook-if-idle ()
  "Remove the shutdown hook when no Witness buffers remain."
  (unless (cl-some #'buffer-live-p witness--live-buffers)
    (setq witness--live-buffers nil)
    (remove-hook 'kill-emacs-hook
                 #'witness--persist-all-live-buffers)))

(defun witness--kill-buffer ()
  "Checkpoint witnesses, hand them to the global cache, then detach the buffer.

For the `kill' and `save-and-kill' policies this is a true durability
boundary: witness state is serialized even when the source buffer itself is
modified.  The global index handoff runs while the live marker set still
exists, so killing a source buffer changes a witness from `live' to `cache'
rather than removing it from global navigation."
  (when (memq witness-persist-policy '(kill save-and-kill))
    (witness--safe-write
     "buffer kill" t witness-protect-kill-checkpoint))
  (run-hooks 'witness-before-buffer-detach-hook)
  (setq witness--live-buffers
        (delq (current-buffer) witness--live-buffers))
  (witness--remove-shutdown-hook-if-idle))

(defun witness--persist-all-live-buffers ()
  "Persist eligible live witness buffers before Emacs exits."
  (dolist (buffer (copy-sequence witness--live-buffers))
    (when (buffer-live-p buffer)
      (with-current-buffer buffer
        (when (and witness-mode
                   (memq witness-persist-policy
                         '(kill save-and-kill)))
          (witness--safe-write "Emacs exit" t))))))

(defun witness--setup ()
  "Initialize Witness state and hooks in the current buffer."
  (witness--require-file-buffer)
  (unless (memq (current-buffer) witness--live-buffers)
    ;; Load first: a failure must not leave partially installed hooks behind.
    (witness--ensure-table)
    (witness--load)
    (add-hook 'after-save-hook #'witness--after-save nil t)
    (add-hook 'revert-buffer-restore-functions
              #'witness--revert-restore nil t)
    (add-hook 'kill-buffer-hook #'witness--kill-buffer nil t)
    (unless (cl-some #'buffer-live-p witness--live-buffers)
      (add-hook 'kill-emacs-hook #'witness--persist-all-live-buffers))
    (cl-pushnew (current-buffer) witness--live-buffers)))

(defun witness--teardown ()
  "Remove Witness hooks and detach current markers."
  (when (and witness-persist-on-mode-disable
             (not (eq witness-persist-policy 'manual))
             (witness--needs-write-p)
             (not (buffer-modified-p)))
    (witness--safe-write "mode disable"))
  (remove-hook 'after-save-hook #'witness--after-save t)
  (remove-hook 'revert-buffer-restore-functions
               #'witness--revert-restore t)
  (remove-hook 'kill-buffer-hook #'witness--kill-buffer t)
  (setq witness--live-buffers
        (delq (current-buffer) witness--live-buffers))
  (witness--remove-shutdown-hook-if-idle)
  (witness--detach-all))

;;;###autoload
(define-minor-mode witness-mode
  "Maintain durable named markers for the current visited file.

The markers are real Emacs markers while the buffer is alive.  Their durable
representation lives in a sidecar selected by
`witness-sidecar-file-function'."
  :lighter nil
  :group 'witness
  (if witness-mode
      (condition-case err
          (witness--setup)
        (error
         (setq witness-mode nil)
         (witness--detach-all)
         (signal (car err) (cdr err))))
    (witness--teardown)))

(defun witness--turn-on ()
  "Enable `witness-mode' in ordinary file-visiting buffers."
  (when (and buffer-file-name
             (not (minibufferp))
             (not witness-mode))
    (witness-mode 1)))

;;;###autoload
(define-globalized-minor-mode global-witness-mode
  witness-mode witness--turn-on
  :group 'witness)

(defvar witness-name-history nil
  "Minibuffer history for newly created witness names.")

(defun witness--put (name position insertion-type replace-existing)
  "Install NAME at POSITION and return its marker.

INSERTION-TYPE controls marker insertion behavior for a new witness.  When
REPLACE-EXISTING is non-nil, an existing NAME is explicitly moved; otherwise
an existing name is rejected.  Keeping replacement behind this internal
operation prevents `witness-set' from silently destroying a logical
reference when a name is reused by accident."
  (witness--check-name name)
  (witness--ensure-table)
  (let* ((position (witness--clamp-position position))
         (existing (gethash name witness--entries))
         marker)
    (when (and existing (not replace-existing))
      (user-error
       "Witness `%s' already exists; use `witness-reanchor' to move it"
       name))
    (if existing
        (progn
          (setq marker (witness--entry-marker existing))
          (set-marker marker position (current-buffer))
          (unless (null insertion-type)
            (set-marker-insertion-type marker insertion-type))
          (setf (witness--entry-status existing) 'live))
      (setq marker
            (copy-marker position
                         (if (null insertion-type)
                             witness-default-insertion-type
                           insertion-type)))
      (puthash
       name
       (witness--entry-create
        :name name :marker marker :created-at (witness--timestamp)
        :status 'live)
       witness--entries))
    ;; Recreating a previously deleted name in the same live buffer cancels
    ;; its tombstone; the new live marker is now the authoritative overlay.
    (setq witness--deleted-names
          (delete name witness--deleted-names)
          witness--dirty t)
    marker))

;;;###autoload
(defun witness-set (name &optional position insertion-type)
  "Create a new witness NAME at POSITION in the current buffer.

POSITION defaults to point.  INSERTION-TYPE defaults to
`witness-default-insertion-type'.  This command is intentionally
non-destructive: if NAME already exists, signal a user error instead of
moving the old witness.  Use `witness-reanchor' when moving an existing
logical reference is actually intended."
  (interactive
   (list
    (let ((suggestion (thing-at-point 'symbol t)))
      (read-string
       (if suggestion
           (format "New witness name (default %s): " suggestion)
         "New witness name: ")
       nil 'witness-name-history suggestion))))
  (witness--require-file-buffer)
  (unless witness-mode
    (witness-mode 1))
  (let ((marker
         (witness--put
          name (or position (point)) insertion-type nil)))
    (when (called-interactively-p 'interactive)
      (message "Created witness `%s' (%d in this file)"
               name (hash-table-count witness--entries)))
    marker))

;;;###autoload
(defun witness-delete (name)
  "Delete witness NAME from the current file."
  (interactive
   (list (completing-read "Delete witness: " (witness-names) nil t)))
  (witness--ensure-table)
  (let ((entry (gethash name witness--entries)))
    (unless entry
      (user-error "No witness named `%s'" name))
    (set-marker (witness--entry-marker entry) nil)
    (remhash name witness--entries)
    (cl-pushnew name witness--deleted-names :test #'equal)
    (setq witness--dirty t)
    (when (called-interactively-p 'interactive)
      (message "Deleted witness `%s'" name))
    t))

;;;###autoload
(defun witness-rename (old-name new-name)
  "Rename witness OLD-NAME to NEW-NAME."
  (interactive
   (let ((old (completing-read "Rename witness: "
                               (witness-names) nil t)))
     (list old (read-string "New witness name: " old))))
  (witness--check-name new-name)
  (witness--ensure-table)
  (when (gethash new-name witness--entries)
    (user-error "Witness `%s' already exists" new-name))
  (let ((entry (gethash old-name witness--entries)))
    (unless entry
      (user-error "No witness named `%s'" old-name))
    (remhash old-name witness--entries)
    (setf (witness--entry-name entry) new-name)
    (puthash new-name entry witness--entries)
    (cl-pushnew old-name witness--deleted-names :test #'equal)
    (setq witness--deleted-names
          (delete new-name witness--deleted-names)
          witness--dirty t)
    new-name))

;;;###autoload
(defun witness-jump (target &optional allow-stale)
  "Jump to TARGET, searching the complete global witness index interactively.

Interactively, TARGET is a global index record selected through
`witness-jump-interface'.  Closed files, open buffers, and duplicate
witness names in different files are all supported.  With Consult and Vertico,
moving through the candidate list previews witnesses across files.

For Lisp callers, TARGET may still be a witness name string.  A same-file
witness wins for backward compatibility.  Otherwise Witness searches the
global index and jumps when the name has exactly one match; duplicate global
names require selecting a concrete record interactively.

Refuse a reconstructed `stale' witness unless ALLOW-STALE is non-nil.  With a
prefix argument interactively, inspect its historical fallback position."
  (interactive
   (list
    (if (and (require 'witness-index nil t)
             (fboundp 'witness-index-read))
        (witness-index-read "Witness: " current-prefix-arg)
      (witness--read-name "Witness: " current-prefix-arg))
    current-prefix-arg))
  (cond
   ((and (fboundp 'witness-index-record-p)
         (witness-index-record-p target))
    (let ((origin-buffer (current-buffer))
          (origin-point (point-marker)))
      (unwind-protect
          (let ((marker
                 (witness-index-resolve-record target allow-stale)))
            (when witness-push-mark-before-jump
              (if (fboundp 'xref-push-marker-stack)
                  (with-current-buffer origin-buffer
                    (goto-char origin-point)
                    (xref-push-marker-stack))
                (with-current-buffer origin-buffer
                  (push-mark origin-point t))))
            (goto-char marker)
            (when (eq (witness-status
                       (witness-index-record-name target))
                      'stale)
              (display-warning
               'witness
               (format "Using historical fallback position for stale witness `%s'"
                       (witness-index-record-name target))
               :warning)))
        (set-marker origin-point nil))))
   ((stringp target)
    (let ((marker (witness-marker target))
          (status (witness-status target)))
      (if (and marker (marker-position marker))
          (progn
            (when (and (eq status 'stale) (not allow-stale))
              (user-error
               "Witness `%s' is stale; reanchor it or use a prefix to inspect fallback"
               target))
            (when witness-push-mark-before-jump
              (push-mark (point) t))
            (goto-char marker)
            (when (eq status 'stale)
              (display-warning
               'witness
               (format "Using historical fallback position for stale witness `%s'" target)
               :warning)))
        (if (and (require 'witness-index nil t)
                 (fboundp 'witness-index-find))
            (pcase (witness-index-find target)
              (`() (user-error "No witness named `%s'" target))
              (`(,record) (witness-jump record allow-stale))
              (records
               (user-error
                "Witness `%s' exists in %d files; select it interactively"
                target (length records))))
          (user-error "No live witness named `%s'" target)))))
   (t (user-error "Invalid Witness jump target: %S" target))))

;;;###autoload
(defun witness-reanchor (name &optional position)
  "Resolve witness NAME at POSITION, defaulting to point.

This is the explicit recovery operation for a `stale' witness after an
ambiguous external rewrite."
  (interactive
   (list (completing-read "Reanchor witness: " (witness-names) nil t)))
  (witness--require-file-buffer)
  (unless witness-mode
    (witness-mode 1))
  (unless (gethash name witness--entries)
    (user-error "No witness named `%s'" name))
  (let ((marker
         (witness--put name (or position (point)) nil t)))
    (when (called-interactively-p 'interactive)
      (message "Reanchored witness `%s'" name))
    marker))

;;;###autoload
(defun witness-set-insertion-type (name insertion-type)
  "Set witness NAME's marker INSERTION-TYPE."
  (interactive
   (list (completing-read "Witness: " (witness-names) nil t)
         (y-or-n-p "Advance witness when text is inserted exactly there? ")))
  (let ((marker (witness-marker name)))
    (unless marker
      (user-error "No witness named `%s'" name))
    (set-marker-insertion-type marker insertion-type)
    (setq witness--dirty t)
    insertion-type))

;;;###autoload
(defun witness-save ()
  "Persist current witness state immediately.

Refuse to serialize positions against unsaved buffer contents.  Save the
visited file first, or use the normal kill-time policy after saving."
  (interactive)
  (when (buffer-modified-p)
    (user-error "Save the visited file before persisting its witnesses"))
  (let ((written (witness--write)))
    (when (called-interactively-p 'interactive)
      (message (if written
                   "Witness state saved"
                 "Witness state is already up to date")))
    written))

;;;###autoload
(defun witness-reload ()
  "Discard live witness state and reconstruct it from the sidecar."
  (interactive)
  (when (and (witness--needs-write-p)
             (not (yes-or-no-p "Discard unpersisted witness state? ")))
    (user-error "Reload cancelled"))
  (witness--load)
  (when (called-interactively-p 'interactive)
    (message "Witness state reloaded"))
  t)

;;;###autoload
(defun witness-list ()
  "Display witnesses for the current file in a temporary buffer."
  (interactive)
  (let ((source (current-buffer))
        (rows
         (mapcar
          (lambda (entry)
            (let* ((marker (witness--entry-marker entry))
                   (position (marker-position marker))
                   (line (and position
                              (save-restriction
                                (widen)
                                (line-number-at-pos position t))))
                   (column (and position
                                (save-excursion
                                  (goto-char position)
                                  (current-column)))))
              (list (witness--entry-name entry)
                    line column
                    (witness--entry-status entry)
                    (and marker (marker-insertion-type marker)))))
          (witness--entry-list))))
    (with-output-to-temp-buffer "*Witnesses*"
      (princ (format "File: %s\nSidecar: %s\nDirty: %s\n\n"
                     (or (buffer-file-name source) "<none>")
                     (with-current-buffer source
                       (witness-sidecar-file))
                     (if (with-current-buffer source
                           (witness--needs-write-p))
                         "yes" "no")))
      (princ (format "%-34s %8s %8s %-10s %s\n"
                     "NAME" "LINE" "COLUMN" "STATUS" "ADVANCES"))
      (princ (make-string 80 ?-))
      (princ "\n")
      (dolist (row rows)
        (princ (format "%-34s %8s %8s %-10s %s\n"
                       (nth 0 row) (or (nth 1 row) "-")
                       (or (nth 2 row) "-") (or (nth 3 row) "-")
                       (if (nth 4 row) "yes" "no")))))))

(provide 'witness-core)
;;; witness-core.el ends here
