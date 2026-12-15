;;; monad-abbrevs.el --- Optional Monad source templates -*- lexical-binding: t; -*-
;; SPDX-License-Identifier: MIT
;; Adapted from agda2-abbrevs.el (Agda 2.8.0.2), copyright Agda contributors.
;; Original source: https://github.com/agda/agda

;;; Commentary:

;; Optional source templates, adapted from Agda for Monad.  Abbreviations
;; remain opt-in and never modify the global abbrev table.

;;; Code:

;;; Source Templates

(require 'skeleton)

(defvar monad-mode-abbrev-table)

(define-skeleton monad-abbrevs-module
  "Inserts a module header template."
  nil
  "module " _ " where\n")

(define-skeleton monad-abbrevs-data
  "Inserts a data template."
  nil
  "data " _ " : Set where\n")

(define-skeleton monad-abbrevs-record
  "Inserts a record type template."
  nil
  "record " _ " : Set where\n"
  "  field\n")

(define-skeleton monad-abbrevs-record-value
  "Inserts a record value template."
  nil
  "record {" _ "}")

(define-skeleton monad-abbrevs-using
  "Inserts a using template."
  nil
  "using (" _ ")")

(define-skeleton monad-abbrevs-hiding
  "Inserts a hiding template."
  nil
  "hiding (" _ ")")

(define-skeleton monad-abbrevs-renaming
  "Inserts a renaming template."
  nil
  "renaming (" _ " to " _ ")")

(define-skeleton monad-abbrevs-forall
  "Inserts a forall template."
  nil
  "∀ {" _ "} ")

(define-skeleton monad-abbrevs-code-block
  "Insert the Monad source section heading."
  nil
  ";;; Code:\n" _ "\n")

;;; Opt-In Abbreviations

(defconst monad-abbrevs-defaults
  '(("m"   "" monad-abbrevs-module)
    ("d"   "" monad-abbrevs-data)
    ("c"   "" monad-abbrevs-code-block)
    ("re"  "" monad-abbrevs-record)
    ("rec" "" monad-abbrevs-record-value)
    ("u"   "" monad-abbrevs-using)
    ("h"   "" monad-abbrevs-hiding)
    ("r"   "" monad-abbrevs-renaming)
    ("w"   "where\n")
    ("f"   "" monad-abbrevs-forall)
    ("i"   "import "))
  "Opt-in abbreviations adapted to Monad's declaration syntax.")

(defun monad-abbrevs-install ()
  "Install standard Monad abbreviations without overwriting user entries.

This modifies only `monad-mode-abbrev-table', not the global table.
Expansion hooks run the matching skeleton command.  Calling this
function more than once preserves prior user customizations."
  (interactive)
  (unless (boundp 'monad-mode-abbrev-table)
    (user-error "Load monad-mode before installing Monad abbreviations"))
  (dolist (spec monad-abbrevs-defaults)
    (pcase-let ((`(,name ,expansion . ,rest) spec))
      (unless (abbrev-expansion name monad-mode-abbrev-table)
        (define-abbrev monad-mode-abbrev-table name expansion (car rest)
          :system t)))))

;;; Package Registration

(provide 'monad-abbrevs)
;;; monad-abbrevs.el ends here
