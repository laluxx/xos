;;; monad-loader.el --- Early Monad file association and UTF-8 -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Adapt Agda's agda2.el early loader to Monad without touching the global
;; load-path or loading costly editor features at startup.  Emacs 29.1+
;; provides standard mode autoloading and Unicode handling.  This small
;; library is optional when installed using package.el, which generates
;; equivalent autoloads.  Requiring it explicitly is safe and idempotent.

;;; Code:

;;; File Handling

;;;###autoload
(autoload 'monad-mode "monad-mode"
  "Major mode for editing Monad source files." t)

;;;###autoload
(add-to-list 'auto-mode-alist '("\\.mon\\'" . monad-mode))

;;;###autoload
(modify-coding-system-alist 'file "\\.mon\\'" 'utf-8)

(provide 'monad-loader)
;;; monad-loader.el ends here
