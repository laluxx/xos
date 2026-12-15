;;; monad-agda-menu.el --- Agda2-inspired editor menus for Monad -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Adapt Agda2's source and goal menus into an optional Monad menu.
;; Compiler-backed items are enabled only when an explicit interaction
;; backend exists, and proof actions additionally require a live goal at
;; point.  Menus dispatch to existing, independently tested modules.
;; Nothing is installed into `monad-mode-map' or the global menu bar.

;;; Code:

(require 'easymenu)
(require 'monad-navigation)
(require 'monad-goal-commands)
(require 'monad-inspection)
(require 'monad-process)

;;; Context Predicates

(defun monad-agda-menu--backend-ready-p ()
  "Return non-nil if this Monad source has an interaction backend."
  (and (derived-mode-p 'monad-mode)
       (functionp monad-interaction-backend)))

(defun monad-agda-menu--goal-ready-p ()
  "Return non-nil if a compiler-backed command has a goal at point."
  (and (monad-agda-menu--backend-ready-p)
       (monad-goals-at-point)
       t))

;;; Agda2 Command Menu

(defconst monad-agda-menu--spec
  '("Monad"
    ("Goals"
     ["Goal type" monad-goal-commands-type
      :active (monad-agda-menu--goal-ready-p)]
     ["Goal and context" monad-goal-commands-type-and-context
      :active (monad-agda-menu--goal-ready-p)]
     ["Give" monad-goal-commands-give
      :active (monad-agda-menu--goal-ready-p)]
     ["Refine" monad-goal-commands-refine
      :active (monad-agda-menu--goal-ready-p)]
     ["Case split" monad-goal-commands-case-split
      :active (monad-agda-menu--goal-ready-p)]
     ["Auto" monad-goal-commands-auto
      :active (monad-agda-menu--goal-ready-p)]
     ["Solve" monad-goal-commands-solve
      :active (monad-agda-menu--goal-ready-p)])
    ("Inspect"
     ["All goals" monad-inspection-show-goals
      :active (monad-agda-menu--backend-ready-p)]
     ["Constraints" monad-inspection-show-constraints
      :active (monad-agda-menu--backend-ready-p)]
     ["Module contents" monad-inspection-module-contents
      :active (monad-agda-menu--backend-ready-p)]
     ["Why in scope?" monad-inspection-why-in-scope
      :active (monad-agda-menu--backend-ready-p)]
     ["Search about" monad-inspection-search-about
      :active (monad-agda-menu--backend-ready-p)])
    ("Navigate"
     ["Go to definition" monad-navigation-goto-definition t]
     ["Go back" monad-navigation-go-back
      :active monad-navigation--history]
     ["Beginning of declaration"
      monad-navigation-beginning-of-declaration t]
     ["Local goal overview" monad-goals-overview
      :active (monad-goals--live)]
     ["Next goal" monad-goals-next
      :active (monad-goals--live)]
     ["Previous goal" monad-goals-previous
      :active (monad-goals--live)])
    ("Compiler"
     ["Connect to editor server" monad-process-connect
      :active (and (not (monad-agda-menu--backend-ready-p))
                   monad-process-command)]
     ["Disconnect editor server" monad-process-stop
      :active (and (processp monad-process--process)
                   (process-live-p monad-process--process))]
     ["Compiler version" monad-inspection-program-version
      :active (monad-agda-menu--backend-ready-p)])
    ("Edit"
     ["Show goal at point" monad-goals-show-info
      :active (monad-goals-at-point)]
     ["Clear goal overlays" monad-goals-clear
      :active (monad-goals--live)]
     ["Clear return history" monad-navigation-clear-history
      :active monad-navigation--history]))
  "Agda2-style menu with contextual compiler/goal availability.")

;;; Local Menu Installation

(defvar-keymap monad-agda-menu-mode-map
  :doc "Keymap containing the optional Monad proof-development menu.")

(easy-menu-define monad-agda-menu monad-agda-menu-mode-map
  "Agda2-inspired development menu for Monad buffers."
  monad-agda-menu--spec)

;;;###autoload
(define-minor-mode monad-agda-menu-mode
  "Display the optional Agda2-style Monad development menu."
  :lighter nil
  :keymap monad-agda-menu-mode-map
  (when (and monad-agda-menu-mode
             (not (derived-mode-p 'monad-mode)))
    (setq monad-agda-menu-mode nil)
    (user-error "Monad developer menu requires monad-mode")))

(provide 'monad-agda-menu)
;;; monad-agda-menu.el ends here
