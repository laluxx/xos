;;; monad-mode-pkg.el --- Monad package metadata -*- lexical-binding: t; no-byte-compile: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Dependency metadata adapted from agda2-mode-pkg.el.  Package installation
;; treats the optional extra highlighting integrations as optional runtime
;; features; no optional package is required to edit ordinary Monad code.

;;; Code:

(require 'package)

(define-package "monad-mode" "0.0.7"
  "Major mode and proof-development tools for the Monad language"
  '((emacs "29.1")))

;;; monad-mode-pkg.el ends here
