;;; monad-doctor.el --- Recursive quality checks for Monad -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Shared functions for the headless `make doctor' quality gate.  Checkdoc
;; covers every project-owned Emacs Lisp source, including nested tests and
;; benchmarks.  Package-lint checks the single distributable entry point.
;; The external package installation directory is excluded from discovery.
;;
;; This library does not execute any checks at load time, so ERT can test
;; file discovery without requiring an installed package-lint.

;;; Code:

(require 'cl-lib)
(require 'checkdoc)
(require 'subr-x)

(declare-function package-lint-current-buffer "package-lint" ())
(declare-function package-lint-buffer "package-lint" ())

;;; Check Selection

(defun monad-doctor-select-checkers (&optional choice)
  "Parse CHOICE into the explicit recursive checkers to run.

Nil, an empty string and `all' select both quality gates.  Unknown
values fail closed instead of accidentally disabling any check."
  (cond
   ((member choice '(nil "" "all")) '(checkdoc package-lint))
   ((equal choice "checkdoc") '(checkdoc))
   ((equal choice "package-lint") '(package-lint))
   (t (user-error "Unknown MONAD_DOCTOR_CHECKS: %s" choice))))

;;; Project File Discovery

(defun monad-doctor-files (&optional root)
  "Find all project-owned .el files recursively under ROOT.

ROOT defaults to `default-directory'.  Paths are returned absolute,
lexicographically ordered, and never include the .git or .packages trees."
  (let ((directory (file-name-as-directory
                    (expand-file-name (or root default-directory)))))
    (sort (directory-files-recursively
           directory "\\.el\\'" nil
           (lambda (subdirectory)
             (not (member (file-name-nondirectory subdirectory)
                          '(".git" ".packages" ".build")))))
          #'string<)))

;;; Reporting

(defun monad-doctor--relative-name (file root)
  "Format FILE relative to ROOT for actionable diagnostics."
  (file-relative-name file root))

(defun monad-doctor--log (format-string &rest args)
  "Write a diagnostic line using FORMAT-STRING and ARGS."
  (princ (concat (apply #'format format-string args) "\n")))

(defun monad-doctor--trace (checker file error-data)
  "Log CHECKER failure for FILE and its backtrace from ERROR-DATA."
  (monad-doctor--log "       %s:1:1: %s crashed: %s"
                     file checker (error-message-string error-data))
  (when (fboundp 'backtrace)
    (condition-case err
        (let ((trace (with-output-to-string (backtrace))))
          (when (and (stringp trace) (not (string-empty-p trace)))
            (monad-doctor--log "       TRACE %s: %s" checker trace)))
      (error
       (monad-doctor--log "       TRACE unavailable: %s"
                          (error-message-string err))))))

;;; Checkdoc

(defun monad-doctor--checkdoc-file (file)
  "Run `checkdoc-current-buffer' on FILE and return its diagnostic lines."
  (with-current-buffer (find-file-noselect file)
    (let* ((checkdoc-diagnostic-buffer " *Monad doctor Checkdoc*")
           (checkdoc-pending-errors nil)
           (checkdoc-autofix-flag 'never)
           (checkdoc-generate-compile-warnings-flag t)
           (checkdoc-spellcheck-documentation-flag nil)
           (diagnostics (get-buffer-create checkdoc-diagnostic-buffer)))
      (unwind-protect
          (progn
            (with-current-buffer diagnostics
              (erase-buffer))
            (emacs-lisp-mode)
            (checkdoc-current-buffer t)
            (with-current-buffer diagnostics
              (cl-remove-if-not
               (lambda (line)
                 (string-match-p ":[0-9]+:" line))
               (split-string (buffer-string) "\n" t))))
        (kill-buffer diagnostics)))))

;;; Package Lint

(defun monad-doctor--package-lint-file (file)
  "Run `package-lint-current-buffer' on package entry point FILE.

Run the requested interactive command, then obtain structured issues for
concise output and a reliable exit status."
  (with-current-buffer (find-file-noselect file)
    (emacs-lisp-mode)
    (package-lint-current-buffer)
    (package-lint-buffer)))

;;; Complete Project Inspection

(defun monad-doctor--package-lint-available-p ()
  "Return non-nil if the external package-lint checker can be loaded."
  (require 'package-lint nil t))

(defun monad-doctor-run (&optional root checkers)
  "Run CHECKERS on project Emacs Lisp files under ROOT.

CHECKERS defaults to both `checkdoc' and `package-lint'.  Return
non-nil only if all files were checked and no issue or checker error
occurred.  Checkdoc runs on every discovered file; package-lint runs
on the root `monad-mode.el' package entry point.  An absent requested
checker or package entry point is an error, not a skip."
  (let ((selected (or checkers '(checkdoc package-lint))))
    (unless (and selected
                 (cl-every (lambda (checker)
                             (memq checker '(checkdoc package-lint)))
                           selected))
      (user-error "Unknown Monad doctor checker: %S" selected)))
  (let* ((directory (file-name-as-directory
                     (expand-file-name (or root default-directory))))
         (files (monad-doctor-files directory))
         (package-file (expand-file-name "monad-mode.el" directory))
         (passed 0)
         (failed 0)
         (total-checkdoc 0)
         (total-lint 0)
         (package-lint-done nil)
         (selected (or checkers '(checkdoc package-lint)))
         (lint-available (or (not (memq 'package-lint selected))
                             (monad-doctor--package-lint-available-p))))
    (monad-doctor--log "")
    (monad-doctor--log "===============================================================")
    (monad-doctor--log " MONAD DOCTOR  |  %s" selected)
    (monad-doctor--log "===============================================================")
    (monad-doctor--log "Project: %s" directory)
    (monad-doctor--log "Files:   %d (all project-owned *.el, recursively)" (length files))
    (monad-doctor--log "")
    (dolist (file files)
      (let ((name (monad-doctor--relative-name file directory))
            (checkdoc-issues nil)
            (package-issues nil)
            (checker-errors nil))
        (when (memq 'checkdoc selected)
          (condition-case err
              (setq checkdoc-issues (monad-doctor--checkdoc-file file))
            (error
             (monad-doctor--trace "Checkdoc" name err)
             (push (format "Checkdoc crashed: %s" (error-message-string err))
                   checker-errors))))
        (when (and (memq 'package-lint selected)
                   (equal file package-file))
          (setq package-lint-done t)
          (if (not lint-available)
              (push "package-lint unavailable; run `make bootstrap'" checker-errors)
            (condition-case err
                (setq package-issues (monad-doctor--package-lint-file file))
              (error
               (monad-doctor--trace "package-lint" name err)
               (push (format "package-lint crashed: %s" (error-message-string err))
                     checker-errors)))))
        (cl-incf total-checkdoc (length checkdoc-issues))
        (cl-incf total-lint (length package-issues))
        (if (or checkdoc-issues package-issues checker-errors)
            (progn
              (cl-incf failed)
              (monad-doctor--log "[FAIL] %s  (%d checkdoc, %d package-lint)"
                                 name (length checkdoc-issues)
                                 (length package-issues))
              (dolist (entry checkdoc-issues)
                (monad-doctor--log "       checkdoc: %s" entry))
              (dolist (entry package-issues)
                (if (and (listp entry) (= (length entry) 4)
                         (integerp (nth 0 entry))
                         (integerp (nth 1 entry)))
                    (monad-doctor--log "       %s:%d:%d: %s: %s"
                                       name (nth 0 entry) (nth 1 entry)
                                       (nth 2 entry) (nth 3 entry))
                  (monad-doctor--log "       package-lint: %S" entry)))
              (dolist (message-text checker-errors)
                (monad-doctor--log "       ERROR: %s" message-text)))
          (cl-incf passed)
          (monad-doctor--log "[ OK ] %s" name))))
    (when (and (memq 'package-lint selected)
               (not package-lint-done))
      (cl-incf failed)
      (monad-doctor--log "[FAIL] monad-mode.el  (0 checkdoc, 0 package-lint)")
      (monad-doctor--log "       ERROR: package entry point not found: %s"
                         package-file))
    (monad-doctor--log "")
    (monad-doctor--log "---------------------------------------------------------------")
    (monad-doctor--log " Files: %d passed / %d failed | Checkdoc: %d | package-lint: %d"
                       passed failed total-checkdoc total-lint)
    (monad-doctor--log "---------------------------------------------------------------")
    (and files (zerop failed))))

(provide 'monad-doctor)
;;; monad-doctor.el ends here
