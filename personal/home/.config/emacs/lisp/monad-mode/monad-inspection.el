;;; monad-inspection.el --- Global Agda-style inspection for Monad -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Translate Agda2's information commands into compiler-neutral Monad
;; requests: goals, constraints, module contents, scope explanations,
;; version inspection and proof search.  Compiler functionality is not
;; simulated: every command uses the explicit interaction backend.  Toggle
;; state changes only when acknowledged by the backend, so a failed request
;; cannot leave the editor displaying an option the compiler never applied.

;;; Code:

(require 'monad-interaction)

;;; Buffer-Local Compiler Presentation Options

(defvar-local monad-inspection-show-implicit nil
  "Whether the connected Monad server shows implicit arguments.")

(defvar-local monad-inspection-show-irrelevant nil
  "Whether the connected Monad server shows irrelevant arguments.")

;;; Request Helpers

(defun monad-inspection--send (kind payload title)
  "Send request KIND with PAYLOAD and display its response under TITLE."
  (monad-interaction-submit
   kind payload (monad-interaction--info-callback title)))

(defun monad-inspection--set-option (name variable)
  "Ask the backend to toggle option NAME stored in VARIABLE.

Commit the buffer-local option only after a successful backend reply."
  (let ((source (current-buffer))
        (new-value (not (symbol-value variable))))
    (monad-interaction-submit
     'set-option (list :option name :enabled new-value)
     (lambda (status reply)
       (when (buffer-live-p source)
         (with-current-buffer source
           (if (eq status 'ok)
               (progn
                 (set (make-local-variable variable) new-value)
                 (message "Monad %s: %s" name (if new-value "on" "off")))
             (monad-interaction-show-info
              "Monad option change failed" (format "%s" reply)))))))))

;;; Global Inspection

(defun monad-inspection-show-goals ()
  "Request all open goals from the configured Monad compiler."
  (interactive)
  (monad-inspection--send 'show-goals nil "Monad open goals"))

(defun monad-inspection-show-constraints ()
  "Request the current unresolved Monad typechecking constraints."
  (interactive)
  (monad-inspection--send 'show-constraints nil "Monad constraints"))

(defun monad-inspection-module-contents ()
  "Request the public contents of the current Monad module."
  (interactive)
  (monad-inspection--send 'module-contents
                          (list :file buffer-file-name)
                          "Monad module contents"))

(defun monad-inspection-program-version ()
  "Request the connected Monad compiler's version information."
  (interactive)
  (monad-inspection--send 'program-version nil "Monad compiler version"))

(defun monad-inspection-search-about (query)
  "Request in-scope declarations related to QUERY."
  (interactive (list (read-string "Monad search about: ")))
  (monad-inspection--send 'search-about (list :query query)
                          "Monad search results"))

(defun monad-inspection-why-in-scope (name)
  "Ask why the Monad NAME is in lexical or module scope."
  (interactive (list (read-string "Monad symbol: "
                                  (thing-at-point 'symbol t))))
  (monad-inspection--send 'why-in-scope (list :name name)
                          "Monad scope explanation"))

;;; Presentation Controls

(defun monad-inspection-toggle-implicit ()
  "Toggle compiler display of implicit arguments after acknowledgment."
  (interactive)
  (monad-inspection--set-option "implicit-arguments"
                                 'monad-inspection-show-implicit))

(defun monad-inspection-toggle-irrelevant ()
  "Toggle compiler display of irrelevant arguments after acknowledgment."
  (interactive)
  (monad-inspection--set-option "irrelevant-arguments"
                                 'monad-inspection-show-irrelevant))

;;; Opt-in Keymap

(defvar-keymap monad-inspection-mode-map
  :doc "Global compiler inspection commands for Monad."
  "C-c C-i ?" #'monad-inspection-show-goals
  "C-c C-i =" #'monad-inspection-show-constraints
  "C-c C-i o" #'monad-inspection-module-contents
  "C-c C-i v" #'monad-inspection-program-version
  "C-c C-i z" #'monad-inspection-search-about
  "C-c C-i w" #'monad-inspection-why-in-scope
  "C-c C-i H" #'monad-inspection-toggle-implicit
  "C-c C-i I" #'monad-inspection-toggle-irrelevant)

;;;###autoload
(define-minor-mode monad-inspection-mode
  "Toggle compiler inspection tools for Monad source buffers.

This mode is opt-in and requires `monad-interaction-backend' for
requests.  It never configures an unverified Monad compiler protocol."
  :lighter " Inspect"
  :keymap monad-inspection-mode-map
  (when (and monad-inspection-mode
             (not (derived-mode-p 'monad-mode)))
    (setq monad-inspection-mode nil)
    (user-error "Monad inspection requires monad-mode")))

;;; Package Registration

(provide 'monad-inspection)
;;; monad-inspection.el ends here
