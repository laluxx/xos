;;; fuzzlaw-mode.el --- Major mode for fuzz-law spec files -*- lexical-binding: t; -*-

;; Author: Laluxx
;; Version: 0.1.0
;; Package-Requires: ((emacs "27.1"))
;; Keywords: languages, tools, faces
;; URL: https://github.com/laluxx/fuzzlaw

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

;; `fuzzlaw-mode' is a major mode for editing "fuzz-law" spec files: flat
;; key/value records that describe algebraic laws used to generate
;; property-based fuzz tests, e.g.:
;;
;;     name: arith_direct_add_sub_inverse_variadic
;;     section: arithmetic-dispatch
;;     tier: stable
;;     kind: law
;;     features: arithmetic, equality
;;     compiler-path: codegen.arithmetic_dispatch, codegen.equality_dispatch
;;     signal: medium
;;     corpus-role: semantic-law
;;     uses-atoms: atom.codegen.dispatch, atom.core.equality
;;     related-properties: signal_atom_equality_reflexive
;;     args: a:Int b:Int c:Int
;;     type: Bool
;;     expect: True
;;     description: Variadic + and - must compose correctly.
;;     law: (= (- (+ {a} {b} {c}) {b} {c}) {a})
;;
;; The party trick this mode leans on: the `law:' field is already valid
;; Emacs Lisp once its `{placeholder}' tokens are substituted with
;; numbers, because Emacs Lisp's `+', `-' and `=' are variadic with
;; exactly the semantics this format assumes.  So `fuzzlaw-mode' doesn't
;; just highlight your spec -- it can actually *run* the law you're
;; editing, live, in the buffer, and tell you whether it agrees with
;; `expect:'.
;;
;; DESIGN NOTE ON CUSTOMIZATION
;; ─────────────────────────────
;; Every piece of format-specific knowledge this mode relies on -- field
;; names, which fields are required, which are comma-separated lists,
;; the regexps used for highlighting, the truthy/falsy spellings of
;; `expect:', the default skeleton for new records, even the keybindings
;; and which subsystems (Flymake, imenu, outline, eldoc, completion,
;; menu-bar) are wired in -- is exposed as a `defcustom'.  This mode is
;; meant to be *reconfigured*, not forked, if your flavor of the format
;; drifts from the one it ships with.  Run `M-x customize-group RET
;; fuzzlaw RET' to see everything in one place.
;;
;; Highlights:
;;  - Rich, high-contrast font-locking for fields, atoms, tiers and
;;    placeholders (adapts to light/dark backgrounds), each togglable.
;;  - `C-c C-e' / `C-c C-r' evaluate the law at point (prompted or random
;;    arguments) and paint a pass/fail overlay directly after the field.
;;  - `C-c C-v' validates the whole buffer into a clickable, `next-error'
;;    aware report (missing fields, args/placeholder mismatches, ...).
;;  - A Flymake backend surfaces the same checks live as you type.
;;  - `C-c C-d' opens a dashboard summarizing tiers/signals/kinds.
;;  - `C-c C-a' lists every `atom.*' reference in the buffer by
;;    frequency.
;;  - `C-c C-j' jumps to any record by name via `completing-read'.
;;  - imenu + outline support, eldoc for atoms, and completion-at-point
;;    for field names and atom references.
;;  - `C-c C-i' inserts a fresh record skeleton built from your
;;    configured defaults.
;;
;; Enable it for `*.fuzzlaw' files automatically after installing:
;;
;;     (require 'fuzzlaw-mode)
;;
;; or, lazily, it is autoloaded and wired to `auto-mode-alist' already.

;;; Code:

(require 'cl-lib)
(require 'subr-x)
(require 'seq)

;;;; Customization: groups

(defgroup fuzzlaw nil
  "Major mode for editing fuzz-law spec files."
  :group 'languages
  :prefix "fuzzlaw-")

(defgroup fuzzlaw-faces nil
  "Faces used by `fuzzlaw-mode'."
  :group 'fuzzlaw
  :group 'faces
  :prefix "fuzzlaw-")

(defgroup fuzzlaw-format nil
  "Knowledge about the fuzz-law record format itself.
Reconfigure these if your flavor of the format differs from the
reference one this mode ships with."
  :group 'fuzzlaw
  :prefix "fuzzlaw-")

(defgroup fuzzlaw-behavior nil
  "Toggles controlling which subsystems `fuzzlaw-mode' wires in."
  :group 'fuzzlaw
  :prefix "fuzzlaw-")

(defgroup fuzzlaw-templates nil
  "Defaults used when inserting a new record."
  :group 'fuzzlaw
  :prefix "fuzzlaw-")

;;;; Customization: format knowledge

(defcustom fuzzlaw-field-keys
  '("name" "section" "tier" "kind" "features" "compiler-path" "signal"
    "corpus-role" "uses-atoms" "related-properties" "args" "type"
    "expect" "description" "law")
  "Recognized field keys in a fuzz-law record, in canonical order.
Used for completion and for ordering new records inserted by
`fuzzlaw-insert-record'."
  :type '(repeat string)
  :group 'fuzzlaw-format)

(defcustom fuzzlaw-required-field-keys
  '("name" "args" "type" "expect" "law" "description")
  "Field keys that every record must define.
Checked by `fuzzlaw-validate-buffer' and the Flymake backend."
  :type '(repeat string)
  :group 'fuzzlaw-format)

(defcustom fuzzlaw-comma-list-field-keys
  '("features" "compiler-path" "uses-atoms" "related-properties")
  "Field keys whose value is a comma-separated list."
  :type '(repeat string)
  :group 'fuzzlaw-format)

(defcustom fuzzlaw-known-type-names
  '("Int" "Bool" "Float" "String")
  "Type names recognized in `args:' and `type:' fields.
Used only to produce a (non-fatal) validation warning and to drive
completion; unrecognized type names are otherwise accepted."
  :type '(repeat string)
  :group 'fuzzlaw-format)

(defcustom fuzzlaw-default-arg-type "Int"
  "Type assumed for an `args:' entry written without an explicit `:Type'."
  :type 'string
  :group 'fuzzlaw-format)

(defcustom fuzzlaw-truthy-strings '("True" "true" "t")
  "Spellings of `expect:' that mean true."
  :type '(repeat string)
  :group 'fuzzlaw-format)

(defcustom fuzzlaw-falsy-strings '("False" "false" "nil")
  "Spellings of `expect:' that mean false."
  :type '(repeat string)
  :group 'fuzzlaw-format)

(defcustom fuzzlaw-stable-tier-values '("stable")
  "Values of `tier:' considered \"stable\" for highlighting purposes."
  :type '(repeat string)
  :group 'fuzzlaw-format)

(defcustom fuzzlaw-unstable-tier-values '("experimental" "deprecated" "unstable")
  "Values of `tier:' considered \"unstable\" for highlighting purposes."
  :type '(repeat string)
  :group 'fuzzlaw-format)

(defcustom fuzzlaw-atom-namespace-prefix "atom"
  "Namespace prefix identifying a dotted atom reference, e.g. \"atom\"
for tokens like `atom.core.plus'.  Changing this alone is usually
enough to retarget `fuzzlaw-atom-regexp' if you leave that at its
default (nil, meaning \"derive it from this prefix\")."
  :type 'string
  :group 'fuzzlaw-format)

(defcustom fuzzlaw-atom-regexp nil
  "Regexp matching a dotted atom reference such as `atom.core.plus'.
When nil (the default), it is derived automatically from
`fuzzlaw-atom-namespace-prefix'.  Set this directly to override that
derivation entirely."
  :type '(choice (const :tag "Derive from fuzzlaw-atom-namespace-prefix" nil)
                  regexp)
  :group 'fuzzlaw-format)

(defcustom fuzzlaw-field-name-regexp "^\\([a-zA-Z][a-zA-Z0-9-]*\\)\\(:\\)"
  "Regexp matching a field name at the start of a line.
Group 1 must capture the key; group 2 must capture the colon."
  :type 'regexp
  :group 'fuzzlaw-format)

(defcustom fuzzlaw-placeholder-regexp "{[a-zA-Z_][a-zA-Z0-9_]*}"
  "Regexp matching a `{placeholder}' token inside a `law:' expression."
  :type 'regexp
  :group 'fuzzlaw-format)

(defcustom fuzzlaw-operator-regexp
  "[(]\\s-*\\([-+=]\\|and\\|or\\|not\\|min\\|max\\)\\_>"
  "Regexp matching an operator immediately following an opening paren
inside a `law:' expression.  Group 1 must capture the operator."
  :type 'regexp
  :group 'fuzzlaw-format)

(defcustom fuzzlaw-blank-line-whitespace-regexp "[ \t]*"
  "Regexp matching the (possible) whitespace content of a blank line.
Combined internally as \"\\n\" + this + \"\\n\" to detect the blank
line that separates two records.  Only change this if your records are
separated by something other than a literal blank line."
  :type 'regexp
  :group 'fuzzlaw-format)

;;;; Customization: behavior toggles

(defcustom fuzzlaw-highlight-atoms t
  "Non-nil to fontify `atom.*' references with `fuzzlaw-atom-face'."
  :type 'boolean
  :group 'fuzzlaw-behavior)

(defcustom fuzzlaw-highlight-placeholders t
  "Non-nil to fontify `{placeholder}' tokens with `fuzzlaw-placeholder-face'."
  :type 'boolean
  :group 'fuzzlaw-behavior)

(defcustom fuzzlaw-highlight-operators t
  "Non-nil to fontify law operators with `fuzzlaw-operator-face'."
  :type 'boolean
  :group 'fuzzlaw-behavior)

(defcustom fuzzlaw-highlight-tier t
  "Non-nil to color-code `tier:' values (stable vs. unstable)."
  :type 'boolean
  :group 'fuzzlaw-behavior)

(defcustom fuzzlaw-highlight-expect t
  "Non-nil to color-code `expect:' values (true vs. false)."
  :type 'boolean
  :group 'fuzzlaw-behavior)

(defcustom fuzzlaw-highlight-description t
  "Non-nil to fontify `description:' values with `fuzzlaw-string-value-face'."
  :type 'boolean
  :group 'fuzzlaw-behavior)

(defcustom fuzzlaw-highlight-parens t
  "Non-nil to fontify the parentheses of a `law:' expression."
  :type 'boolean
  :group 'fuzzlaw-behavior)

(defcustom fuzzlaw-enable-flymake t
  "Non-nil to register and enable the fuzzlaw Flymake backend."
  :type 'boolean
  :group 'fuzzlaw-behavior)

(defcustom fuzzlaw-enable-imenu t
  "Non-nil to wire up imenu indexing by record name."
  :type 'boolean
  :group 'fuzzlaw-behavior)

(defcustom fuzzlaw-enable-outline t
  "Non-nil to configure `outline-regexp' / `outline-level' for records.
This only configures the variables; it does not turn on
`outline-minor-mode' automatically unless
`fuzzlaw-auto-enable-outline-minor-mode' is also non-nil."
  :type 'boolean
  :group 'fuzzlaw-behavior)

(defcustom fuzzlaw-auto-enable-outline-minor-mode nil
  "Non-nil to turn on `outline-minor-mode' automatically.
Only takes effect when `fuzzlaw-enable-outline' is also non-nil."
  :type 'boolean
  :group 'fuzzlaw-behavior)

(defcustom fuzzlaw-enable-eldoc t
  "Non-nil to show atom usage info in the echo area via `eldoc-mode'."
  :type 'boolean
  :group 'fuzzlaw-behavior)

(defcustom fuzzlaw-enable-completion t
  "Non-nil to register a `completion-at-point-functions' entry for
field names and atom references."
  :type 'boolean
  :group 'fuzzlaw-behavior)

(defcustom fuzzlaw-enable-menu-bar t
  "Non-nil to install the \"Fuzzlaw\" menu-bar menu."
  :type 'boolean
  :group 'fuzzlaw-behavior)

(defcustom fuzzlaw-auto-clear-overlays-on-eval t
  "Non-nil to clear previous live-evaluation overlays before showing a
new one.  When nil, overlays from earlier evaluations accumulate until
`fuzzlaw-clear-overlays' is called explicitly."
  :type 'boolean
  :group 'fuzzlaw-behavior)

(defcustom fuzzlaw-echo-eval-detail t
  "Non-nil to also print a detailed evaluation trace in the echo area
when evaluating a law, in addition to the buffer overlay."
  :type 'boolean
  :group 'fuzzlaw-behavior)

(defcustom fuzzlaw-auto-mode-file-patterns '("\\.fuzzlaw\\'" "\\.law\\'")
  "File name patterns that should open in `fuzzlaw-mode' automatically.
Changing this after the mode has already loaded has no retroactive
effect on `auto-mode-alist'; re-evaluate the `add-to-list' forms near
the bottom of this file (or restart Emacs) to pick up changes."
  :type '(repeat regexp)
  :group 'fuzzlaw-behavior)

;;;; Customization: evaluation

(defcustom fuzzlaw-random-range 6
  "Default random law arguments are drawn from -RANGE..RANGE inclusive
by the default implementation of `fuzzlaw-random-value-function'."
  :type 'integer
  :group 'fuzzlaw)

(defcustom fuzzlaw-random-value-function #'fuzzlaw--default-random-value
  "Function used by `fuzzlaw-eval-law-random' to produce a value for one
argument.  Called with a single argument, an (NAME . TYPE) cons taken
from the record's `args:' field, and must return a Lisp value suitable
for substitution into the law.  The default implementation ignores
TYPE and returns a random integer within `fuzzlaw-random-range'."
  :type 'function
  :group 'fuzzlaw)

(defcustom fuzzlaw-prompt-value-function #'fuzzlaw--default-prompt-value
  "Function used by `fuzzlaw-eval-law-at-point' to prompt for one
argument's value.  Called with a single argument, an (NAME . TYPE)
cons taken from the record's `args:' field, and must return a Lisp
value suitable for substitution into the law.  The default
implementation prompts with `read-number' regardless of TYPE."
  :type 'function
  :group 'fuzzlaw)

(defcustom fuzzlaw-overlay-pass-format "  => %s  PASS"
  "Format string for a passing evaluation overlay.
Given one argument: the evaluation result, via `%S'-style formatting
already applied by the caller (so `%s' here just receives a string)."
  :type 'string
  :group 'fuzzlaw)

(defcustom fuzzlaw-overlay-fail-format "  => %s  FAIL (expected %s)"
  "Format string for a failing evaluation overlay.
Given two arguments: the evaluation result and the `expect:' value,
both pre-formatted into strings by the caller."
  :type 'string
  :group 'fuzzlaw)

(defcustom fuzzlaw-overlay-error-format "  => ERROR: %s"
  "Format string for an evaluation-error overlay.
Given one argument: the error message string."
  :type 'string
  :group 'fuzzlaw)

;;;; Customization: buffers used by reporting commands

(defcustom fuzzlaw-validation-buffer-name "*fuzzlaw-validation*"
  "Name of the report buffer used by `fuzzlaw-validate-buffer'."
  :type 'string
  :group 'fuzzlaw)

(defcustom fuzzlaw-dashboard-buffer-name "*fuzzlaw-dashboard*"
  "Name of the report buffer used by `fuzzlaw-dashboard'."
  :type 'string
  :group 'fuzzlaw)

(defcustom fuzzlaw-atoms-buffer-name "*fuzzlaw-atoms*"
  "Name of the report buffer used by `fuzzlaw-list-atoms'."
  :type 'string
  :group 'fuzzlaw)

;;;; Customization: new-record template

(defcustom fuzzlaw-default-new-record-section ""
  "Default `section:' value for `fuzzlaw-insert-record'."
  :type 'string
  :group 'fuzzlaw-templates)

(defcustom fuzzlaw-default-new-record-tier "experimental"
  "Default `tier:' value for `fuzzlaw-insert-record'."
  :type 'string
  :group 'fuzzlaw-templates)

(defcustom fuzzlaw-default-new-record-kind "law"
  "Default `kind:' value for `fuzzlaw-insert-record'."
  :type 'string
  :group 'fuzzlaw-templates)

(defcustom fuzzlaw-default-new-record-signal "medium"
  "Default `signal:' value for `fuzzlaw-insert-record'."
  :type 'string
  :group 'fuzzlaw-templates)

(defcustom fuzzlaw-default-new-record-corpus-role "semantic-law"
  "Default `corpus-role:' value for `fuzzlaw-insert-record'."
  :type 'string
  :group 'fuzzlaw-templates)

(defcustom fuzzlaw-default-new-record-args "a:Int b:Int"
  "Default `args:' value for `fuzzlaw-insert-record'."
  :type 'string
  :group 'fuzzlaw-templates)

(defcustom fuzzlaw-default-new-record-type "Bool"
  "Default `type:' value for `fuzzlaw-insert-record'."
  :type 'string
  :group 'fuzzlaw-templates)

(defcustom fuzzlaw-default-new-record-expect "True"
  "Default `expect:' value for `fuzzlaw-insert-record'."
  :type 'string
  :group 'fuzzlaw-templates)

(defcustom fuzzlaw-default-new-record-law "(= (+ {a} {b}) (+ {b} {a}))"
  "Default `law:' value for `fuzzlaw-insert-record'."
  :type 'string
  :group 'fuzzlaw-templates)

(defcustom fuzzlaw-default-new-record-description
  "Describe what this law asserts."
  "Default `description:' value for `fuzzlaw-insert-record'."
  :type 'string
  :group 'fuzzlaw-templates)

;;;; Customization: keybindings

(defcustom fuzzlaw-keybindings-alist
  '((fuzzlaw-eval-law-at-point . "C-c C-e")
    (fuzzlaw-eval-law-random   . "C-c C-r")
    (fuzzlaw-clear-overlays    . "C-c C-k")
    (fuzzlaw-validate-buffer   . "C-c C-v")
    (fuzzlaw-dashboard         . "C-c C-d")
    (fuzzlaw-list-atoms        . "C-c C-a")
    (fuzzlaw-jump-to-record    . "C-c C-j")
    (fuzzlaw-insert-record     . "C-c C-i")
    (fuzzlaw-next-record       . "C-c C-n")
    (fuzzlaw-previous-record   . "C-c C-p"))
  "Alist of (COMMAND . KEY) used to build `fuzzlaw-mode-map'.
KEY is a string suitable for `kbd'.  Customize this and re-evaluate
(or restart Emacs) to change the mode's default keybindings."
  :type '(alist :key-type function :value-type string)
  :group 'fuzzlaw)

;;;; Faces

(defface fuzzlaw-field-name-face
  '((t :inherit font-lock-keyword-face :weight bold))
  "Face for field names such as `name:' or `law:'."
  :group 'fuzzlaw-faces)

(defface fuzzlaw-field-colon-face
  '((t :inherit shadow))
  "Face for the colon separating a field name from its value."
  :group 'fuzzlaw-faces)

(defface fuzzlaw-atom-face
  '((((class color) (background dark))  :foreground "#ff6ec7" :weight semi-bold)
    (((class color) (background light)) :foreground "#a3006e" :weight semi-bold)
    (t :inherit font-lock-constant-face))
  "Face for dotted atom references such as `atom.core.plus'."
  :group 'fuzzlaw-faces)

(defface fuzzlaw-placeholder-face
  '((((class color) (background dark))
     :foreground "#00e5ff" :weight bold :box (:line-width -1 :color "#00e5ff"))
    (((class color) (background light))
     :foreground "#0077aa" :weight bold :box (:line-width -1 :color "#0077aa"))
    (t :inherit font-lock-variable-name-face))
  "Face for `{placeholder}' tokens inside a `law:' expression."
  :group 'fuzzlaw-faces)

(defface fuzzlaw-operator-face
  '((((class color) (background dark))  :foreground "#ffd166" :weight bold)
    (((class color) (background light)) :foreground "#a86a00" :weight bold)
    (t :inherit font-lock-builtin-face))
  "Face for arithmetic/logic operators inside a `law:' expression."
  :group 'fuzzlaw-faces)

(defface fuzzlaw-paren-face
  '((((class color) (background dark))  :foreground "#6f7b8f")
    (((class color) (background light)) :foreground "#7a8699")
    (t :inherit shadow))
  "Face for the parentheses of a `law:' expression."
  :group 'fuzzlaw-faces)

(defface fuzzlaw-string-value-face
  '((t :inherit font-lock-string-face))
  "Face for free-text values such as `description:'."
  :group 'fuzzlaw-faces)

(defface fuzzlaw-tier-stable-face
  '((((class color) (background dark))  :foreground "#7CFC00" :weight bold)
    (((class color) (background light)) :foreground "#2f7a00" :weight bold))
  "Face for a `tier:' value listed in `fuzzlaw-stable-tier-values'."
  :group 'fuzzlaw-faces)

(defface fuzzlaw-tier-unstable-face
  '((((class color) (background dark))  :foreground "#ff8a3d" :weight bold)
    (((class color) (background light)) :foreground "#b35400" :weight bold))
  "Face for a `tier:' value listed in `fuzzlaw-unstable-tier-values'."
  :group 'fuzzlaw-faces)

(defface fuzzlaw-expect-true-face
  '((((class color) (background dark))  :foreground "#39ff88" :weight bold)
    (((class color) (background light)) :foreground "#0a7a3d" :weight bold))
  "Face for an `expect:' value listed in `fuzzlaw-truthy-strings'."
  :group 'fuzzlaw-faces)

(defface fuzzlaw-expect-false-face
  '((((class color) (background dark))  :foreground "#ff5f6d" :weight bold)
    (((class color) (background light)) :foreground "#a3001e" :weight bold))
  "Face for an `expect:' value listed in `fuzzlaw-falsy-strings'."
  :group 'fuzzlaw-faces)

(defface fuzzlaw-pass-face
  '((((class color) (background dark))  :foreground "#0b3d1e" :background "#39ff88" :weight bold)
    (((class color) (background light)) :foreground "#ffffff" :background "#0a7a3d" :weight bold))
  "Face for a passing live-evaluation overlay."
  :group 'fuzzlaw-faces)

(defface fuzzlaw-fail-face
  '((((class color) (background dark))  :foreground "#3d0b12" :background "#ff5f6d" :weight bold)
    (((class color) (background light)) :foreground "#ffffff" :background "#a3001e" :weight bold))
  "Face for a failing live-evaluation overlay."
  :group 'fuzzlaw-faces)

;;;; Syntax table

(defvar fuzzlaw-mode-syntax-table
  (let ((table (make-syntax-table)))
    (modify-syntax-entry ?_  "_" table)
    (modify-syntax-entry ?-  "_" table)
    (modify-syntax-entry ?.  "_" table)
    (modify-syntax-entry ?\( "()" table)
    (modify-syntax-entry ?\) ")(" table)
    (modify-syntax-entry ?\{ "(}" table)
    (modify-syntax-entry ?\} "){" table)
    (modify-syntax-entry ?\; "<" table)
    (modify-syntax-entry ?\n ">" table)
    table)
  "Syntax table used in `fuzzlaw-mode'.")

;;;; Derived regexps

(defun fuzzlaw--atom-regexp ()
  "Return the effective regexp used to find atom references.
Either `fuzzlaw-atom-regexp' verbatim, or one derived from
`fuzzlaw-atom-namespace-prefix' when that variable is nil."
  (or fuzzlaw-atom-regexp
      (concat "\\_<" (regexp-quote fuzzlaw-atom-namespace-prefix)
              "\\(?:\\.[a-zA-Z_][a-zA-Z0-9_]*\\)+\\_>")))

(defun fuzzlaw--boundary-regexp ()
  "Return the regexp matching the blank-line boundary between records.
Its `match-beginning' sits right after the previous record's last
character; its `match-end' sits right at the start of the next
record's first character."
  (concat "\n" fuzzlaw-blank-line-whitespace-regexp "\n"))

;;;; Font lock

(defun fuzzlaw--tier-value-regexp (values)
  "Build a regexp matching `tier: VALUE' for VALUES, capturing VALUE."
  (concat "^tier:\\s-*\\(" (regexp-opt values) "\\)\\s-*$"))

(defun fuzzlaw--expect-value-regexp (values)
  "Build a regexp matching `expect: VALUE' for VALUES, capturing VALUE."
  (concat "^expect:\\s-*\\(" (regexp-opt values) "\\)\\s-*$"))

(defun fuzzlaw--font-lock-keywords ()
  "Compute `font-lock-keywords' for the current buffer.
Reads the current value of the `fuzzlaw-highlight-*' toggles and the
format-knowledge defcustoms, so re-running `fuzzlaw-mode' (e.g. via
\\[normal-mode]) picks up customizations made after the buffer was
first put into this mode."
  (let (keywords)
    (push (list fuzzlaw-field-name-regexp
                '(1 'fuzzlaw-field-name-face)
                '(2 'fuzzlaw-field-colon-face))
          keywords)
    (when fuzzlaw-highlight-tier
      (push (list (fuzzlaw--tier-value-regexp fuzzlaw-stable-tier-values)
                   1 ''fuzzlaw-tier-stable-face)
            keywords)
      (push (list (fuzzlaw--tier-value-regexp fuzzlaw-unstable-tier-values)
                   1 ''fuzzlaw-tier-unstable-face)
            keywords))
    (when fuzzlaw-highlight-expect
      (push (list (fuzzlaw--expect-value-regexp fuzzlaw-truthy-strings)
                   1 ''fuzzlaw-expect-true-face)
            keywords)
      (push (list (fuzzlaw--expect-value-regexp fuzzlaw-falsy-strings)
                   1 ''fuzzlaw-expect-false-face)
            keywords))
    (when fuzzlaw-highlight-description
      (push '("^description:\\s-*\\(.*\\)$" 1 'fuzzlaw-string-value-face) keywords))
    (when fuzzlaw-highlight-operators
      (push (list fuzzlaw-operator-regexp 1 ''fuzzlaw-operator-face) keywords))
    (when fuzzlaw-highlight-atoms
      (push (list (fuzzlaw--atom-regexp) 0 ''fuzzlaw-atom-face) keywords))
    (when fuzzlaw-highlight-placeholders
      (push (list fuzzlaw-placeholder-regexp 0 ''fuzzlaw-placeholder-face) keywords))
    (when fuzzlaw-highlight-parens
      (push '("[()]" 0 'fuzzlaw-paren-face) keywords))
    (nreverse keywords)))

;;;; Record parsing

(defun fuzzlaw--record-bounds ()
  "Return (BEG . END) for the record containing point, or nil."
  (save-excursion
    (let* ((boundary (fuzzlaw--boundary-regexp))
           beg end)
      (setq beg (if (re-search-backward boundary nil t)
                    (match-end 0)
                  (point-min)))
      (goto-char beg)
      (setq end (if (re-search-forward boundary nil t)
                    (match-beginning 0)
                  (point-max)))
      (when (> end beg)
        (cons beg end)))))

(defun fuzzlaw--parse-record (beg end)
  "Parse the fuzz-law record between BEG and END into an alist.
Each element is (KEY . (VALUE . POSITION)), POSITION being the buffer
position where the value text begins, useful for diagnostics and for
placing overlays."
  (let (fields)
    (save-excursion
      (goto-char beg)
      (while (< (point) end)
        (when (looking-at fuzzlaw-field-name-regexp)
          (let* ((key (match-string-no-properties 1))
                 (vstart (match-end 2)))
            (goto-char vstart)
            (skip-chars-forward " \t")
            (let ((value (buffer-substring-no-properties (point) (line-end-position))))
              (push (cons key (cons (string-trim value) (point))) fields))))
        (forward-line 1)))
    (nreverse fields)))

(defun fuzzlaw--field (fields key)
  "Return the trimmed value string for KEY in FIELDS, or nil."
  (car (cdr (assoc key fields))))

(defun fuzzlaw--field-pos (fields key)
  "Return the buffer position of KEY's value in FIELDS, or nil."
  (cdr (cdr (assoc key fields))))

(defun fuzzlaw--parse-args (args-string)
  "Parse an `args:' value like \"a:Int b:Int c:Int\" into an alist.
Entries without an explicit `:Type' default to
`fuzzlaw-default-arg-type'."
  (when (and args-string (not (string-empty-p args-string)))
    (mapcar (lambda (tok)
              (pcase (split-string tok ":")
                (`(,n ,ty) (cons n ty))
                (`(,n) (cons n fuzzlaw-default-arg-type))
                (_ (cons tok fuzzlaw-default-arg-type))))
            (split-string args-string nil t))))

(defun fuzzlaw--comma-list (value-string)
  "Split a comma-separated VALUE-STRING into a trimmed list of items."
  (when (and value-string (not (string-empty-p value-string)))
    (mapcar #'string-trim (split-string value-string ","))))

(defun fuzzlaw--placeholders (law-string)
  "Return the list of `{name}' placeholder names used in LAW-STRING."
  (let (names (start 0))
    (while (string-match fuzzlaw-placeholder-regexp law-string start)
      (push (substring law-string (1+ (match-beginning 0)) (1- (match-end 0))) names)
      (setq start (match-end 0)))
    (nreverse (delete-dups names))))

(defun fuzzlaw--map-buffer-records (fn)
  "Call FN with (BEG END FIELDS) for every record in the buffer.
A record is recognized by its leading `name:' field, which is
required by default via `fuzzlaw-required-field-keys'."
  (save-excursion
    (goto-char (point-min))
    (while (re-search-forward "^name:" nil t)
      (goto-char (match-beginning 0))
      (let ((bounds (fuzzlaw--record-bounds)))
        (when bounds
          (funcall fn (car bounds) (cdr bounds)
                   (fuzzlaw--parse-record (car bounds) (cdr bounds)))
          (goto-char (cdr bounds)))))))

;;;; Validation

(defun fuzzlaw--read-law (law-string args)
  "Substitute ARGS values into LAW-STRING and read it as a Lisp form.
ARGS is an alist of (NAME . VALUE), VALUE being any Lisp value whose
`format \"%s\"' representation is valid Lisp syntax (integers, in
particular, always qualify)."
  (let ((text law-string))
    (dolist (pair args)
      (setq text (replace-regexp-in-string
                  (concat "{" (regexp-quote (car pair)) "}")
                  (format "%s" (cdr pair))
                  text t t)))
    (read text)))

(defun fuzzlaw--validate-record (fields)
  "Return a list of (MESSAGE . SEVERITY) problems found in FIELDS.
SEVERITY is either `:error' or `:warning'."
  (let (issues)
    (dolist (req fuzzlaw-required-field-keys)
      (unless (and (assoc req fields)
                   (not (string-empty-p (or (fuzzlaw--field fields req) ""))))
        (push (cons (format "missing required field `%s:'" req) :error) issues)))
    (let* ((args (fuzzlaw--parse-args (fuzzlaw--field fields "args")))
           (arg-names (mapcar #'car args))
           (law (fuzzlaw--field fields "law")))
      (when law
        (let ((used (fuzzlaw--placeholders law)))
          (dolist (u used)
            (unless (member u arg-names)
              (push (cons (format "placeholder {%s} in `law:' has no matching entry in `args:'" u)
                          :error)
                    issues)))
          (dolist (a arg-names)
            (unless (member a used)
              (push (cons (format "arg `%s' declared in `args:' is never used in `law:'" a)
                          :warning)
                    issues)))
          (condition-case err
              (fuzzlaw--read-law law (mapcar (lambda (a) (cons (car a) 0)) args))
            (error
             (push (cons (format "`law:' does not read as a valid expression: %s"
                                  (error-message-string err))
                         :error)
                   issues)))))
      (dolist (a args)
        (unless (member (cdr a) fuzzlaw-known-type-names)
          (push (cons (format "arg `%s' has unrecognized type `%s'" (car a) (cdr a))
                       :warning)
                issues)))
      (let ((type (fuzzlaw--field fields "type")))
        (when (and type (not (member type fuzzlaw-known-type-names)))
          (push (cons (format "`type: %s' is not a recognized type name" type) :warning)
                issues)))
      (let ((expect (fuzzlaw--field fields "expect")))
        (when (and expect
                   (not (member expect fuzzlaw-truthy-strings))
                   (not (member expect fuzzlaw-falsy-strings))
                   (not (string-match-p "\\`-?[0-9]+\\'" expect)))
          (push (cons (format "`expect: %s' is not true/false/an integer" expect) :warning)
                issues))))
    (dolist (key fuzzlaw-comma-list-field-keys)
      (let ((value (fuzzlaw--field fields key)))
        (when (and value (not (string-empty-p value)))
          (dolist (item (fuzzlaw--comma-list value))
            (when (string-empty-p item)
              (push (cons (format "`%s:' has an empty item (check for stray commas)" key)
                          :warning)
                    issues))))))
    (nreverse issues)))

(define-derived-mode fuzzlaw-validation-mode compilation-mode "Fuzzlaw-Report"
  "Mode for the `fuzzlaw-validate-buffer' report, with `next-error' support.")

(defun fuzzlaw-validate-buffer ()
  "Validate every record in the current buffer.
Opens a report buffer named `fuzzlaw-validation-buffer-name' in
`fuzzlaw-validation-mode', where each issue is a clickable line; use
`next-error' (\\[next-error]) to jump between them."
  (interactive)
  (let ((src (current-buffer))
        (file (or (buffer-file-name) (buffer-name)))
        (report (get-buffer-create fuzzlaw-validation-buffer-name))
        (total 0))
    (with-current-buffer report
      (let ((inhibit-read-only t))
        (erase-buffer)
        (fuzzlaw-validation-mode)
        (insert (format "Fuzzlaw validation for %s\n\n" file))
        (with-current-buffer src
          (fuzzlaw--map-buffer-records
           (lambda (beg _end fields)
             (let ((line (line-number-at-pos beg))
                   (name (or (fuzzlaw--field fields "name") "<unnamed record>")))
               (dolist (issue (fuzzlaw--validate-record fields))
                 (with-current-buffer report
                   (setq total (1+ total))
                   (insert (format "%s:%d: %s: [%s] %s\n"
                                    file line
                                    (if (eq (cdr issue) :error) "error" "warning")
                                    name (car issue)))))))))
        (if (zerop total)
            (insert "All records look consistent. Nothing to report.\n")
          (goto-char (point-min)))))
    (display-buffer report)
    (message (if (zerop total)
                 "fuzzlaw: buffer is clean"
               (format "fuzzlaw: %d issue%s found" total (if (= total 1) "" "s"))))))

;;;; Flymake backend

(defvar-local fuzzlaw--flymake-report-fn nil
  "Cached report callback for the fuzzlaw Flymake backend.")

(defun fuzzlaw-flymake (report-fn &rest _args)
  "Flymake backend for `fuzzlaw-mode', reporting through REPORT-FN."
  (setq fuzzlaw--flymake-report-fn report-fn)
  (let ((buf (current-buffer))
        diags)
    (fuzzlaw--map-buffer-records
     (lambda (beg end fields)
       (dolist (issue (fuzzlaw--validate-record fields))
         (push (flymake-make-diagnostic
                buf beg (min end (1+ beg))
                (if (eq (cdr issue) :error) :error :warning)
                (car issue))
               diags))))
    (funcall report-fn diags)))

(defun fuzzlaw--setup-flymake ()
  "Register the fuzzlaw Flymake backend for this buffer, if enabled."
  (when (and fuzzlaw-enable-flymake (require 'flymake nil 'noerror))
    (add-hook 'flymake-diagnostic-functions #'fuzzlaw-flymake nil t)
    (when (fboundp 'flymake-mode)
      (flymake-mode 1))))

;;;; Live law evaluation

(defvar-local fuzzlaw--eval-overlays nil
  "Overlays created by `fuzzlaw-eval-law-at-point' in this buffer.")

(defun fuzzlaw-clear-overlays ()
  "Remove all live-evaluation overlays from the current buffer."
  (interactive)
  (mapc #'delete-overlay fuzzlaw--eval-overlays)
  (setq fuzzlaw--eval-overlays nil))

(defun fuzzlaw--expected-value (expect-string)
  "Convert an `expect:' value string EXPECT-STRING to a Lisp value."
  (cond
   ((member expect-string fuzzlaw-truthy-strings) t)
   ((member expect-string fuzzlaw-falsy-strings) nil)
   ((string-match-p "\\`-?[0-9]+\\'" expect-string) (string-to-number expect-string))
   (t (intern expect-string))))

(defun fuzzlaw--default-random-value (_arg)
  "Default `fuzzlaw-random-value-function': a random small integer."
  (- (random (1+ (* 2 fuzzlaw-random-range))) fuzzlaw-random-range))

(defun fuzzlaw--default-prompt-value (arg)
  "Default `fuzzlaw-prompt-value-function': prompt with `read-number'."
  (read-number (format "%s (%s): " (car arg) (cdr arg))))

(defun fuzzlaw--show-result (field-pos label pass-p detail)
  "Paint an evaluation result overlay at FIELD-POS.
LABEL is a short summary string, PASS-P non-nil means success, DETAIL
is shown in the echo area when `fuzzlaw-echo-eval-detail' is non-nil."
  (when fuzzlaw-auto-clear-overlays-on-eval
    (fuzzlaw-clear-overlays))
  (let* ((eol (save-excursion (goto-char field-pos) (line-end-position)))
         (ov (make-overlay eol eol)))
    (overlay-put ov 'after-string
                 (propertize (format "  %s" label)
                             'face (if pass-p 'fuzzlaw-pass-face 'fuzzlaw-fail-face)))
    (push ov fuzzlaw--eval-overlays)
    (when fuzzlaw-echo-eval-detail
      (message "%s" detail))))

(defun fuzzlaw-eval-law-at-point (&optional random)
  "Evaluate the `law:' field of the record at point.
Prompts for a value for every argument declared in `args:' via
`fuzzlaw-prompt-value-function', substitutes them into `law:', and
evaluates the resulting form with Emacs Lisp's own `+', `-' and `='
-- which share this format's variadic semantics.  The result is
compared against `expect:' and shown as an overlay and, when
`fuzzlaw-echo-eval-detail' is non-nil, in the echo area.

With a prefix argument RANDOM, fill in random values via
`fuzzlaw-random-value-function' instead of prompting."
  (interactive "P")
  (let* ((bounds (fuzzlaw--record-bounds)))
    (unless bounds (user-error "No fuzzlaw record at point"))
    (let* ((fields (fuzzlaw--parse-record (car bounds) (cdr bounds)))
           (law (fuzzlaw--field fields "law"))
           (expect (fuzzlaw--field fields "expect"))
           (args (fuzzlaw--parse-args (fuzzlaw--field fields "args")))
           (law-pos (fuzzlaw--field-pos fields "law")))
      (unless law (user-error "Record has no `law:' field"))
      (unless args (user-error "Record has no `args:' field"))
      (let* ((values (mapcar
                       (lambda (a)
                         (cons (car a)
                               (funcall (if random
                                            fuzzlaw-random-value-function
                                          fuzzlaw-prompt-value-function)
                                        a)))
                       args))
             (form (fuzzlaw--read-law law values)))
        (condition-case err
            (let* ((result (eval form t))
                   (expected (and expect (fuzzlaw--expected-value expect)))
                   (pass-p (equal result expected))
                   (args-desc (mapconcat (lambda (v) (format "%s=%s" (car v) (cdr v)))
                                          values ", ")))
              (fuzzlaw--show-result
               (or law-pos (car bounds))
               (if pass-p
                   (format fuzzlaw-overlay-pass-format result)
                 (format fuzzlaw-overlay-fail-format result expect))
               pass-p
               (format "fuzzlaw [%s]: %s  =>  %S  (%s)"
                       args-desc form result (if pass-p "matches expect" "does NOT match expect"))))
          (error
           (fuzzlaw--show-result
            (or law-pos (car bounds))
            (format fuzzlaw-overlay-error-format (error-message-string err))
            nil
            (format "fuzzlaw: evaluation error: %s" (error-message-string err)))))))))

(defun fuzzlaw-eval-law-random ()
  "Like `fuzzlaw-eval-law-at-point' but always uses random arguments."
  (interactive)
  (fuzzlaw-eval-law-at-point t))

;;;; Navigation, imenu, outline

(defun fuzzlaw-next-record (&optional n)
  "Move to the start of the Nth next record."
  (interactive "p")
  (dotimes (_ (or n 1))
    (end-of-line)
    (if (re-search-forward "^name:" nil t)
        (goto-char (match-beginning 0))
      (goto-char (point-max)))))

(defun fuzzlaw-previous-record (&optional n)
  "Move to the start of the Nth previous record."
  (interactive "p")
  (dotimes (_ (or n 1))
    (beginning-of-line)
    (when (looking-at "^name:") (forward-line -1))
    (if (re-search-backward "^name:" nil t)
        (goto-char (match-beginning 0))
      (goto-char (point-min)))))

(defun fuzzlaw-imenu-create-index ()
  "Build an imenu index of records keyed by their `name:' field."
  (let (index)
    (fuzzlaw--map-buffer-records
     (lambda (beg _end fields)
       (push (cons (or (fuzzlaw--field fields "name") "<unnamed>") beg) index)))
    (nreverse index)))

(defun fuzzlaw-jump-to-record (name)
  "Prompt for a record NAME and move point to its start."
  (interactive
   (list (completing-read "Jump to record: " (fuzzlaw-imenu-create-index) nil t)))
  (let ((pos (cdr (assoc name (fuzzlaw-imenu-create-index)))))
    (if pos
        (progn (goto-char pos) (recenter))
      (user-error "No record named `%s'" name))))

;;;; Dashboard and atom census

(defun fuzzlaw--tally (fields-list key)
  "Return an alist of (VALUE . COUNT) for field KEY across FIELDS-LIST."
  (let ((table (make-hash-table :test 'equal)))
    (dolist (fields fields-list)
      (let ((value (or (fuzzlaw--field fields key) "<unset>")))
        (puthash value (1+ (gethash value table 0)) table)))
    (sort (let (acc) (maphash (lambda (k v) (push (cons k v) acc)) table) acc)
          (lambda (a b) (> (cdr a) (cdr b))))))

(defun fuzzlaw-dashboard ()
  "Summarize the current buffer's records by tier, signal and kind.
Opens a report buffer named `fuzzlaw-dashboard-buffer-name'."
  (interactive)
  (let ((src (current-buffer))
        (file (or (buffer-file-name) (buffer-name)))
        (report (get-buffer-create fuzzlaw-dashboard-buffer-name))
        (records nil))
    (with-current-buffer src
      (fuzzlaw--map-buffer-records (lambda (_b _e fields) (push fields records))))
    (setq records (nreverse records))
    (with-current-buffer report
      (let ((inhibit-read-only t))
        (erase-buffer)
        (special-mode)
        (insert (format "Fuzzlaw dashboard for %s\n" file))
        (insert (format "%d record(s)\n\n" (length records)))
        (dolist (key '("tier" "signal" "kind" "corpus-role"))
          (insert (format "By %s:\n" key))
          (dolist (pair (fuzzlaw--tally records key))
            (insert (format "  %-20s %d\n" (car pair) (cdr pair))))
          (insert "\n"))
        (goto-char (point-min))))
    (display-buffer report)))

(defun fuzzlaw--collect-atoms ()
  "Return an alist of (ATOM . COUNT) across every record in the buffer,
tallied from each record's `uses-atoms:' field."
  (let ((table (make-hash-table :test 'equal)))
    (fuzzlaw--map-buffer-records
     (lambda (_b _e fields)
       (dolist (atom (fuzzlaw--comma-list (fuzzlaw--field fields "uses-atoms")))
         (unless (string-empty-p atom)
           (puthash atom (1+ (gethash atom table 0)) table)))))
    (sort (let (acc) (maphash (lambda (k v) (push (cons k v) acc)) table) acc)
          (lambda (a b) (or (> (cdr a) (cdr b))
                              (and (= (cdr a) (cdr b)) (string< (car a) (car b))))))))

(defun fuzzlaw-list-atoms ()
  "List every `atom.*' reference in the buffer's `uses-atoms:' fields,
sorted by descending frequency.  Opens a report buffer named
`fuzzlaw-atoms-buffer-name'."
  (interactive)
  (let ((file (or (buffer-file-name) (buffer-name)))
        (atoms (fuzzlaw--collect-atoms))
        (report (get-buffer-create fuzzlaw-atoms-buffer-name)))
    (with-current-buffer report
      (let ((inhibit-read-only t))
        (erase-buffer)
        (special-mode)
        (insert (format "Atoms referenced in %s\n\n" file))
        (if atoms
            (dolist (pair atoms)
              (insert (format "  %-45s %d\n" (car pair) (cdr pair))))
          (insert "  (none found)\n"))
        (goto-char (point-min))))
    (display-buffer report)))

;;;; Eldoc

(defun fuzzlaw--symbol-at-point-atom ()
  "Return the atom token at point, or nil if point is not on one."
  (let ((bounds (bounds-of-thing-at-point 'symbol)))
    (when bounds
      (let ((text (buffer-substring-no-properties (car bounds) (cdr bounds))))
        (when (string-match-p (concat "\\`" (fuzzlaw--atom-regexp) "\\'") text)
          text)))))

(defun fuzzlaw-eldoc-function (callback &rest _ignored)
  "`eldoc-documentation-function' for `fuzzlaw-mode'.
Reports how many records reference the atom at point, via CALLBACK."
  (let ((atom (fuzzlaw--symbol-at-point-atom)))
    (when atom
      (let ((count (or (cdr (assoc atom (fuzzlaw--collect-atoms))) 0)))
        (funcall callback
                 (format "%s -- referenced by %d record%s"
                         atom count (if (= count 1) "" "s")))))))

;;;; Completion at point

(defun fuzzlaw-completion-at-point ()
  "`completion-at-point-functions' entry for field names and atoms."
  (cond
   ;; Field name at the start of a line, before the colon.
   ((save-excursion
      (beginning-of-line)
      (looking-at "^\\([a-zA-Z-]*\\)"))
    (when (<= (point) (line-beginning-position (1+ 0)))
      nil))
   (t nil))
  (let ((bol (line-beginning-position)))
    (cond
     ;; Completing a field key at the very start of the line.
     ((and (>= (point) bol)
           (save-excursion (beginning-of-line) (looking-at "^[a-zA-Z-]*\\=" )))
      (list bol (point) fuzzlaw-field-keys :exclusive 'no))
     ;; Completing an atom reference anywhere else.
     (t
      (let ((bounds (bounds-of-thing-at-point 'symbol)))
        (when bounds
          (list (car bounds) (cdr bounds)
                (mapcar #'car (fuzzlaw--collect-atoms))
                :exclusive 'no)))))))

;;;; Template insertion

(defun fuzzlaw--record-template (name)
  "Build the text of a new record named NAME from the configured
`fuzzlaw-default-new-record-*' options."
  (mapconcat
   #'identity
   (list (format "name: %s" name)
         (format "section: %s" fuzzlaw-default-new-record-section)
         (format "tier: %s" fuzzlaw-default-new-record-tier)
         (format "kind: %s" fuzzlaw-default-new-record-kind)
         "features: "
         "compiler-path: "
         (format "signal: %s" fuzzlaw-default-new-record-signal)
         (format "corpus-role: %s" fuzzlaw-default-new-record-corpus-role)
         "uses-atoms: "
         "related-properties: "
         (format "args: %s" fuzzlaw-default-new-record-args)
         (format "type: %s" fuzzlaw-default-new-record-type)
         (format "expect: %s" fuzzlaw-default-new-record-expect)
         (format "description: %s" fuzzlaw-default-new-record-description)
         (format "law: %s" fuzzlaw-default-new-record-law)
         "")
   "\n"))

(defun fuzzlaw-insert-record (name)
  "Insert a new fuzz-law record skeleton named NAME at point.
Field defaults come from the `fuzzlaw-default-new-record-*' options in
the `fuzzlaw-templates' customization group."
  (interactive "sRecord name: ")
  (unless (bolp) (insert "\n"))
  (unless (or (bobp) (save-excursion (forward-line -1) (looking-at-p "^\\s-*$")))
    (insert "\n"))
  (let ((start (point)))
    (insert (fuzzlaw--record-template name))
    (goto-char start)
    (end-of-line)))

;;;; Keymap and menu

(defun fuzzlaw--build-keymap ()
  "Build `fuzzlaw-mode-map' from `fuzzlaw-keybindings-alist'."
  (let ((map (make-sparse-keymap)))
    (dolist (binding fuzzlaw-keybindings-alist)
      (define-key map (kbd (cdr binding)) (car binding)))
    map))

(defvar fuzzlaw-mode-map (fuzzlaw--build-keymap)
  "Keymap for `fuzzlaw-mode', built from `fuzzlaw-keybindings-alist'.")

(defun fuzzlaw-rebuild-keymap ()
  "Rebuild `fuzzlaw-mode-map' from the current `fuzzlaw-keybindings-alist'.
Call this after customizing the alist to pick up the change without
restarting Emacs."
  (interactive)
  (setq fuzzlaw-mode-map (fuzzlaw--build-keymap))
  (message "fuzzlaw-mode-map rebuilt"))

(easy-menu-define fuzzlaw-mode-menu fuzzlaw-mode-map
  "Menu for `fuzzlaw-mode'."
  '("Fuzzlaw"
    ["Evaluate law at point (prompt)" fuzzlaw-eval-law-at-point t]
    ["Evaluate law at point (random)" fuzzlaw-eval-law-random t]
    ["Clear evaluation overlays" fuzzlaw-clear-overlays t]
    "--"
    ["Validate buffer" fuzzlaw-validate-buffer t]
    ["Dashboard" fuzzlaw-dashboard t]
    ["List atoms" fuzzlaw-list-atoms t]
    "--"
    ["Insert new record" fuzzlaw-insert-record t]
    ["Jump to record..." fuzzlaw-jump-to-record t]
    ["Next record" fuzzlaw-next-record t]
    ["Previous record" fuzzlaw-previous-record t]
    "--"
    ["Customize fuzzlaw..." (customize-group 'fuzzlaw) t]))

;;;; Mode definition

;;;###autoload
(define-derived-mode fuzzlaw-mode prog-mode "Fuzzlaw"
  "Major mode for editing fuzz-law spec files.

Nearly everything about how this mode recognizes and renders the
format is a `defcustom'; see `M-x customize-group RET fuzzlaw RET'.

\\{fuzzlaw-mode-map}"
  :syntax-table fuzzlaw-mode-syntax-table
  (setq-local font-lock-defaults (list #'fuzzlaw--font-lock-keywords t))
  (setq-local comment-start ";; ")
  (setq-local comment-end "")
  (setq-local require-final-newline t)
  (when fuzzlaw-enable-imenu
    (setq-local imenu-create-index-function #'fuzzlaw-imenu-create-index))
  (when fuzzlaw-enable-outline
    (setq-local outline-regexp "^name:")
    (setq-local outline-level (lambda () 1))
    (when (and fuzzlaw-auto-enable-outline-minor-mode (fboundp 'outline-minor-mode))
      (outline-minor-mode 1)))
  (when fuzzlaw-enable-completion
    (add-hook 'completion-at-point-functions #'fuzzlaw-completion-at-point nil t))
  (when (and fuzzlaw-enable-eldoc (fboundp 'eldoc-mode))
    (if (boundp 'eldoc-documentation-functions)
        (add-hook 'eldoc-documentation-functions #'fuzzlaw-eldoc-function nil t)
      (setq-local eldoc-documentation-function #'fuzzlaw-eldoc-function))
    (eldoc-mode 1))
  (unless fuzzlaw-enable-menu-bar
    (define-key fuzzlaw-mode-map [menu-bar fuzzlaw] nil))
  (fuzzlaw--setup-flymake))

;;;###autoload
(dolist (pattern '("\\.fuzzlaw\\'" "\\.law\\'"))
  (add-to-list 'auto-mode-alist (cons pattern 'fuzzlaw-mode)))

(provide 'fuzzlaw-mode)

;;; fuzzlaw-mode.el ends here
