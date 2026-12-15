;;; witness-index.el --- Persistent global witness index -*- lexical-binding: t; -*-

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

;; Witness keeps durable markers file-local, but navigation should be
;; global.  This module maintains a compact central index of all discovered
;; witness sidecars.  The index is loaded synchronously from one cache file,
;; making global completion available immediately at startup.  A bounded idle
;; scanner then reconciles the cache with the filesystem without blocking
;; startup.  Successful sidecar writes update the cache eagerly.
;;
;; Closed files are represented by lightweight cached records.  Open buffers
;; always overlay those records with their fresher live marker positions, so a
;; global selector sees unsaved in-session marker movement without requiring
;; index writes on every edit.

;;; Code:

(require 'cl-lib)
(require 'pp)
(require 'subr-x)
(require 'witness-core)

(defconst witness-index--format-version 1
  "Current serialized central index format version.")

(defconst witness-index--legacy-format-key
  (intern (concat ":file-" "witness-index-format"))
  "Private pre-1.1 central-index key accepted for one-way migration.")

(defun witness-index--state-format-version (state)
  "Return the recognized format version encoded by central index STATE."
  (or (plist-get state :witness-index-format)
      (plist-get state witness-index--legacy-format-key)))

(defun witness-index--legacy-cache-file ()
  "Return the conventional pre-1.1 central-cache path.

This is a private migration aid, not part of the Witness API."
  (expand-file-name (concat "file-" "witness/index.el")
                    user-emacs-directory))

(defcustom witness-index-file
  (expand-file-name "witness/index.el" user-emacs-directory)
  "File used to serialize the global witness index.

This file is only an acceleration structure.  Individual sidecars remain the
source of truth for durable witness data."
  :type 'file
  :group 'witness)

(defcustom witness-index-roots
  (list (expand-file-name "~"))
  "Filesystem roots searched for witness sidecars.

The default indexes the complete home tree, which is where source trees live
on typical developer machines.  To index the whole host filesystem, set this
to `(\"/\")'.  Doing so can be expensive and should normally be combined with
`witness-index-ignored-paths' to exclude virtual filesystems."
  :type '(repeat directory)
  :group 'witness)

(defcustom witness-index-auto-refresh t
  "Whether enabling `global-witness-mode' starts an idle index refresh."
  :type 'boolean
  :group 'witness)

(defcustom witness-index-prune-on-refresh nil
  "Whether ordinary index refreshes automatically forget missing sidecars.

The default is nil because the global cache is intended to be monotonic and
stable across transient filesystem states, buffer visits, and restarts.
Discovery therefore adds or refreshes witnesses but does not delete cached
ones merely because a source or sidecar was temporarily unavailable.  Use
`witness-index-prune' for an explicit destructive cleanup, or
`witness-index-rebuild' for a fresh authoritative rebuild."
  :type 'boolean
  :group 'witness)

(defcustom witness-index-refresh-idle-delay 0.75
  "Idle seconds before background index reconciliation begins."
  :type 'number
  :group 'witness)

(defcustom witness-index-directories-per-tick 24
  "Maximum directories scanned during one idle reconciliation tick."
  :type '(integer :tag "Directories" :value 24)
  :group 'witness)

(defcustom witness-index-checkpoint-directories 512
  "Directories processed between serialized scan checkpoints.

A long first-time scan therefore survives Emacs restarts without rewriting the
central cache on every idle tick."
  :type '(integer :tag "Directories" :value 512)
  :group 'witness)

(defcustom witness-index-ignored-directory-names
  '(".git" ".hg" ".svn" ".cache" "node_modules" "__pycache__")
  "Directory basenames excluded from recursive discovery."
  :type '(repeat string)
  :group 'witness)

(defcustom witness-index-ignored-paths
  '("/proc" "/sys" "/dev" "/run")
  "Absolute directory trees excluded from discovery.

These defaults prevent whole-filesystem scans from descending into Linux
virtual filesystems."
  :type '(repeat directory)
  :group 'witness)

(defun witness-index-default-sidecar-source (sidecar)
  "Infer a source file from default SIDECAR naming.

For `/repo/.foo.c.witnesses', return `/repo/foo.c'.  Return nil when SIDECAR
cannot have been produced by `witness-default-sidecar-file'."
  (let* ((absolute (expand-file-name sidecar))
         (directory (file-name-directory absolute))
         (base (file-name-nondirectory absolute)))
    (when (and (string-prefix-p "." base)
               (string-suffix-p ".witnesses" base)
               (> (length base) (+ 1 (length ".witnesses"))))
      (expand-file-name
       (substring base 1 (- (length base) (length ".witnesses")))
       directory))))

(defcustom witness-index-sidecar-source-function
  #'witness-index-default-sidecar-source
  "Function mapping a discovered sidecar path back to its source file.

This is only needed for filesystem discovery.  Eager index updates performed
while a source buffer is live already know their source file.  Users with a
custom `witness-sidecar-file-function' should customize this inverse
mapping as well."
  :type 'function
  :group 'witness)

(cl-defstruct (witness-index-record
               (:constructor witness-index-record-create))
  "One lightweight globally searchable witness record."
  name file sidecar position line column context created-at status source)

(cl-defstruct (witness-index--file-state
               (:constructor witness-index--file-state-create))
  "Cached metadata for one source file and its sidecar."
  file sidecar mtime size content-sha256 saved-at records)

(defvar witness-index--files (make-hash-table :test #'equal)
  "Hash table mapping absolute source files to cached file states.")

(defvar witness-index--loaded nil
  "Non-nil after the central index cache has been loaded once.")

(defvar witness-index--scan-queue nil
  "Directories waiting to be scanned by the idle reconciler.")

(defvar witness-index--scan-seen nil
  "Hash table of sidecars seen during the current scan.")

(defvar witness-index--scan-timer nil
  "Idle timer driving incremental filesystem reconciliation.")

(defvar witness-index--scan-running nil
  "Non-nil while an incremental filesystem scan is active.")

(defvar witness-index--scan-processed 0
  "Number of directories processed by the current reconciliation scan.")

(defvar witness-index--scan-checkpoint 0
  "Directory count at the last serialized reconciliation checkpoint.")

(defun witness-index--timestamp ()
  "Return an ISO-8601 UTC timestamp."
  (format-time-string "%Y-%m-%dT%H:%M:%SZ" nil t))

(defun witness-index--record-id (file name)
  "Return a stable in-memory key for FILE and witness NAME."
  (concat (expand-file-name file) "\0" name))

(defun witness-index--sidecar-stat (sidecar)
  "Return `(MTIME . SIZE)' for SIDECAR, or nil when inaccessible."
  (condition-case nil
      (when-let* ((attributes (file-attributes sidecar 'string)))
        (cons (float-time (file-attribute-modification-time attributes))
              (file-attribute-size attributes)))
    (file-error nil)))

(defun witness-index--trim-context (record)
  "Return compact display context extracted from sidecar RECORD."
  (string-trim
   (or (plist-get record :line-fragment)
       (concat (or (plist-get record :before) "")
               (or (plist-get record :after) ""))
       "")))

(defun witness-index--record-from-sidecar
    (file sidecar record &optional status)
  "Build a global index record for FILE and SIDECAR from RECORD."
  (witness-index-record-create
   :name (plist-get record :name)
   :file (expand-file-name file)
   :sidecar (expand-file-name sidecar)
   :position (plist-get record :position)
   :line (plist-get record :line-number)
   :column (plist-get record :column)
   :context (witness-index--trim-context record)
   :created-at (plist-get record :created-at)
   :status (or status 'cached)
   :source 'cache))

(defun witness-index--state-from-sidecar (file sidecar state stat)
  "Build a cached file state for FILE from SIDECAR STATE and STAT."
  (witness-index--file-state-create
   :file (expand-file-name file)
   :sidecar (expand-file-name sidecar)
   :mtime (car stat)
   :size (cdr stat)
   :content-sha256 (plist-get state :content-sha256)
   :saved-at (plist-get state :saved-at)
   :records
   (mapcar (lambda (record)
             (witness-index--record-from-sidecar file sidecar record))
           (plist-get state :witnesses))))

(defun witness-index--state-data ()
  "Return serializable data representing the current global index."
  (let (files)
    (maphash
     (lambda (_file state)
       (push
        (list
         :file (witness-index--file-state-file state)
         :sidecar (witness-index--file-state-sidecar state)
         :mtime (witness-index--file-state-mtime state)
         :size (witness-index--file-state-size state)
         :content-sha256
         (witness-index--file-state-content-sha256 state)
         :saved-at (witness-index--file-state-saved-at state)
         :witnesses
         (mapcar
          (lambda (record)
            (list :name (witness-index-record-name record)
                  :position (witness-index-record-position record)
                  :line-number (witness-index-record-line record)
                  :column (witness-index-record-column record)
                  :context (witness-index-record-context record)
                  :created-at (witness-index-record-created-at record)))
          (witness-index--file-state-records state)))
        files))
     witness-index--files)
    (list :witness-index-format witness-index--format-version
          :generated-at (witness-index--timestamp)
          :roots (mapcar #'expand-file-name witness-index-roots)
          :files (sort files
                       (lambda (a b)
                         (string-lessp (plist-get a :file)
                                       (plist-get b :file)))))))

(defun witness-index--validate-cache-state (state)
  "Validate serialized global index STATE and return it."
  (unless (and (listp state)
               (eq (witness-index--state-format-version state)
                   witness-index--format-version)
               (listp (plist-get state :files)))
    (signal 'witness-state-error
            (list "Unsupported or malformed Witness index")))
  (dolist (file-state (plist-get state :files))
    (unless (and (stringp (plist-get file-state :file))
                 (stringp (plist-get file-state :sidecar))
                 (numberp (or (plist-get file-state :mtime) 0))
                 (integerp (or (plist-get file-state :size) 0))
                 (listp (plist-get file-state :witnesses)))
      (signal 'witness-state-error
              (list "Malformed Witness index entry" file-state)))
    (dolist (record (plist-get file-state :witnesses))
      (unless (and (witness--valid-name-p (plist-get record :name))
                   (integerp (plist-get record :position)))
        (signal 'witness-state-error
                (list "Malformed Witness index witness" record)))))
  state)

(defun witness-index--read-cache (&optional file)
  "Read serialized global index FILE safely, returning nil when absent.

FILE defaults to `witness-index-file'."
  (let ((file (or file witness-index-file)))
    (when (file-readable-p file)
      (with-temp-buffer
        (insert-file-contents file)
        (goto-char (point-min))
        (let ((read-eval nil)
              (read-circle nil))
          (let ((state
                 (witness-index--validate-cache-state
                  (read (current-buffer)))))
            (condition-case nil
                (progn
                  (read (current-buffer))
                  (signal 'witness-state-error
                          (list "Trailing data in Witness index")))
              (end-of-file state))))))))

(defun witness-index--restore-cache-state (state)
  "Replace the in-memory index with validated serialized STATE."
  (setq witness-index--files (make-hash-table :test #'equal))
  (dolist (serialized (plist-get state :files))
    (let* ((file (expand-file-name (plist-get serialized :file)))
           (sidecar (expand-file-name (plist-get serialized :sidecar)))
           (records
            (mapcar
             (lambda (record)
               (witness-index-record-create
                :name (plist-get record :name)
                :file file
                :sidecar sidecar
                :position (plist-get record :position)
                :line (plist-get record :line-number)
                :column (plist-get record :column)
                :context (or (plist-get record :context) "")
                :created-at (plist-get record :created-at)
                :status 'cached
                :source 'cache))
             (plist-get serialized :witnesses))))
      (puthash
       file
       (witness-index--file-state-create
        :file file
        :sidecar sidecar
        :mtime (plist-get serialized :mtime)
        :size (plist-get serialized :size)
        :content-sha256 (plist-get serialized :content-sha256)
        :saved-at (plist-get serialized :saved-at)
        :records records)
       witness-index--files))))

(defun witness-index-load ()
  "Load the central witness index once and return its file count.

If the canonical 1.1 cache does not yet exist, import the conventional
pre-1.1 cache once and immediately serialize it under the canonical Witness
path.  Sidecars remain the source of truth in either case."
  (interactive)
  (unless witness-index--loaded
    (setq witness-index--loaded t)
    (let* ((legacy (witness-index--legacy-cache-file))
           (source (cond
                    ((file-readable-p witness-index-file) witness-index-file)
                    ((file-readable-p legacy) legacy))))
      (condition-case err
          (when source
            (when-let* ((state (witness-index--read-cache source)))
              (witness-index--restore-cache-state state)
              (unless (equal (expand-file-name source)
                             (expand-file-name witness-index-file))
                (witness-index-save))))
        (error
         (setq witness-index--files (make-hash-table :test #'equal))
         (display-warning
          'witness
          (format "Cannot read global witness index %s: %s"
                  (or source witness-index-file)
                  (error-message-string err))
          :warning)))))
  (hash-table-count witness-index--files))

;;;###autoload
(defun witness-index-clear-cache (&optional rebuild)
  "Delete the derived central cache without touching any witness sidecar.

With prefix argument REBUILD, immediately rebuild the in-memory/index cache
from `witness-index-roots'.  Without REBUILD, the in-memory cache is
cleared and normal idle reconciliation can repopulate it.  This command never
deletes `*.witnesses' source-of-truth sidecars."
  (interactive "P")
  (when (timerp witness-index--scan-timer)
    (cancel-timer witness-index--scan-timer))
  (setq witness-index--scan-timer nil
        witness-index--scan-running nil
        witness-index--scan-queue nil
        witness-index--scan-seen nil
        witness-index--scan-processed 0
        witness-index--scan-checkpoint 0
        witness-index--files (make-hash-table :test #'equal)
        witness-index--loaded t)
  (when (file-exists-p witness-index-file)
    (delete-file witness-index-file))
  (if rebuild
      (witness-index-refresh-now)
    (when witness-index-auto-refresh
      (witness-index-refresh)))
  (when (called-interactively-p 'interactive)
    (message "Witness central cache cleared%s; sidecars preserved"
             (if rebuild " and rebuilt" "")))
  t)

(defun witness-index-save ()
  "Atomically serialize the global witness index."
  (interactive)
  (let* ((directory (file-name-directory
                     (expand-file-name witness-index-file)))
         (temporary nil)
         (coding-system-for-write 'utf-8-unix)
         (print-length nil)
         (print-level nil)
         (print-circle nil))
    (make-directory directory t)
    (unwind-protect
        (progn
          (setq temporary
                (make-temp-file
                 (expand-file-name ".witness-index-" directory)))
          (with-temp-buffer
            (insert ";; Witness global index.  Data only; do not load.\n")
            (pp (witness-index--state-data) (current-buffer))
            (write-region (point-min) (point-max) temporary nil 'silent))
          (rename-file temporary witness-index-file t)
          (setq temporary nil))
      (when (and temporary (file-exists-p temporary))
        (ignore-errors (delete-file temporary))))))

(defun witness-index--ignored-directory-p (directory)
  "Return non-nil when DIRECTORY should not be traversed."
  (let* ((expanded (directory-file-name (expand-file-name directory)))
         (base (file-name-nondirectory expanded)))
    (or (member base witness-index-ignored-directory-names)
        (cl-some
         (lambda (ignored)
           (let ((root (directory-file-name (expand-file-name ignored))))
             (or (equal expanded root)
                 (file-in-directory-p expanded root))))
         witness-index-ignored-paths))))

(defun witness-index--sidecar-p (file)
  "Return non-nil when FILE looks like a default witness sidecar."
  (string-match-p "\\.witnesses\\'" (file-name-nondirectory file)))

(defun witness-index--index-sidecar (sidecar &optional known-file force)
  "Reconcile SIDECAR into the central index.

KNOWN-FILE, when non-nil, supplies the source file directly instead of using
`witness-index-sidecar-source-function'.  When FORCE is non-nil, reread
the sidecar even when its cached modification metadata appears unchanged."
  (let* ((sidecar (expand-file-name sidecar))
         (source
          (or known-file
              (funcall witness-index-sidecar-source-function sidecar)))
         (file (and source (expand-file-name source)))
         (stat (witness-index--sidecar-stat sidecar)))
    (when (and stat file (file-exists-p file))
      (let ((old (gethash file witness-index--files)))
        (if (and (not force)
                 old
                 (equal sidecar
                        (witness-index--file-state-sidecar old))
                 (equal (car stat)
                        (witness-index--file-state-mtime old))
                 (equal (cdr stat)
                        (witness-index--file-state-size old)))
            old
          (condition-case err
              (let ((state (witness--read-state-file sidecar)))
                (if state
                    (let ((fresh
                           (witness-index--state-from-sidecar
                            file sidecar state stat)))
                      (puthash file fresh witness-index--files)
                      fresh)
                  (remhash file witness-index--files)
                  nil))
            (error
             (display-warning
              'witness
              (format "Skipping unreadable witness sidecar %s: %s"
                      sidecar (error-message-string err))
              :warning)
             nil)))))))

(defun witness-index--save-derived-cache (reason)
  "Serialize the derived global index, reporting failures tagged REASON."
  (condition-case err
      (witness-index-save)
    (error
     (display-warning
      'witness
      (format "Could not serialize global witness index during %s: %s"
              reason (error-message-string err))
      :warning))))

(defun witness-index--update-current-buffer ()
  "Synchronize the central index after current-buffer persistence.

This function deliberately calls `witness-index-load' first.  A source
sidecar may be persisted before the global index has otherwise been touched in
this Emacs session; skipping that load used to make the witness disappear as
soon as its live buffer was killed."
  (when buffer-file-name
    (witness-index-load)
    (let* ((file (expand-file-name buffer-file-name))
           (sidecar (witness-sidecar-file)))
      (if (file-exists-p sidecar)
          ;; Persistence just replaced the sidecar.  Force a reread rather than
          ;; trusting mtime/size, which can collide on coarse filesystems.
          (witness-index--index-sidecar sidecar file t)
        (remhash file witness-index--files))
      ;; This is a durability boundary: by the time the source buffer can die,
      ;; the central acceleration cache must already retain its closed-file
      ;; record.  Sidecars remain the source of truth.
      (witness-index--save-derived-cache "sidecar persistence"))))

(defun witness-index--retain-current-sidecar-after-load ()
  "Retain the current buffer's durable sidecar in the central index.

Opening a file with an existing sidecar should make that witness globally
searchable even if the central cache was missing or stale.  Invalid sidecars
are left alone so an unreadable source of truth cannot erase a previously
useful acceleration record."
  (when (and buffer-file-name
             (not (eq witness--loaded-sidecar-fingerprint :invalid)))
    (witness-index-load)
    (let* ((file (expand-file-name buffer-file-name))
           (sidecar (witness-sidecar-file))
           (before (gethash file witness-index--files)))
      (cond
       ((file-exists-p sidecar)
        (let ((after (witness-index--index-sidecar sidecar file)))
          (unless (eq before after)
            (witness-index--save-derived-cache "sidecar load"))))
       ;; Absence is not an authoritative deletion signal.  A file can be
       ;; temporarily unavailable, mounted later, or have been visited before
       ;; its kill-time checkpoint.  Keep the retained cache stable until an
       ;; explicit delete/persist, prune, or rebuild says otherwise.
       (before nil)))))

(defun witness-index--enqueue-roots ()
  "Initialize the directory queue from `witness-index-roots'."
  (setq witness-index--scan-queue
        (cl-remove-if-not
         #'file-directory-p
         (delete-dups
          (mapcar (lambda (root)
                    (file-name-as-directory (expand-file-name root)))
                  witness-index-roots)))
        witness-index--scan-seen (make-hash-table :test #'equal)
        witness-index--scan-processed 0
        witness-index--scan-checkpoint 0))

(defun witness-index--scan-directory (directory)
  "Scan one DIRECTORY, enqueueing child directories and indexing sidecars."
  (unless (witness-index--ignored-directory-p directory)
    (condition-case nil
        (dolist (entry
                 (directory-files directory t directory-files-no-dot-files-regexp t))
          (cond
           ((and (file-directory-p entry)
                 (not (file-symlink-p entry))
                 (not (witness-index--ignored-directory-p entry)))
            (push (file-name-as-directory entry)
                  witness-index--scan-queue))
           ((and (file-regular-p entry)
                 (witness-index--sidecar-p entry))
            (puthash (expand-file-name entry) t
                     witness-index--scan-seen)
            (witness-index--index-sidecar entry))))
      (file-error nil))))

(defun witness-index--prune-missing ()
  "Drop cached file states whose source or sidecar has disappeared."
  (let (missing)
    (maphash
     (lambda (file state)
       (unless (and (file-exists-p file)
                    (file-exists-p
                     (witness-index--file-state-sidecar state)))
         (push file missing)))
     witness-index--files)
    (dolist (file missing)
      (remhash file witness-index--files))))

(defun witness-index--finish-scan ()
  "Finalize an incremental filesystem scan and persist its result."
  (setq witness-index--scan-running nil
        witness-index--scan-queue nil
        witness-index--scan-seen nil)
  (when (timerp witness-index--scan-timer)
    (cancel-timer witness-index--scan-timer))
  (setq witness-index--scan-timer nil)
  (when witness-index-prune-on-refresh
    (witness-index--prune-missing))
  (condition-case err
      (witness-index-save)
    (error
     (display-warning
      'witness
      (format "Could not serialize refreshed witness index: %s"
              (error-message-string err))
      :warning))))

(defun witness-index--scan-tick ()
  "Process a bounded amount of filesystem discovery work."
  (let ((remaining witness-index-directories-per-tick))
    (while (and witness-index--scan-queue (> remaining 0))
      (let ((directory (pop witness-index--scan-queue)))
        (witness-index--scan-directory directory)
        (setq witness-index--scan-processed
              (1+ witness-index--scan-processed)
              remaining (1- remaining))))
    (when (and witness-index--scan-queue
               (>= (- witness-index--scan-processed
                       witness-index--scan-checkpoint)
                   witness-index-checkpoint-directories))
      (condition-case err
          (progn
            (witness-index-save)
            (setq witness-index--scan-checkpoint
                  witness-index--scan-processed))
        (error
         (display-warning
          'witness
          (format "Could not checkpoint witness index scan: %s"
                  (error-message-string err))
          :warning))))
    (unless witness-index--scan-queue
      (witness-index--finish-scan))))

;;;###autoload
(defun witness-index-refresh ()
  "Start or restart incremental idle reconciliation of all index roots."
  (interactive)
  (witness-index-load)
  (when (timerp witness-index--scan-timer)
    (cancel-timer witness-index--scan-timer))
  (witness-index--enqueue-roots)
  (setq witness-index--scan-running t
        witness-index--scan-timer
        (run-with-idle-timer
         witness-index-refresh-idle-delay t
         #'witness-index--scan-tick)))

;;;###autoload
(defun witness-index-refresh-now ()
  "Synchronously rebuild discovery state under all configured index roots."
  (interactive)
  (witness-index-load)
  (when (timerp witness-index--scan-timer)
    (cancel-timer witness-index--scan-timer))
  (setq witness-index--scan-timer nil)
  (witness-index--enqueue-roots)
  (setq witness-index--scan-running t)
  (while witness-index--scan-queue
    (witness-index--scan-directory
     (pop witness-index--scan-queue)))
  (witness-index--finish-scan)
  (let ((files (hash-table-count witness-index--files))
        (witnesses (length (witness-index-records))))
    (when (called-interactively-p 'interactive)
      (message "Witness index: %d files, %d witnesses"
               files witnesses))
    (cons files witnesses)))

;;;###autoload
(defun witness-index-prune ()
  "Explicitly remove cached file states whose source or sidecar is missing.

Ordinary incremental refresh is intentionally non-destructive.  This command
is the opt-in cleanup boundary for records that can no longer be backed by a
source file and sidecar.  Return the number of removed source-file states."
  (interactive)
  (witness-index-load)
  (let ((before (hash-table-count witness-index--files)))
    (witness-index--prune-missing)
    (witness-index-save)
    (let ((removed (- before (hash-table-count witness-index--files))))
      (when (called-interactively-p 'interactive)
        (message "Witness index: pruned %d missing file%s"
                 removed (if (= removed 1) "" "s")))
      removed)))

;;;###autoload
(defun witness-index-rebuild ()
  "Rebuild the central index authoritatively from configured roots.

Unlike ordinary refresh, rebuilding first discards the retained acceleration
cache.  Use this when you deliberately want the filesystem under
`witness-index-roots' to define the complete new universe."
  (interactive)
  (witness-index-load)
  (setq witness-index--files (make-hash-table :test #'equal))
  (witness-index-refresh-now))

;;;###autoload
(defun witness-index-status ()
  "Report central index size, cache path, roots, and scan progress."
  (interactive)
  (witness-index-load)
  (message
   "Witness index: %d files, %d witnesses%s; cache %s; roots %s"
   (hash-table-count witness-index--files)
   (length (witness-index-records))
   (if witness-index--scan-running
       (format "; scanning (%d directories processed, %d queued)"
               witness-index--scan-processed
               (length witness-index--scan-queue))
     "")
   (abbreviate-file-name witness-index-file)
   (mapconcat #'abbreviate-file-name witness-index-roots ", ")))

(defun witness-index--live-record (buffer entry)
  "Return a global record for live ENTRY in BUFFER."
  (with-current-buffer buffer
    (let* ((marker (witness--entry-marker entry))
           (position (and marker (marker-position marker))))
      (when position
        (save-restriction
          (widen)
          (save-excursion
            (goto-char position)
            (witness-index-record-create
             :name (witness--entry-name entry)
             :file (expand-file-name buffer-file-name)
             :sidecar (witness-sidecar-file)
             :position position
             :line (line-number-at-pos nil t)
             :column (current-column)
             :context (string-trim
                       (buffer-substring-no-properties
                        (line-beginning-position) (line-end-position)))
             :created-at (witness--entry-created-at entry)
             ;; The global jump UI's state column describes availability, not
             ;; how this marker was reconstructed when the buffer opened.
             ;; Once a source buffer is live, its witness must visibly return
             ;; from `cached' to `live'.  `stale' remains exceptional because
             ;; unresolved relocation is safety-critical and must stay visible.
             :status (if (eq (witness--entry-status entry) 'stale)
                         'stale
                       'live)
             :source 'live)))))))

(defun witness-index-records ()
  "Return the stable global witness universe with live positions overlaid.

The persistent central index is the universe.  Merely visiting a file must
never hide cached witnesses.  Live buffers only do two things:

1. overlay a fresher record for a witness that is currently live; and
2. mask names explicitly deleted or renamed away in that live buffer.

This distinction is essential for a permanent cross-session navigator: the
candidate set no longer depends on which buffers happen to be open.  Explicit
in-memory tombstones preserve immediate delete/rename semantics without
turning absence from a live buffer into accidental cache eviction."
  (witness-index-load)
  (let ((records (make-hash-table :test #'equal)))
    ;; Start with every retained cached witness.  This is intentionally
    ;; monotonic with respect to buffer liveness.
    (maphash
     (lambda (_file state)
       (dolist (record (witness-index--file-state-records state))
         (puthash
          (witness-index--record-id
           (witness-index-record-file record)
           (witness-index-record-name record))
          record records)))
     witness-index--files)
    ;; Explicit tombstones are the only live-buffer operation allowed to hide
    ;; a cached identity.  Afterwards overlay each live marker by the same
    ;; stable FILE+NAME id.
    (dolist (buffer (copy-sequence witness--live-buffers))
      (when (and (buffer-live-p buffer)
                 (buffer-local-value 'buffer-file-name buffer)
                 (buffer-local-value 'witness-mode buffer))
        (with-current-buffer buffer
          (let ((file (expand-file-name buffer-file-name)))
            (dolist (name witness--deleted-names)
              (remhash (witness-index--record-id file name) records))
            (dolist (entry (witness--entry-list))
              (when-let* ((record
                           (witness-index--live-record buffer entry)))
                (puthash
                 (witness-index--record-id
                  (witness-index-record-file record)
                  (witness-index-record-name record))
                 record records)))))))
    (let (result)
      (maphash (lambda (_id record) (push record result)) records)
      (sort result
            (lambda (a b)
              (let ((name-a (witness-index-record-name a))
                    (name-b (witness-index-record-name b)))
                (if (string= name-a name-b)
                    (string-lessp (witness-index-record-file a)
                                  (witness-index-record-file b))
                  (string-lessp name-a name-b))))))))

(defun witness-index-find (name &optional file)
  "Return all global records named NAME, optionally restricted to FILE."
  (let ((absolute (and file (expand-file-name file))))
    (cl-remove-if-not
     (lambda (record)
       (and (string= name (witness-index-record-name record))
            (or (null absolute)
                (equal absolute (witness-index-record-file record)))))
     (witness-index-records))))

(defun witness-index--display-file (file)
  "Return compact display path for FILE."
  (abbreviate-file-name (expand-file-name file)))

(defun witness-index-candidate-string (record)
  "Return a unique completion string for global witness RECORD."
  (format "%s  %s"
          (witness-index-record-name record)
          (witness-index--display-file
           (witness-index-record-file record))))

(defun witness-index-read-basic (&optional prompt)
  "Read a global witness record with ordinary `completing-read'."
  (let* ((records (witness-index-records))
         (pairs
          (mapcar (lambda (record)
                    (cons (witness-index-candidate-string record) record))
                  records)))
    (unless pairs
      (user-error "No witnesses in the global Witness index"))
    (cdr (assoc
          (completing-read (or prompt "Witness: ") pairs nil t)
          pairs))))

(defun witness-index-read (&optional prompt allow-stale)
  "Read and return a global witness record through the configured UI."
  (pcase witness-jump-interface
    ('completion (witness-index-read-basic prompt))
    ('consult
     (unless (and (require 'witness-consult nil t)
                  (fboundp 'witness-consult-read-global))
       (user-error "Consult global witness integration is unavailable"))
     (witness-consult-read-global prompt allow-stale))
    ('auto
     (if (and (require 'witness-consult nil t)
              (fboundp 'witness-consult-available-p)
              (witness-consult-available-p))
         (witness-consult-read-global prompt allow-stale)
       (witness-index-read-basic prompt)))
    (_ (user-error "Unknown Witness jump interface: %S"
                   witness-jump-interface))))

(defun witness-index-resolve-record (record &optional allow-stale)
  "Visit RECORD's file and return its reconstructed live marker.

Signal a user error when the witness disappeared or reconstructs as stale,
unless ALLOW-STALE is non-nil."
  (let* ((file (witness-index-record-file record))
         (name (witness-index-record-name record)))
    (unless (file-readable-p file)
      (user-error "Witness source no longer exists: %s" file))
    (find-file file)
    (unless witness-mode
      (witness-mode 1))
    (let ((marker (witness-marker name))
          (status (witness-status name)))
      (unless (and marker (marker-position marker))
        ;; Do not destructively rewrite the retained global universe merely
        ;; because one attempted resolution failed.  A subsequent explicit
        ;; sidecar update, prune, or rebuild is the authority for deletion.
        (user-error "Witness `%s' no longer exists in %s" name file))
      (when (and (eq status 'stale) (not allow-stale))
        (user-error
         "Witness `%s' is stale in %s; reanchor it or use a prefix"
         name file))
      marker)))

(defun witness-index--retain-current-buffer-before-detach ()
  "Guarantee current file remains globally indexed before its buffer dies.

This is the live-to-cache handoff.  Kill-time persistence normally updates the
index through `witness-after-persist-hook'; this second boundary is
intentional and idempotent.  It also repairs the cache when no sidecar rewrite
was necessary because the durable witness state was already current."
  (when buffer-file-name
    (witness-index-load)
    (let* ((file (expand-file-name buffer-file-name))
           (sidecar (witness-sidecar-file)))
      (when (file-exists-p sidecar)
        (witness-index--index-sidecar sidecar file t)
        (witness-index--save-derived-cache "buffer detach handoff")))))

(defun witness-index--shutdown ()
  "Checkpoint live witnesses and serialize the central index at Emacs exit.

This is deliberately independent of individual buffer death.  The `kill'
persistence policy means buffer kill is one checkpoint boundary, not the only
one.  Emacs shutdown is a second guaranteed boundary: live sidecars are
checkpointed first, then the retained global acceleration index is serialized
once more so the next session starts with the same witness universe."
  (condition-case err
      (progn
        ;; The core shutdown hook may also run; persistence is idempotent, and
        ;; doing it here removes hook-order dependence before saving the index.
        (when (fboundp 'witness--persist-all-live-buffers)
          (witness--persist-all-live-buffers))
        (witness-index-load)
        (witness-index-save))
    (error
     (display-warning
      'witness
      (format "Could not save global witness index at Emacs exit: %s"
              (error-message-string err))
      :warning))))

(defun witness-index-start ()
  "Load the central cache and optionally schedule background reconciliation."
  (witness-index-load)
  (add-hook 'kill-emacs-hook #'witness-index--shutdown t)
  (when witness-index-auto-refresh
    (witness-index-refresh)))

(defun witness-index-stop ()
  "Stop reconciliation and serialize the retained cache without discarding it."
  (when (timerp witness-index--scan-timer)
    (cancel-timer witness-index--scan-timer))
  (setq witness-index--scan-timer nil
        witness-index--scan-running nil
        witness-index--scan-queue nil
        witness-index--scan-seen nil
        witness-index--scan-processed 0
        witness-index--scan-checkpoint 0)
  (remove-hook 'kill-emacs-hook #'witness-index--shutdown)
  (when witness-index--loaded
    (witness-index--save-derived-cache "global mode disable")))

(add-hook 'witness-after-persist-hook
          #'witness-index--update-current-buffer)
(add-hook 'witness-after-load-hook
          #'witness-index--retain-current-sidecar-after-load)
(add-hook 'witness-before-buffer-detach-hook
          #'witness-index--retain-current-buffer-before-detach)

(add-hook 'global-witness-mode-hook
          (lambda ()
            (if global-witness-mode
                (witness-index-start)
              (witness-index-stop))))

(provide 'witness-index)
;;; witness-index.el ends here
