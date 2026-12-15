;;; live-server.el --- Run live-server for current buffer -*- lexical-binding: t -*-

;; Copyright (C) 2025 Laluxx

;; Author: Laluxx
;; Version: 1.2.0
;; Package-Requires: ((emacs "25.1") (nerd-icons "0.0.1"))
;; Keywords: convenience, tools, web
;; URL: https://github.com/laluxx/live-server

;;; Commentary:

;; This package provides integration with live-server, allowing you to
;; start a live development server from the current buffer path.
;; The server will automatically cold reload connected browsers on files change.
;;
;; Features:
;; - Starts live-server in the current buffer's directory
;; - Automatically detects the server URL from output (supports both localhost and IP-based)
;; - Shows an icon in the mode-line when active
;; - Opens browser automatically when server is ready
;; - Cleans up process when buffer is killed
;; - Supports custom browser and port configuration

;;; Code:

(require 'nerd-icons)

(defgroup live-server nil
  "Run live-server for current buffer."
  :group 'tools
  :prefix "live-server-")

(defcustom live-server-executable "live-server"
  "Path to the live-server executable."
  :type 'string
  :group 'live-server)

(defcustom live-server-modeline-icon
  (nerd-icons-mdicon "nf-md-signal_variant")
  "Icon to display in the modeline when live-server is active."
  :type 'string
  :group 'live-server)

(defcustom live-server-icon-color (face-attribute 'success :foreground nil t)
  "Color of the live-server icon in the modeline.
Inherits from the 'success' face by default."
  :type '(choice (const :tag "Inherit from success face" nil)
                 (color :tag "Custom color"))
  :group 'live-server)

(defcustom live-server-open-in-new-window t
  "Whether to open the live-server URL in a new browser window."
  :type 'boolean
  :group 'live-server)

(defcustom live-server-browser "firefox"
  "Browser to use for opening the live-server URL.
If using Firefox with --new-window, the browser command will be used as-is.
For other browsers, `browse-url' function will be used."
  :type 'string
  :group 'live-server)

(defcustom live-server-port nil
  "Port to use for the live-server. If nil, live-server will choose a random port."
  :type '(choice (const :tag "Random port" nil)
                 (integer :tag "Specific port"))
  :group 'live-server)

(defcustom live-server-args nil
  "Additional arguments to pass to live-server."
  :type '(repeat string)
  :group 'live-server)

(defvar live-server--process nil
  "Hold the live-server process object.")

(defvar live-server--buffer nil
  "Buffer where live-server was started.")

(defvar live-server--url nil
  "URL of the running live-server instance.")

(defvar live-server--modeline-construct
  '(:eval
    (when (and live-server--process
               (eq (current-buffer) live-server--buffer))
      (propertize live-server-modeline-icon
                  'face `(:foreground ,live-server-icon-color :height 0.9)
                  'help-echo (format "live-server active\n%s" live-server--url)
                  'mouse-face 'mode-line-highlight
                  'local-map (let ((map (make-sparse-keymap)))
                               (define-key map [mode-line mouse-1] #'live-server-stop)
                               map)
                  'display '(raise -0.1))))
  "Mode-line construct for live-server indicator.")

;;;###autoload
(define-minor-mode live-server-mode
  "Toggle live-server mode.
When enabled, starts a live-server instance for the current buffer's directory."
  :lighter nil
  :global nil
  (if live-server-mode
      (live-server-start)
    (live-server-stop)))

;;;###autoload
(defun live-server-start ()
  "Start live-server for the current buffer's directory."
  (interactive)
  (if live-server--process
      (message "live-server is already running")
    (let* ((default-directory (live-server--get-buffer-directory))
           ;; Build command with arguments
           (command (live-server--build-command)))
      (setq live-server--process
            (make-process
             :name "live-server"
             :buffer "*live-server*"
             :command command
             :filter #'live-server--process-filter
             :sentinel #'live-server--process-sentinel))
      (setq live-server--buffer (current-buffer))
      (setq live-server--url nil)
      (live-server--update-modeline 'add)
      (message "Started live-server in %s" default-directory))))

;;;###autoload
(defun live-server-stop ()
  "Stop the running live-server process."
  (interactive)
  (when live-server--process
    (delete-process live-server--process)
    (setq live-server--process nil)
    (setq live-server--buffer nil)
    (setq live-server--url nil)
    (live-server--update-modeline 'remove)
    (message "Stopped live-server")))

;;;###autoload
(defun live-server-restart ()
  "Restart the live-server process."
  (interactive)
  (when live-server--process
    (live-server-stop)
    (live-server-start)))

(defun live-server--get-buffer-directory ()
  "Get the directory of the current buffer."
  (if buffer-file-name
      (file-name-directory buffer-file-name)
    default-directory))

(defun live-server--build-command ()
  "Build the command list for live-server."
  (let ((cmd (list live-server-executable)))
    ;; Add port if specified
    (when live-server-port
      (setq cmd (append cmd (list "--port" (number-to-string live-server-port)))))
    ;; Always use the directory, never pass the filename
    ;; (some live-server implementations treat filename as directory root)
    cmd))

(defun live-server--extract-url (string)
  "Extract the server URL from the output STRING.
Supports both localhost and IP-based URLs."
  (cond
   ;; Match URL from the Rust live-server output (IP-based)
   ((string-match "Listening on \\(http://[^/\n]+\\)" string)
    (match-string 1 string))
   ;; Match URL from Node.js live-server output (localhost)
   ((string-match "Server ready:? \\(http://localhost:[0-9]+\\)" string)
    (match-string 1 string))
   ((string-match "Server started:? \\(http://localhost:[0-9]+\\)" string)
    (match-string 1 string))
   ;; Fallback to localhost:8080 if nothing else matches
   (t nil)))

(defun live-server--process-filter (proc string)
  "Filter function for the live-server process PROC with output STRING."
  ;; Insert output into process buffer
  (when (buffer-live-p (process-buffer proc))
    (with-current-buffer (process-buffer proc)
      (let ((moving (= (point) (process-mark proc))))
        (save-excursion
          (goto-char (process-mark proc))
          (insert string)
          (set-marker (process-mark proc) (point)))
        (if moving (goto-char (process-mark proc))))))

  ;; Try to extract URL from output
  (unless live-server--url
    (let ((url (live-server--extract-url string)))
      (when url
        (setq live-server--url url)
        ;; Open browser once URL is detected
        (when live-server-open-in-new-window
          (live-server--open-browser url))))))

(defun live-server--process-sentinel (proc event)
  "Sentinel for the live-server process PROC with EVENT."
  (when (memq (process-status proc) '(exit signal))
    (setq live-server--process nil)
    (setq live-server--buffer nil)
    (setq live-server--url nil)
    (live-server--update-modeline 'remove)
    (message "live-server process ended: %s" (string-trim event))))

(defun live-server--open-browser (url)
  "Open URL in browser according to configuration."
  (cond
   ;; Firefox with new window
   ((and (string= live-server-browser "firefox")
         live-server-open-in-new-window)
    (start-process "firefox" nil "firefox" "--new-window" url))
   ;; Default browser behavior
   (t
    (browse-url url))))

(defun live-server--update-modeline (action)
  "Update the modeline to reflect the current live-server status.
ACTION can be 'add or 'remove."
  (pcase action
    ('add
     (unless (member live-server--modeline-construct mode-line-format)
       ;; Add after the mode-name or at the end
       (let* ((pos (or (cl-position 'mode-name mode-line-format)
                       (length mode-line-format)))
              (before (seq-take mode-line-format (min (1+ pos) (length mode-line-format))))
              (after (seq-drop mode-line-format (min (1+ pos) (length mode-line-format)))))
         (setq mode-line-format
               (append before
                       (list live-server--modeline-construct)
                       after)))))
    ('remove
     (setq mode-line-format
           (remove live-server--modeline-construct mode-line-format))))
  (force-mode-line-update t))

(defun live-server--kill-buffer-hook ()
  "Hook to stop live-server when the buffer it was started from is killed."
  (when (and live-server--process
             (eq (current-buffer) live-server--buffer))
    (live-server-stop)))

;;;###autoload
(defun live-server-open-in-browser ()
  "Open the live-server URL in browser.
If the URL hasn't been detected yet, try to open the default localhost:8080."
  (interactive)
  (if live-server--url
      (live-server--open-browser live-server--url)
    (message "Waiting for live-server to start...")
    (let ((default-url (format "http://localhost:%s"
                               (or live-server-port 8080))))
      (live-server--open-browser default-url))))

;; Add hooks
(add-hook 'kill-buffer-hook #'live-server--kill-buffer-hook)
(add-hook 'kill-emacs-hook #'live-server-stop)

(provide 'live-server)

;;; live-server.el ends here
