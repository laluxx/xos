;;; eplay.el --- Play audio files via mpv -*- lexical-binding: t -*-

;; Author: Laluxx
;; Version: 0.1.0
;; Package-Requires: ((emacs "27.1"))
;; Keywords: multimedia, audio, mpv
;; URL: https://github.com/laluxx/eplay

;; This file is not part of GNU Emacs.

;;
;; This program is free software; you can redistribute it and/or modify
;; it under the terms of the GNU General Public License as published by
;; the Free Software Foundation, either version 3 of the License, or
;; (at your option) any later version.
;;
;; This program is distributed in the hope that it will be useful,
;; but WITHOUT ANY WARRANTY; without even the implied warranty of
;; MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
;; GNU General Public License for more details.
;;
;; You should have received a copy of the GNU General Public License
;; along with this program.  If not, see <https://www.gnu.org/licenses/>.
;;

;;; Commentary:

;; eplay provides seamless audio playback within Emacs using mpv as a backend.
;; When you open an audio file, eplay intercepts it, plays it via mpv in the
;; background, and displays a live progress bar in the modeline — all without
;; leaving Emacs or spawning a GUI window.
;;
;; Features:
;;   - Plays audio files automatically when opened via find-file or Dired
;;   - Live modeline progress bar with elapsed/total time
;;   - Pause/resume and stop controls
;;   - Seamless track switching (stops old track when new one starts)
;;   - Skips Emacs large-file warnings for audio files
;;   - Returns to the originating Dired directory after playing
;;
;; Requirements:
;;   - mpv      (audio playback backend)
;;   - socat    (IPC communication with mpv socket)
;;
;; Usage:
;;   (require 'eplay)
;;   (eplay-mode 1)
;;
;; Or with use-package:
;;   (use-package eplay
;;     :hook (after-init . eplay-mode))
;;
;; Keybindings (when eplay-mode is active):
;;   C-c e p   Toggle pause/resume
;;   C-c e s   Stop playback
;;   C-c e f   Play a file interactively

;;; TODO [0/1]
;; - [ ] Drop the socat dependency, we should render the progress-bar ourself.

;;; Code:

(defgroup eplay nil
  "Audio playback in Emacs via mpv."
  :group 'multimedia
  :prefix "eplay-")

;;; Customization

(defcustom eplay-audio-extensions
  '("mp3" "flac" "ogg" "wav" "m4a" "opus" "aac" "wma" "ape" "wv")
  "List of file extensions treated as audio files by eplay."
  :type '(repeat string)
  :group 'eplay)

(defcustom eplay-mpv-socket
  "/tmp/eplay-mpv-socket"
  "Path to the mpv IPC socket file."
  :type 'string
  :group 'eplay)

(defcustom eplay-progress-bar-width
  20
  "Width of the progress bar displayed in the modeline."
  :type 'integer
  :group 'eplay)

(defcustom eplay-progress-bar-filled-char
  ?█
  "Character used for the filled portion of the progress bar."
  :type 'character
  :group 'eplay)

(defcustom eplay-progress-bar-empty-char
  ?░
  "Character used for the empty portion of the progress bar."
  :type 'character
  :group 'eplay)

(defcustom eplay-icon-playing
  "▶"
  "Icon shown in the modeline when audio is playing."
  :type 'string
  :group 'eplay)

(defcustom eplay-icon-paused
  "⏸"
  "Icon shown in the modeline when audio is paused."
  :type 'string
  :group 'eplay)

(defcustom eplay-socket-warmup-delay
  0.8
  "Seconds to wait after launching mpv before polling the IPC socket.
mpv needs a moment to create the socket before eplay can query it."
  :type 'number
  :group 'eplay)

(defcustom eplay-poll-interval
  1
  "Seconds between modeline updates during playback."
  :type 'number
  :group 'eplay)

;;; Internal state

(defvar eplay--timer nil
  "Timer used to poll mpv for playback position.")

(defvar eplay--current-file nil
  "Path of the currently playing audio file.")

(defvar eplay--modeline-status ""
  "String displayed in the modeline showing playback status.")

(defconst eplay--process-name "eplay-mpv"
  "Name of the mpv Emacs process.")

(defconst eplay--buffer-name "*eplay-mpv*"
  "Name of the mpv process buffer.")

;;; IPC helpers

(defun eplay--mpv-query (property)
  "Query mpv for PROPERTY via the IPC socket.
Returns the raw value string or nil if mpv is unreachable."
  (let ((result (shell-command-to-string
                 (format "echo '{\"command\": [\"get_property\", \"%s\"]}' | socat - %s 2>/dev/null"
                         property
                         (shell-quote-argument eplay-mpv-socket)))))
    (when (string-match "\"data\":\\([^,}]+\\)" result)
      (match-string 1 result))))

(defun eplay--mpv-command (command)
  "Send a raw JSON COMMAND string to the mpv IPC socket."
  (shell-command
   (format "echo '%s' | socat - %s 2>/dev/null"
           command
           (shell-quote-argument eplay-mpv-socket))))

;;; Formatting

(defun eplay--format-time (seconds)
  "Format a number of SECONDS as a mm:ss string."
  (when seconds
    (let* ((s (round (string-to-number seconds)))
           (m (/ s 60))
           (s (% s 60)))
      (format "%02d:%02d" m s))))

(defun eplay--format-progress-bar (fraction)
  "Return a progress bar string representing FRACTION (0.0 to 1.0)."
  (let* ((filled (round (* fraction eplay-progress-bar-width)))
         (filled (max 0 (min filled eplay-progress-bar-width)))
         (empty  (- eplay-progress-bar-width filled)))
    (concat (make-string filled eplay-progress-bar-filled-char)
            (make-string empty  eplay-progress-bar-empty-char))))

;;; Modeline

(defun eplay--update-modeline ()
  "Poll mpv and refresh the modeline status string."
  (let ((pos    (eplay--mpv-query "time-pos"))
        (dur    (eplay--mpv-query "duration"))
        (paused (eplay--mpv-query "pause")))
    (if (and pos dur)
        (let* ((pos-n (string-to-number pos))
               (dur-n (string-to-number dur))
               (pct   (if (> dur-n 0) (/ pos-n dur-n) 0))
               (bar   (eplay--format-progress-bar pct))
               (icon  (if (equal paused "true") eplay-icon-paused eplay-icon-playing))
               (name  (if eplay--current-file
                          (file-name-nondirectory eplay--current-file)
                        "")))
          (setq eplay--modeline-status
                (format " %s %s [%s] %s/%s "
                        icon name bar
                        (eplay--format-time pos)
                        (eplay--format-time dur))))
      ;; mpv is no longer reachable — playback finished
      (setq eplay--modeline-status "")
      (eplay--stop-timer))
    (force-mode-line-update t)))

(defun eplay--start-timer ()
  "Start polling mpv to update the modeline."
  (unless eplay--timer
    (setq eplay--timer
          (run-at-time 0 eplay-poll-interval #'eplay--update-modeline))))

(defun eplay--stop-timer ()
  "Stop the modeline polling timer."
  (when eplay--timer
    (cancel-timer eplay--timer)
    (setq eplay--timer nil)))

(defun eplay--active-window-p ()
  "Return non-nil if the current window is the active (selected) window."
  (eq (selected-window) (old-selected-window)))

(defun eplay--modeline-item ()
  "Return the modeline item for eplay, shown only in the active window."
  '(:eval (when (eplay--active-window-p)
            eplay--modeline-status)))

;;; Playback

(defun eplay-play (file)
  "Play audio FILE using mpv in the background.
Stops any currently playing audio first."
  (interactive (list (read-file-name "Play audio: " nil nil t)))
  (unless (eplay--audio-file-p file)
    (user-error "eplay: Not a recognised audio file: %s" file))
  (eplay-stop)
  (setq eplay--current-file file)
  (start-process eplay--process-name eplay--buffer-name
                 "mpv"
                 "--no-video"
                 (concat "--input-ipc-server=" eplay-mpv-socket)
                 (expand-file-name file))
  (run-at-time eplay-socket-warmup-delay nil #'eplay--start-timer)
  (message "eplay: playing %s" (file-name-nondirectory file)))

(defun eplay-stop ()
  "Stop audio playback."
  (interactive)
  (eplay--stop-timer)
  (when (get-process eplay--process-name)
    (delete-process eplay--process-name))
  (setq eplay--modeline-status "")
  (force-mode-line-update t))

(defun eplay-pause-toggle ()
  "Toggle pause/resume for the current audio."
  (interactive)
  (eplay--mpv-command "{\"command\": [\"cycle\", \"pause\"]}"))

;;; File handler

(defun eplay--audio-file-p (file)
  "Return non-nil if FILE has a recognised audio extension."
  (when file
    (member (downcase (or (file-name-extension file) ""))
            eplay-audio-extensions)))

(defun eplay--find-file-handler ()
  "Play audio files automatically when opened via `find-file'."
  (when (and buffer-file-name
             (eplay--audio-file-p buffer-file-name))
    (let ((dir  (file-name-directory buffer-file-name))
          (file buffer-file-name))
      (eplay-play file)
      (kill-buffer)
      (dired dir))))

;;; Large-file bypass

(defun eplay--abort-if-file-too-large-advice (orig-fun size op-type filename &optional offer-raw)
  "Suppress the large-file warning for audio files.
Calls ORIG-FUN with SIZE, OP-TYPE, FILENAME, OFFER-RAW for non-audio files."
  (unless (eplay--audio-file-p filename)
    (funcall orig-fun size op-type filename offer-raw)))

;;; Minor mode

(defvar eplay-mode-map
  (let ((map (make-sparse-keymap)))
    (define-key map (kbd "C-c C-e p") #'eplay-pause-toggle)
    (define-key map (kbd "C-c C-e s") #'eplay-stop)
    (define-key map (kbd "C-c C-e f") #'eplay-play)
    map)
  "Keymap for `eplay-mode'.")

;;;###autoload
(define-minor-mode eplay-mode
  "Global minor mode for audio playback via mpv.

When enabled, opening an audio file automatically plays it through
mpv and shows a live progress bar in the modeline.

\\{eplay-mode-map}"
  :global t
  :lighter " eplay"
  :keymap eplay-mode-map
  :group 'eplay
  (if eplay-mode
      (progn
        (add-hook 'find-file-hook #'eplay--find-file-handler)
        (advice-add 'abort-if-file-too-large
                    :around #'eplay--abort-if-file-too-large-advice)
        (unless (member (eplay--modeline-item) global-mode-string)
          (add-to-list 'global-mode-string (eplay--modeline-item) t)))
    (remove-hook 'find-file-hook #'eplay--find-file-handler)
    (advice-remove 'abort-if-file-too-large
                   #'eplay--abort-if-file-too-large-advice)
    (setq global-mode-string
          (delete (eplay--modeline-item) global-mode-string))
    (eplay-stop)))

(provide 'eplay)

;;; eplay.el ends here
