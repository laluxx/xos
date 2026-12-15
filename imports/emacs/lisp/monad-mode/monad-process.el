;;; monad-process.el --- Optional JSON-line compiler transport -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Agda's interactive process has a documented IOTCM format.  Monad cannot
;; inherit that protocol by renaming Agda identifiers.  This optional
;; adapter instead specifies a small, explicit JSON-lines protocol for a
;; future Monad editor server.  It does NOT claim that today's Monad
;; executable understands that protocol.  No subprocess starts on loading
;; the package; `monad-process-connect' must be called explicitly.
;;
;; Requests:  {"id":1,"method":"infer-type","params":{...}}
;; Replies:   {"id":1,"result":...} or {"id":1,"error":...}
;; Events:    {"method":"diagnostics","params":...}
;; Input/output is UTF-8, one JSON object per line, with arbitrary stream
;; fragmentation supported.  Commands are argument vectors, never shell
;; strings.  Sessions and callbacks are source-buffer local.

;;; Code:

(require 'cl-lib)
(require 'json)
(require 'subr-x)
(require 'monad-interaction)

;;; Configuration

(defgroup monad-process nil
  "Opt-in compiler process transport for Monad."
  :group 'monad-interaction)

(defcustom monad-process-command nil
  "Program and arguments for a Monad JSON-line editor server.

This is a list of individual command-line arguments, not a shell string.
It is intentionally nil until a supported Monad server is configured."
  :type '(repeat string)
  :group 'monad-process)

(defcustom monad-process-max-frame-bytes (* 4 1024 1024)
  "Maximum bytes retained while waiting for one JSON response line."
  :type 'integer
  :group 'monad-process)

(defvar-local monad-process--process nil
  "Editor server process owned by this source buffer.")

(defvar-local monad-process-notification-functions nil
  "Functions called with METHOD and PARAMS for unsolicited JSON events.

The hook runs in the original Monad source buffer, not the process
buffer.  Notification handlers must validate all source ranges.")

;;; JSON Conversion

(defun monad-process--json-normalize (value)
  "Convert Lisp VALUE to a safe JSON-serializable representation.

Keyword plists become objects, proper lists and dotted pairs become
arrays, and nil becomes JSON null.  This prevents accidental printing
of compiler request arguments as Lisp code."
  (cond
   ((null value) :null)
   ((and (consp value) (keywordp (car value)))
    (let ((table (make-hash-table :test #'equal)))
      (while value
        (unless (and (keywordp (car value)) (consp (cdr value)))
          (error "Malformed Monad JSON parameter plist"))
        (puthash (substring (symbol-name (pop value)) 1)
                 (monad-process--json-normalize (pop value)) table))
      table))
   ((consp value)
    (if (proper-list-p value)
        (vconcat (mapcar #'monad-process--json-normalize value))
      (vector (monad-process--json-normalize (car value))
              (monad-process--json-normalize (cdr value)))))
   ((vectorp value)
    (vconcat (mapcar #'monad-process--json-normalize value)))
   ((and (symbolp value) (not (memq value '(t :null :false))))
    (symbol-name value))
   (t value)))

(defun monad-process--encode (request)
  "Encode interaction REQUEST as one UTF-8 JSON line."
  (let ((object (make-hash-table :test #'equal)))
    (puthash "id" (plist-get request :id) object)
    (puthash "method" (symbol-name (plist-get request :kind)) object)
    (puthash "params"
             (monad-process--json-normalize (plist-get request :payload))
             object)
    (concat (json-serialize object) "\n")))

;;; Process State and Incoming Lines

(defun monad-process--log (format-string &rest arguments)
  "Append FORMAT-STRING and ARGUMENTS to the transport diagnostics log."
  (with-current-buffer (get-buffer-create " *Monad transport diagnostics*")
    (goto-char (point-max))
    (insert (apply #'format format-string arguments) "\n")))

(defun monad-process--deliver (process line)
  "Dispatch one JSON LINE received from PROCESS."
  (condition-case err
      (let* ((message (json-parse-string
                       line :object-type 'plist :array-type 'list
                       :null-object nil :false-object nil))
             (id (plist-get message :id))
             (pending (process-get process 'monad-process-pending))
             (source (process-get process 'monad-process-source)))
        (cond
         ((and (integerp id) (gethash id pending))
          (let ((complete (gethash id pending)))
            (remhash id pending)
            (if (plist-member message :error)
                (funcall complete 'error (plist-get message :error))
              (if (plist-member message :result)
                  (funcall complete 'ok (plist-get message :result))
                (funcall complete 'error "Malformed response: missing result")))))
         ((plist-member message :id)
          (monad-process--log "Ignoring unknown response ID: %S" id))
         ((and (stringp (plist-get message :method))
               (buffer-live-p source))
          (with-current-buffer source
            (run-hook-with-args
             'monad-process-notification-functions
             (plist-get message :method) (plist-get message :params))))
         (t (monad-process--log "Ignoring unrecognized server event"))))
    (error
     (monad-process--log "Invalid compiler message: %s" (error-message-string err)))))

(defun monad-process--filter (process chunk)
  "Feed UTF-8 CHUNK from PROCESS into a bounded JSON-lines decoder.

If an incomplete frame exceeds `monad-process-max-frame-bytes', discard
all of its following fragments up to the *next newline*.  Without this
resynchronization, a malicious or malformed server could smuggle a second
valid-looking response in the truncated tail of the discarded frame."
  (let* ((combined (concat (or (process-get process 'monad-process-incoming) "")
                           chunk))
         (discarding (process-get process 'monad-process-discarding))
         (start 0))
    (while (string-match "\n" combined start)
      (let* ((end (match-beginning 0))
             (next (match-end 0))
             (line (string-trim-right (substring combined start end) "\r")))
        ;; Preserve match offsets: the trim operation can replace match data.
        (setq start next)
        (cond
         (discarding
          (setq discarding nil))
         ((> (string-bytes line) monad-process-max-frame-bytes)
          (monad-process--log "Oversized compiler response line dropped"))
         ((not (string-empty-p line))
          (monad-process--deliver process line)))))
    (let ((remainder (substring combined start)))
      (cond
       (discarding
        (process-put process 'monad-process-incoming ""))
       ((> (string-bytes remainder) monad-process-max-frame-bytes)
        (setq discarding t)
        (process-put process 'monad-process-incoming "")
        (monad-process--log "Oversized compiler response dropped"))
       (t
        (process-put process 'monad-process-incoming remainder))))
    (process-put process 'monad-process-discarding discarding)))

(defun monad-process--sentinel (process event)
  "Handle PROCESS termination with descriptive EVENT and no stale sessions."
  (unless (process-live-p process)
    (let ((source (process-get process 'monad-process-source))
          (pending (process-get process 'monad-process-pending)))
      (when (buffer-live-p source)
        (with-current-buffer source
          (when (eq monad-process--process process)
            (setq monad-process--process nil
                  monad-interaction-backend nil)
            (monad-interaction-reset)
            (remove-hook 'kill-buffer-hook #'monad-process-stop t))))
      (when (hash-table-p pending)
        (clrhash pending))
      (when-let* ((transport-buffer (process-buffer process)))
        (when (buffer-live-p transport-buffer)
          (kill-buffer transport-buffer)))
      (monad-process--log "Monad editor server stopped: %s"
                          (string-trim event))
      (message "Monad editor server stopped: %s" (string-trim event)))))

;;; Lifecycle

(defun monad-process--command (command)
  "Validate COMMAND as a process argument list and return it."
  (unless (and (consp command)
               (cl-every (lambda (value)
                           (and (stringp value) (not (string-empty-p value))))
                         command))
    (user-error "Configure a Monad JSON editor server command first"))
  (unless (or (executable-find (car command))
              (file-executable-p (car command)))
    (user-error "Monad editor server executable not found: %s" (car command)))
  command)

(defun monad-process-connect (&optional command)
  "Connect this Monad buffer to a JSON-line editor server via COMMAND.

COMMAND defaults to `monad-process-command'.  The server is not started
unless this command is called explicitly.  The process receives JSON
requests only if it implements the documented opt-in protocol."
  (interactive)
  (unless (derived-mode-p 'monad-mode)
    (user-error "Monad editor transport requires monad-mode"))
  (when (and (processp monad-process--process)
             (process-live-p monad-process--process))
    (user-error "Monad editor server is already connected"))
  (let ((args (monad-process--command (or command monad-process-command)))
        (source (current-buffer)))
    (setq monad-process--process
          (make-process
           :name (format "monad-editor-%s" (buffer-name source))
           :buffer (generate-new-buffer " *Monad editor transport*")
           :command args
           :coding 'utf-8-unix
           :connection-type 'pipe
           :filter #'monad-process--filter
           :sentinel #'monad-process--sentinel
           :noquery t))
    (process-put monad-process--process 'monad-process-source source)
    (process-put monad-process--process 'monad-process-pending
                 (make-hash-table :test #'eql))
    (process-put monad-process--process 'monad-process-incoming "")
    (process-put monad-process--process 'monad-process-discarding nil)
    (setq-local monad-interaction-backend #'monad-process-send)
    (add-hook 'kill-buffer-hook #'monad-process-stop nil t)
    monad-process--process))

(defun monad-process-send (request complete)
  "Send REQUEST to the active server and register COMPLETE callback."
  (unless (and (processp monad-process--process)
               (process-live-p monad-process--process))
    (user-error "Monad editor server is not running"))
  (let* ((process monad-process--process)
         (pending (process-get process 'monad-process-pending))
         (id (plist-get request :id)))
    (unless (and (integerp id) (not (gethash id pending)))
      (error "Duplicate or invalid Monad request ID: %S" id))
    (puthash id complete pending)
    (condition-case err
        (process-send-string process (monad-process--encode request))
      (error
       (remhash id pending)
       (signal (car err) (cdr err))))))

(defun monad-process-stop ()
  "Disconnect this Monad source buffer and release its server process."
  (interactive)
  (let ((process monad-process--process))
    (setq monad-process--process nil)
    (when (eq monad-interaction-backend #'monad-process-send)
      (setq monad-interaction-backend nil))
    (remove-hook 'kill-buffer-hook #'monad-process-stop t)
    (monad-interaction-reset)
    (when (processp process)
      (process-put process 'monad-process-source nil)
      (let ((pending (process-get process 'monad-process-pending))
            (buffer (process-buffer process)))
        (when (hash-table-p pending)
          (clrhash pending))
        (when (process-live-p process)
          (delete-process process))
        (when (buffer-live-p buffer)
          (kill-buffer buffer))))))

;;; Package Registration

(provide 'monad-process)
;;; monad-process.el ends here
