;;; batch-doctor.el --- Headless recursive Monad quality gate -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Invoked by `make doctor'.  Fail closed when package-lint is unavailable
;; or any project Emacs Lisp file fails an inspection.

;;; Code:

(require 'package)
(require 'monad-doctor)

;;; Execution

(condition-case err
    (let* ((choice (getenv "MONAD_DOCTOR_CHECKS"))
           (checkers (monad-doctor-select-checkers choice)))
      (kill-emacs (if (monad-doctor-run nil checkers) 0 1)))
  (error
   (princ (format "[ERROR] Monad doctor: %s\n" (error-message-string err)))
   (kill-emacs 2)))

;;; batch-doctor.el ends here
