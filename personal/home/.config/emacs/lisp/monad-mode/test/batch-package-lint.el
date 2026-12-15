;;; batch-package-lint.el --- Monad package entry-point lint -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Compatibility entry point for direct headless invocations.  All project
;; *.el files are now discovered recursively through `monad-doctor'.

;;; Code:

(require 'package)
(require 'monad-doctor)

;;; Execution

(condition-case err
    (kill-emacs (if (monad-doctor-run nil '(package-lint)) 0 1))
  (error
   (princ (format "[ERROR] Monad package-lint: %s\n"
                  (error-message-string err)))
   (kill-emacs 2)))

;;; batch-package-lint.el ends here
