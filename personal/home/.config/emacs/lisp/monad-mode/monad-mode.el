;;; monad-mode.el --- Major mode for the Monad programming language -*- lexical-binding: t; -*-

;; Author: Laluxx
;; Version: 0.0.7
;; Package-Requires: ((emacs "29.1"))
;; Keywords: lisp, languages
;; URL: https://github.com/laluxx/monad-mode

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

;; Monad is a Lisp-like language with Scheme-like syntax and an advanced
;; type system.  This package provides a major mode for editing Monad source
;; files (*.mon).
;;
;; Features:
;;
;; Syntax
;;   - Syntax highlighting for keywords, strings, characters, and comments
;;   - Docstring recognition for functions, variables, and lambdas
;;     (both plain string and :doc keyword styles)
;;   - Underscore (_) highlighted as a shadow face for pattern matching wildcards
;;   - Optional -> arrow highlighting (see `monad-highlight-arrow')
;;
;; Indentation
;;   - Scheme-compatible indentation via `scheme-indent-function'
;;   - Dedicated indentation for (asm ...) blocks
;;
;; Assembly
;;   - Full syntax highlighting inside (asm ...) forms: instructions,
;;     registers, labels, directives, and numeric literals
;;
;; Eldoc
;;   - Hover a function name to see its full type signature
;;   - Hover a variable to see its type annotation and value
;;   - When filling a call, the current parameter is highlighted and
;;     all others are dimmed, matching elisp-mode's parameter tracking
;;   - All signatures are syntax-colored to match the buffer
;;
;; Navigation and cross-references
;;   - Xref backend supporting jump-to-definition for functions, variables,
;;     typed parameters, and module qualified/unqualified symbols
;;   - Cross-module xref: definitions are found in imported .mon files
;;   - Imenu index with aligned type signatures and docstring previews
;;
;; Completion
;;   - Completion-at-point for keywords, local definitions, and imports
;;   - Import-aware: respects qualified, :as, hiding, and explicit export lists
;;   - Distinct completion kinds for functions, variables, keywords, and
;;     asm instructions (with nerd-icons-corfu support)
;;
;; Miscellaneous
;;   - Optional rainbow-delimiters integration; disabled by default for latency
;;   - Eldoc signatures retain depth-aware delimiter faces when available
;;   - Electric backtick pairing via `electric-pair-mode'
;;   - `C-c C-d' shows the full docstring of the symbol at point

;;; TODO [0/10]
;; - [ ] color the constructors
;; - [ ] if there is [any|thing] on RET indent the guard to be aligned with the |
;; - [ ] an option to indent the -> even before the guards at the top
;; - [ ] Make `mark-sep' work with wisp too
;; - [ ] a function to automatically insert the (module Name [...])
;; - [ ] t to monad-type-infer-region
;; - [ ] i to monad-parinfer-region
;; - [ ] smart [] also for function parameters
;; - [ ] Completion should work with wisp too
;; - [ ] we should highlight `color' with the `font-lock-variable-name-face' `'define color Color 33 33 33 0
;; - [ ] Highlight `tmp' with `font-lock-variable-name-face' (let [tmp (arr i)] ...)
;; - [ ] "include <" should complete with C libraries
;; - [ ] If There is a repl we could also know the type of stuff
;;       in eldoc in monad-mode.
;; - [ ] here | comments don't work

;; module DerivationCycle18Acceptance where

;;   | P ⇒ P
;;   method constructive-identity :: (p : NDFormula) ->
;;     NDProof NoAssumptions (ImpliesFormula p p)
;;     p -> example-identity p

;;   | P ∧ Q ⇒ Q ∧ P
;;   method constructive-commutativity :: (p : NDFormula) -> (q : NDFormula) ->
;;     NDProof NoAssumptions (ImpliesFormula (AndFormula p q) (AndFormula q p))
;;     p q -> example-commute-and p q

;;   | Derived cut is a method, not a privileged proof constructor.
;;   method constructive-cut :: (gamma : Assumptions) ->
;;     NDProof gamma p -> NDProof (AssumeThis p gamma) q -> NDProof gamma q
;;     gamma a b -> cut-assumption gamma a b

;; - [ ] i want j to go to the next clause (function name)
;; and J lock to only the clauses of the current function
;; for functions written in this style:

;; step : (n : Nat) → Term n → Maybe (Term n)
;; step n (App (Lam _ body) argument) =
;;   Just (instantiate n body argument)
;; step n (App function argument) =
;;   step n function
;;     | Just function′ → Just (App function′ argument)
;;     _                → Nothing
;; step n (First (Pair first _ _)) = Just first
;; step n (First value) =
;;   step n value
;;     | Just value′ → Just (First value′)
;;     _           → Nothing
;; step n (Second (Pair _ second _)) = Just second
;; step n (Second value) =
;;   step n value
;;     | Just value′ → Just (Second value′)
;;     _           → Nothing
;; step n (Let _ value body) = Just (instantiate n body value)

;; TODO - [ ] Those `functions' are not highlighted
;; module Cycle72.ExecutableADTs
;;     {{@0 globals : Globals}}
;;     {{@0 sig : Signature}}
;;   where

;;   data 𝔹 : Set where
;;     true  : 𝔹
;;     false : 𝔹

;;   `flip' : 𝔹 → 𝔹
;;   flip true  = false
;;   flip false = true

;;   data Vec (A : Set) : Nat → Set where
;;     []  : Vec A zero
;;     _∷_ : {n : Nat} → A → Vec A n → Vec A (suc n)

;;   head : {A : Set} → {n : Nat} → Vec A (suc n) → A
;;   head (x ∷ xs) = x

;;   record Box (A : Set) : Set where
;;     constructor box
;;     field
;;       value : A

;;   unbox : {A : Set} → Box A → A
;;   unbox b = Box.value b

;;   | The compiler must generate: constructor values, checked patterns,
;;   | nominal projections and the dependent eliminators of 𝔹/Vec/Box.
;;   | No code-generation helper or parser registration is needed in source.

;; - [ ] i want to be able to fold clauses with a raw TAB it should be a toggle from this:

;; normalize-type : Int → UType → [TypeAssignment] → [MetaId] → UType?
;; normalize-type fuel _ _ _ | fuel <= 0 = nil
;; normalize-type _ UInteger _ _ = UInteger
;; normalize-type _ (UParameter level) _ _ = UParameter level
;; normalize-type fuel (UArrow domain codomain) assignments seen =
;;     normalize-type (fuel - 1) domain assignments seen
;;       | nil -> nil
;;       | normalized-domain ->
;;         normalize-type (fuel - 1) codomain assignments seen
;;           | nil -> nil
;;           | normalized-codomain -> UArrow normalized-domain normalized-codomain
;; normalize-type fuel (UHole id) assignments seen
;;     | seen-meta? id seen = nil
;;     _ =
;;       assignment-of id assignments
;;         | nil -> UHole id
;;         | rhs -> normalize-type (fuel - 1) rhs assignments [id|seen]

;; TO THIS:

;; normalize-type : Int → UType → [TypeAssignment] → [MetaId] → UType?
;; normalize-type fuel _ _ _ | fuel <= 0 = nil
;; normalize-type _ UInteger _ _ = UInteger
;; normalize-type _ (UParameter level) _ _ = UParameter level
;; normalize-type fuel (UArrow domain codomain) assignments seen = ...
;; normalize-type fuel (UHole id) assignments seen
;;     | seen-meta? id seen = nil
;;     _ =
;;       assignment-of id assignments
;;         | nil -> UHole id
;;         | rhs -> normalize-type (fuel - 1) rhs assignments [id|seen]




;;; Code:

(require 'cl-lib)
(require 'elec-pair)
(require 'subr-x)

(declare-function electric-pair-delete-pair "elec-pair" (arg))

(require 'lisp-mode)
(require 'eldoc)
(require 'xref)
(require 'monad-repl nil t)

(declare-function porg-mode "porg" (&optional arg))
(declare-function rainbow-delimiters-mode "rainbow-delimiters" (&optional arg))

;;; Optional Agda-Inspired Modules

(autoload 'monad-input-toggle "monad-input"
  "Toggle the Monad mathematical Unicode input method." t)
(autoload 'monad-indent-cycle-indent "monad-indent-cycle"
  "Cycle through layout-sensitive indentation points." t)
(autoload 'monad-indent-cycle-indent-reverse "monad-indent-cycle"
  "Cycle backward through layout-sensitive indentation points." t)
(autoload 'monad-font-lock-profile-buffer "monad-font-lock-profile"
  "Profile Monad font-lock matchers on demand." t)

(declare-function monad-abbrevs-install "monad-abbrevs" ())

;;; Compiler-driven editor features (opt-in and lazy)

(autoload 'monad-goals-mode "monad-goals"
  "Enable Monad proof-goal navigation." t)
(autoload 'monad-interaction-mode "monad-interaction"
  "Enable serialized compiler interactions." t)
(autoload 'monad-semantic-highlight-mode "monad-semantic-highlight"
  "Enable compiler-driven source-range highlighting." t)

;;; Cycle 04: indexed declarations and clause-aware editing

(autoload 'monad-declarations-mode "monad-declarations"
  "Enable a cached Monad declaration index for editor services." t)
(autoload 'monad-declarations-jump "monad-declarations"
  "Jump to a Monad declaration in the current buffer." t)
(autoload 'monad-clauses-mode "monad-clauses"
  "Enable Agda-style clause navigation and folding." t)
(autoload 'monad-clauses-toggle-fold "monad-clauses"
  "Toggle a source-preserving fold for the current equation." t)

;;; Cycle 05: semantic-first navigation and context-aware Agda2 menu

(autoload 'monad-navigation-mode "monad-navigation"
  "Enable Agda-style Monad source navigation and backtracking." t)
(autoload 'monad-navigation-goto-definition "monad-navigation"
  "Follow a semantic or indexed Monad definition at point." t)
(autoload 'monad-agda-menu-mode "monad-agda-menu"
  "Enable the opt-in contextual Monad development menu." t)

;;; Cycle 03: optional compiler transport and Agda-style IDE commands

(autoload 'monad-process-connect "monad-process"
  "Connect a configured JSON-line Monad editor server." t)
(autoload 'monad-process-stop "monad-process"
  "Disconnect the Monad editor server." t)
(autoload 'monad-goal-commands-mode "monad-goal-commands"
  "Enable compiler-checked Monad proof actions." t)
(autoload 'monad-inspection-mode "monad-inspection"
  "Enable global compiler inspection commands." t)
(autoload 'monad-diagnostics-mode "monad-diagnostics"
  "Enable compiler diagnostic overlays and navigation." t)
(autoload 'monad-status-mode "monad-status"
  "Enable opt-in Agda-style compiler activity in the mode line." t)
(autoload 'monad-status-describe "monad-status"
  "Describe observed compiler status in the current source buffer." t)
(autoload 'monad-info-mode "monad-info"
  "Enable opt-in compiler information history and source links." t)
(autoload 'monad-info-show "monad-info"
  "Display compiler information in the opt-in history view." t)




(defgroup monad nil
  "Major mode for editing Monad code."
  :prefix "monad-"
  :group 'languages)

(defcustom monad-highlight-arrow t
  "If non-nil, highlight Monad result arrows with `monad-arrow-face'."
  :type 'boolean
  :group 'monad)

(defcustom monad-highlight-path-literals t
  "If non-nil, highlight Monad path literals."
  :type 'boolean
  :group 'monad)

(defcustom monad-highlight-escape-literals t
  "If non-nil, highlight Monad escape literals."
  :type 'boolean
  :group 'monad)

(defcustom monad-highlight-color-literals t
  "If non-nil, preview Monad color literals with their represented color.

Supported forms are:

  (Color R G B A)
  0xRRGGBB
  0xRRGGBBAA

Eight-digit hexadecimal colors use RRGGBBAA ordering."
  :type 'boolean
  :group 'monad)

(defcustom monad-highlight-layout-field-docstrings t
  "If non-nil, highlight unquoted layout field docstrings."
  :type 'boolean
  :group 'monad)

(defcustom monad-highlight-org-source-blocks nil
  "When non-nil, fontify Org-style #+begin_src blocks inside Monad buffers.

Embedded Org source fontification is comparatively expensive and uncommon in
ordinary Monad source, so it is opt-in on the latency-first default path."
  :type 'boolean
  :group 'monad)

(defcustom monad-highlight-margin-notes t
  "If non-nil, highlight Monad bullet (•) margin notes with the comment face."
  :type 'boolean
  :group 'monad)

(defcustom monad-highlight-todos t
  "If non-nil, highlight TODO-like keywords inside Monad comments."
  :type 'boolean
  :group 'monad)

(defcustom monad-todo-highlight-punctuation ":"
  "Regexp matching punctuation immediately following a TODO keyword.
The matched punctuation receives the same face as the keyword.
Set this to nil or the empty string to highlight only the keyword."
  :type '(choice
          (const :tag "None" nil)
          (regexp :tag "Punctuation regexp"))
  :group 'monad)

(defcustom monad-todo-keyword-faces
  '(("TODO"       warning bold)
    ("FIXME"      error bold)
    ("FIX"        error bold)
    ("BUG"        error bold)
    ("HACK"       font-lock-constant-face bold)
    ("REVIEW"     font-lock-keyword-face bold)
    ("NOTE"       success bold)
    ("DONE"       success bold)
    ("IMPORTANT"  success bold)
    ("FAIL"       error bold)
    ("DEPRECATED" font-lock-doc-face bold)
    ("NEXT"       font-lock-keyword-face bold)
    ("LATER"      font-lock-doc-face bold))
  "TODO-like keywords and faces used by `monad-mode'.

Each entry has the form:

  (KEYWORD FACE...)

For example:

  (\"TODO\" warning bold)
  (\"BUG\" error bold)

The native Monad TODO highlighter only applies these faces when the
keyword occurs inside something Monad itself recognizes as comment text."
  :type '(alist
          :key-type (string :tag "Keyword")
          :value-type (repeat :tag "Faces" face))
  :group 'monad)

(defcustom monad-enable-rainbow-delimiters nil
  "When non-nil, enable `rainbow-delimiters-mode' in Monad buffers.

It is disabled by default because it adds another font-lock pipeline.  Users
who prefer the extra delimiter coloring can opt in without changing Monad's
core syntax highlighting."
  :type 'boolean
  :group 'monad)

(defcustom monad-enable-porg nil
  "When non-nil, enable `porg-mode' automatically in Monad buffers.

Porg is optional and adds editing/fontification work of its own, so the fast
default keeps it out of the hot path."
  :type 'boolean
  :group 'monad)


;; Fast font-lock feature classification -------------------------------------------------
;;
;; JIT-lock calls every function matcher in `font-lock-keywords' for every chunk it
;; paints.  Monad has deliberately rich syntax, but ordinary Scheme/Wisp-shaped files
;; should not pay for scanners for asm, layouts, guard rails, metadata, colors, etc.
;; Keep a conservative monotonic bitset per buffer: an initial single linear scan finds
;; syntaxes already present, and after-change only scans the touched lines.  Bits are
;; never cleared during an editing session; stale bits can cost a cheap matcher later,
;; but can never make highlighting incorrect.  This avoids whole-buffer rescans after
;; edits and keeps the negative JIT path to one logand per specialized matcher.

(defconst monad--font-lock-feature-asm #x0001)
(defconst monad--font-lock-feature-layout #x0002)
(defconst monad--font-lock-feature-class #x0004)
(defconst monad--font-lock-feature-assert #x0008)
(defconst monad--font-lock-feature-color #x0010)
(defconst monad--font-lock-feature-metadata #x0020)
(defconst monad--font-lock-feature-block-comment #x0040)
(defconst monad--font-lock-feature-margin-note #x0080)
(defconst monad--font-lock-feature-commentary #x0100)
(defconst monad--font-lock-feature-fast-literal #x0200)
(defconst monad--font-lock-feature-wisp-typed-doc #x0400)
(defconst monad--font-lock-feature-refinement-doc #x0800)
(defconst monad--font-lock-feature-rail #x1000)
(defconst monad--font-lock-feature-leading-pipe #x2000)
(defconst monad--font-lock-feature-comment-code #x4000)
(defconst monad--font-lock-feature-char-literal #x8000)

(defvar-local monad--font-lock-feature-mask 0
  "Conservative bitset of specialized syntaxes seen in this buffer.")

(defconst monad--font-lock-feature-trigger-regexp
  (concat
   "\\(?:"
   "\\_<asm\\_>"
   "\\|\\_<layout\\_>"
   "\\|\\_<class\\_>"
   "\\|\\_<assert-[[:alnum:]_-]+\\_>"
   "\\|\\_<Color\\_>"
   "\\|0[xX][[:xdigit:]]\\{6\\}\\(?:[[:xdigit:]]\\{2\\}\\)?\\_>"
   "\\|:[[:alnum:]_-]+"
   "\\|-|"
   "\\|•"
   "\\|;;;[ \t]*Commentary:"
   "\\|\\(?:~/?\\|\\.\\.?/\\|/\\)[^][(){}\"'\n\t ]+"
   "\\|\\\\\\(?:[eE]\\|x[[:xdigit:]][[:xdigit:]]\\|[0-7][0-7]?[0-7]?\\)"
   "\\|^[ \t]*\\(?:([ \t]*\\)?\\(?:define\\|method\\)\\s-+\\["
   "\\|^[ \t]*(\\?type\\_>"
   "\\|=[^=\n]+="
   "\\|'\\(?:\\\\.\\|[^'\\\\]\\)'"
   "\\|[├╰╭╮╯┬─▶]"
    "\\|^[ \t]*|"
   "\\)")
  "One-pass trigger regexp for specialized font-lock syntax.")

(defun monad--font-lock-note-feature-match ()
  "OR the feature represented by the current trigger match into the mask."
  (let* ((beg (match-beginning 0))
         (text (match-string-no-properties 0))
         (first (and (> (length text) 0) (aref text 0))))
    (setq monad--font-lock-feature-mask
          (logior
           monad--font-lock-feature-mask
           (cond
            ((string-match-p "\\_<asm\\_>" text) monad--font-lock-feature-asm)
            ((string-match-p "\\_<layout\\_>" text) monad--font-lock-feature-layout)
            ((string-match-p "\\_<class\\_>" text) monad--font-lock-feature-class)
            ((string-match-p "\\_<assert-" text) monad--font-lock-feature-assert)
            ((string-match-p "\\_<Color\\_>" text)
             monad--font-lock-feature-color)
            ((string-match-p "\\`0[xX]" text)
             (logior monad--font-lock-feature-color
                     monad--font-lock-feature-fast-literal))
            ((eq first ?:) monad--font-lock-feature-metadata)
            ((string= text "-|") monad--font-lock-feature-block-comment)
            ((eq first ?•) monad--font-lock-feature-margin-note)
            ((string-match-p "Commentary:" text) monad--font-lock-feature-commentary)
            ((memq first '(?~ ?. ?/ ?\\)) monad--font-lock-feature-fast-literal)
            ((and beg (string-match-p "\\(?:define\\|method\\)" text))
             monad--font-lock-feature-wisp-typed-doc)
            ((string-prefix-p "(?type" text)
             monad--font-lock-feature-refinement-doc)
            ((eq first ?=) monad--font-lock-feature-comment-code)
            ((eq first ?') monad--font-lock-feature-char-literal)
            ((memq first '(?├ ?╰ ?╭ ?╮ ?╯ ?┬ ?─ ?▶)) monad--font-lock-feature-rail)
             ((string-match-p "\\`[ \t]*|" text)
              monad--font-lock-feature-leading-pipe)
            (t 0))))))

(defun monad--font-lock-scan-features (beg end)
  "Record specialized syntax triggers between BEG and END in one pass."
  (save-excursion
    (save-match-data
      (goto-char beg)
      (while (re-search-forward monad--font-lock-feature-trigger-regexp end t)
        (monad--font-lock-note-feature-match)))))

(defun monad--font-lock-initialize-features ()
  "Classify specialized syntax in the current buffer with one linear scan."
  (setq monad--font-lock-feature-mask 0)
  (save-restriction
    (widen)
    (monad--font-lock-scan-features (point-min) (point-max))))

(defun monad--font-lock-features-after-change (beg end _old-len)
  "Classify specialized syntax on lines from BEG through END after an edit."
  (let ((scan-beg (save-excursion (goto-char beg) (line-beginning-position)))
        (scan-end (save-excursion
                    (goto-char end)
                    (min (point-max) (1+ (line-end-position))))))
    (monad--font-lock-scan-features scan-beg scan-end)))

(defun monad--font-lock-feature-p (feature)
  "Return non-nil when FEATURE has been observed in this buffer."
  (not (zerop (logand monad--font-lock-feature-mask feature))))

(defcustom monad-hide-leading-ascii-alias nil
  "When non-nil, visually collapse dual aliases in typed bracketed defines.

Example:

  define [pi π :: Float] 3.14

is displayed as:

  define [π   :: Float] 3.14

Only the display changes; the buffer text itself is never modified.

This only applies when the first alias is ASCII and a second alias is
present before `::'."
  :type 'boolean
  :group 'monad)

(defcustom monad-visual-secondary-alias-width 4
  "Visual width of the displayed alias field.

When `monad-hide-leading-ascii-alias' is non-nil, the visible alias is
right-padded to this width so the following `::' stays aligned.

A width of 4 matches displays such as:

  π   :: Float
  τ   :: Float
  π/2 :: Float"
  :type 'integer
  :group 'monad)

(defconst monad--visual-secondary-alias-regexp
  "^\\s-*\\(?:define\\|method\\)\\s-+\\[\\([^][ \t\n]+\\)\\([ \t]+\\)\\([^][ \t\n]+\\)\\([ \t]+\\)::"
  "Regexp matching typed bracketed defines with two aliases.

Matches forms like:

  define [pi π :: Float] ...
  define [half-pi π/2 :: Float] ...")

(defface monad-path-literal-face
  '((t :inherit font-lock-constant-face))
  "Face for Monad path literals."
  :group 'monad)

(defface monad-escape-literal-face
  '((t :inherit font-lock-string-face))
  "Face for Monad escape literals."
  :group 'monad)

(defface monad-underscore-face
  '((t :inherit shadow))
  "Face for underscore wildcard pattern."
  :group 'monad)

(defface monad-negation-face
  '((t :inherit font-lock-negation-char-face))
  "Face for Monad exclamation marks used as negation."
  :group 'monad)

(defface monad-bang-suffix-face
  '((t :inherit default))
  "Face for exclamation marks terminating Monad identifiers."
  :group 'monad)

(defface monad-class-default-method-face
  '((t :inherit font-lock-variable-name-face))
  "Face for default method implementation names inside Monad classes."
  :group 'monad)

(defface monad-guard-rail-face
  '((t :inherit shadow))
  "Face for Monad Unicode guard rail connectors."
  :group 'monad)

(defface monad-arrow-face
  '((t :inherit shadow))
  "Face for Monad result arrows."
  :group 'monad)

(defface monad-type-arrow-face
  '((t :inherit default))
  "Face for Monad type signature arrows."
  :group 'monad)

(defface monad-commentary-code-face
  '((t :inherit font-lock-keyword-face :weight bold))
  "Face for =code= spans inside any Monad comment."
  :group 'monad)

(defface monad-metadata-keyword-value-face
  '((t :inherit font-lock-variable-name-face))
  "Face for values following the :keywords metadata key."
  :group 'monad)

(defface monad-link-face
  '((t :inherit font-lock-keyword-face))
  "Face for links following colon-prefixed Monad keywords."
  :group 'monad)

(defface monad-toplevel-declaration-face
  '((t :inherit font-lock-function-name-face))
  "Face for names of top-level signatures and equations."
  :group 'monad)

(defface monad-true-face
  '((t :inherit success))
  "Face for the Monad constructor `True'."
  :group 'monad)

(defface monad-false-face
  '((t :inherit error))
  "Face for the Monad constructor `False'."
  :group 'monad)

(defface monad-opaque-face
  '((t :inherit shadow))
  "Face for the Monad `opaque' modifier."
  :group 'monad)

(defvar monad-mode-syntax-table
  (let ((st (make-syntax-table))
        (i 0))
    ;; Symbol constituents (like scheme-mode)
    (while (< i ?0)
      (modify-syntax-entry i "_   " st)
      (setq i (1+ i)))
    (setq i (1+ ?9))
    (while (< i ?A)
      (modify-syntax-entry i "_   " st)
      (setq i (1+ i)))
    (setq i (1+ ?Z))
    (while (< i ?a)
      (modify-syntax-entry i "_   " st)
      (setq i (1+ i)))
    (setq i (1+ ?z))
    (while (< i 128)
      (modify-syntax-entry i "_   " st)
      (setq i (1+ i)))
    ;; Whitespace
    (modify-syntax-entry ?\t "    " st)
    (modify-syntax-entry ?\n ">   " st)
    (modify-syntax-entry ?\f "    " st)
    (modify-syntax-entry ?\r "    " st)
    (modify-syntax-entry ?\s "    " st)
    ;; Brackets and braces
    (modify-syntax-entry ?\[ "(]  " st)
    (modify-syntax-entry ?\] ")[  " st)
    (modify-syntax-entry ?\{ "(}  " st)
    (modify-syntax-entry ?\} "){  " st)
    ;; Parentheses
    (modify-syntax-entry ?\( "()  " st)
    (modify-syntax-entry ?\) ")(  " st)
    ;; Comments
    (modify-syntax-entry ?\; "<   " st)
    (modify-syntax-entry ?\| ". 23" st)
    ;; Strings
    (modify-syntax-entry ?\" "\"   " st)
    ;; Character quote
    (modify-syntax-entry ?' "'   " st)
    ;; Special characters
    (modify-syntax-entry ?, "'   " st)
    (modify-syntax-entry ?@ "'   " st)
    (modify-syntax-entry ?# "' 14" st)
    (modify-syntax-entry ?\\ "\\   " st)
    st)
  "Syntax table for `monad-mode'.")

(defcustom monad-enable-default-abbrevs nil
  "When non-nil, install the opt-in source abbreviation templates."
  :type 'boolean
  :group 'monad)

(defvar monad-mode-abbrev-table nil)
(define-abbrev-table 'monad-mode-abbrev-table ())

(defconst monad-keywords
  '("define" "do" "bind" "defun" "macro" "defface" "seeded" "law" "laws" "infer" "method" "sub" "def" "lambda" "match" "with"
    "layout" "type" "data" "deriving"
    "let" "letrec" "let*" "cond" "case" "of" "if" "then" "else" "reader-syntax" "type-syntax"
    "and" "or" "not" "quote" "unquote" "quasiquote"
    "begin" "when" "unless" "error" "instance" "asm"
    "module" "import" "qualified" "hiding" "tests" "test"
    "take" "drop" "include" "for" "in" "while" "until" "mod" "class"
    "where" "show" "set!" "<-" "←" "set" "otherwise" "assert" "assert-eq"
    "infixr" "infixl" "primitive"
    "constructor" "field")
  "Keywords for the Monad programming language.")

(defconst monad--font-lock-keyword-regexp
  (regexp-opt (remove "asm" monad-keywords) 'symbols)
  "Precomputed regexp for ordinary Monad font-lock keywords.")

(defconst monad--toplevel-keyword-regexp
  (regexp-opt monad-keywords 'symbols)
  "Precomputed regexp matching Monad keywords as declaration candidates.")

(defconst monad--keyword-table
  (let ((table (make-hash-table :test #'equal :size 64)))
    (dolist (keyword monad-keywords table)
      (puthash keyword t table)))
  "Hash table containing every Monad language keyword.")

(defun monad--keyword-p (name)
  "Return non-nil when NAME is a Monad language keyword."
  (and name (gethash name monad--keyword-table)))

(defconst monad--identifier-regexp "\\(?:\\sw\\|\\s_\\)+"
  "Regexp matching a Monad identifier using `monad-mode-syntax-table'.")

(defun monad--define-name-regexp (&optional name)
  "Return a regexp matching a Lisp or Haskell-style define for NAME.
When NAME is nil, the returned regexp captures the definition name in
group 1.  Supported forms include `(define (name ...)',
`(define [name :: Type] ...)', `(define name ...)', and
`define name :: Type'.  `method' is accepted in place of `define'."
  (concat "^\\s-*\\(?:([ \t]*\\)?\\(?:define\\|method\\)\\s-+\\(?:([ \t\n]*\\|\\[?\\)"
          "\\(" (or (and name (regexp-quote name))
                    monad--identifier-regexp)
          "\\)\\_>"))

(defun monad--type-name-regexp (&optional name)
  "Return a regexp matching a refinement type definition for NAME.
When NAME is nil, the returned regexp captures the type name in group 1."
  (concat "^\\(?:([ \t]*\\)?type\\s-+"
          "\\(" (or (and name (regexp-quote name))
                    monad--identifier-regexp)
          "\\)\\_>"))

(defun monad--layout-name-regexp (&optional name)
  "Return a regexp matching a layout definition for NAME.
When NAME is nil, the returned regexp captures the layout name in group 1."
  (concat "^\\(?:([ \t]*\\)?layout\\s-+"
          "\\(" (or (and name (regexp-quote name))
                    monad--identifier-regexp)
          "\\)\\_>"))

(defun monad--data-name-regexp (&optional name)
  "Return a regexp matching a data type definition for NAME.
When NAME is nil, the returned regexp captures the data type name in
group 1.  Supports `(data Name = ...)' and bare `data Name = ...' forms."
  (concat "^\\(?:([ \t]*\\)?data\\s-+"
          "\\(" (or (and name (regexp-quote name))
                    monad--identifier-regexp)
          "\\)\\_>"))

(defun monad--capitalize-initial-at (pos)
  "Uppercase the character at POS, preserving the rest of the name."
  (let ((char (char-after pos)))
    (when (and char (not (= char (upcase char))))
      (save-excursion
        (goto-char pos)
        (delete-char 1)
        (insert-char (upcase char))))))

(defun monad--definition-name-regexps (&optional name)
  "Return regexps matching top-level definition forms for NAME."
  (list (monad--define-name-regexp name)
        (monad--type-name-regexp name)
        (monad--layout-name-regexp name)
        (monad--data-name-regexp name)))

(defun monad--haskell-define-signature (name)
  "Return the Haskell-style signature line for define NAME, or nil."
  (save-excursion
    (goto-char (point-min))
    (let ((rx (concat "^\\s-*\\(?:define\\|method\\)\\s-+\\("
                      (regexp-quote name)
                      "\\)\\_>\\s-+::\\s-*\\(.+\\)$")))
      (when (re-search-forward rx nil t)
        (concat ":: " (string-trim (match-string-no-properties 2)))))))

(defun monad--haskell-define-at-point-p ()
  "Return non-nil when point is at a Haskell-style `define name ::' form."
  (save-excursion
    (goto-char (line-beginning-position))
    (looking-at
     (concat "^\\s-*\\(?:define\\|method\\)\\s-+"
             monad--identifier-regexp "\\_>\\s-+::"))))

;;; Imenu — flat index with cached docstring annotations

(defvar-local monad--commentary-section-cache nil
  "Cached Commentary body bounds as markers, or `:none'.")

(defvar-local monad--imenu-max-name-len 0
  "Maximum cached Imenu definition-name width for this buffer.")

(defvar-local monad--imenu-max-type-len 0
  "Maximum cached Imenu type width for this buffer.")

(defvar-local monad--docstring-cache nil
  "Cache for definition docstrings.
Hash table mapping name strings to the first line of their docstring,
or nil when there is none.")

(defun monad--invalidate-docstring-cache ()
  "Clear buffer-local docstring and Imenu alignment caches."
  (setq monad--docstring-cache nil
        monad--imenu-max-name-len 0
        monad--imenu-max-type-len 0))

(defun monad--docstring-first-line (raw)
  "Return the first non-blank line of RAW, trimmed, max 80 chars.
Returns nil when RAW has no non-blank content."
  (when raw
    (let* ((lines (split-string raw "\n"))
           (first (cl-find-if (lambda (l) (not (string-blank-p l))) lines)))
      (when first
        (let ((s (string-trim first)))
          (if (> (length s) 80) (concat (substring s 0 77) "...") s))))))

(defun monad--read-docstring-at-point ()
  "Read the docstring of the definition whose header starts at point.
Point must be at the opening `(' of a `(define ...)' form.
Returns the first line of the docstring, or nil."
  (condition-case nil
      (progn
        (down-list 1)             ; enter (define ...)
        (forward-sexp 1)          ; skip "define"
        (skip-chars-forward " \t\n")
        (let ((is-function (eq (char-after) ?\()))
          (forward-sexp 1)        ; skip header: (name ...) | [name :: T] | name
          (unless is-function
            (skip-chars-forward " \t\n")
            (condition-case nil (forward-sexp 1) (error nil))))
        (let (doc done)
          (while (not done)
            (skip-chars-forward " \t\n")
            (cond
             ((looking-at ":doc[ \t\n]+\"")
              (goto-char (match-end 0))
              (let ((s (1- (point))))
                (goto-char s)
                (forward-sexp 1)
                (setq doc  (monad--docstring-first-line
                            (buffer-substring-no-properties (1+ s) (1- (point))))
                      done t)))
             ((looking-at ":\\(?:\\sw\\|\\s_\\)+")
              (forward-sexp 1)
              (skip-chars-forward " \t\n")
              (condition-case nil (forward-sexp 1) (error (setq done t))))
             ((looking-at "\"")
              (let ((s (point)))
                (forward-sexp 1)
                (setq doc  (monad--docstring-first-line
                            (buffer-substring-no-properties (1+ s) (1- (point))))
                      done t)))
             (t (setq done t))))
          (and doc (not (string-empty-p doc)) doc)))
    (error nil)))

(defun monad--cache-docstrings ()
  "Scan the buffer and build a fresh docstring cache."
  (let ((cache (make-hash-table :test #'equal)))
    (save-excursion
      (goto-char (point-min))
      (while (re-search-forward (monad--define-name-regexp) nil t)
        (let* ((name (match-string-no-properties 1))
               (def-start (match-beginning 0))
               (doc  (save-excursion
                       (goto-char def-start)
                       (monad--read-docstring-at-point))))
          (puthash name doc cache))))
    cache))

(defun monad--get-cached-docstring (name)
  "Return the cached docstring for NAME, rebuilding the cache if needed."
  (unless monad--docstring-cache
    (setq monad--docstring-cache (monad--cache-docstrings)))
  (gethash name monad--docstring-cache))


(defun monad--imenu-build-index ()
  "Build a flat imenu index for Monad mode."
  (unless monad--docstring-cache
    (setq monad--docstring-cache (monad--cache-docstrings)))
  (let (index (max-name 0) (max-type 0))
    (dolist (rx (monad--definition-name-regexps))
      (save-excursion
        (goto-char (point-min))
        (while (re-search-forward rx nil t)
          (let* ((name (match-string-no-properties 1))
                 (display-name (if (monad--haskell-define-at-point-p)
                                   (propertize name 'face 'font-lock-function-name-face)
                                 name))
                 (type (monad--imenu-type-annotation name))
                 (tlen (if type (length type) 0)))
            (when (> (length name) max-name) (setq max-name (length name)))
            (when (> tlen max-type)          (setq max-type tlen))
            (push (cons display-name (copy-marker (match-beginning 1))) index)))))
    (setq monad--imenu-max-name-len max-name
          monad--imenu-max-type-len max-type)
    (sort index (lambda (a b)
                  (< (marker-position (cdr a))
                     (marker-position (cdr b)))))))

(defun monad--imenu-type-annotation (name)
  "Return a raw (unpropertized) type/signature string for NAME, or nil."
  (or
   (monad--haskell-define-signature name)
   (save-excursion
     (goto-char (point-min))
     (let ((fn-rx (concat "^(define[ \t\n]+(\\("
                          (regexp-quote name) "\\)\\b")))
       (if (re-search-forward fn-rx nil t)
           (condition-case nil
               (progn
                 (goto-char (match-beginning 0))
                 (down-list 1)
                 (forward-sexp 1)
                 (skip-chars-forward " \t\n")
                 (let ((hdr-start (point)))
                   (forward-sexp 1)
                   (buffer-substring-no-properties hdr-start (point))))
             (error nil))
         (goto-char (point-min))
         (let ((tv-rx (concat "^(define[ \t\n]+\\(\\["
                              (regexp-quote name)
                              "[ \t]*::[^]\n]+\\]\\)")))
           (when (re-search-forward tv-rx nil t)
             (match-string-no-properties 1))))))))

(defun monad-imenu-annotate (cand)
  "Return an imenu annotation string for candidate CAND."
  (let* ((name      (substring-no-properties cand))
         (type-raw  (monad--imenu-type-annotation name))
         (doc       (monad--get-cached-docstring name))
         (col-a     (+ monad--imenu-max-name-len 2))
         (col-b     (+ col-a monad--imenu-max-type-len 2)))
    (when (or type-raw doc)
      (concat
       (propertize " " 'display `(space :align-to ,col-a))
       (when type-raw
         (monad--propertize-signature type-raw))
       (when doc
         (propertize " " 'display `(space :align-to ,col-b)))
       (when doc
         (propertize doc 'face 'font-lock-doc-face))))))

(defun monad-char-literal-matcher (limit)
  "Match character literals like \\='a\\=' or \\='\\\\n\\=' up to LIMIT."
  (catch 'found
    (while (and (monad--font-lock-feature-p
                 monad--font-lock-feature-char-literal)
                (re-search-forward "'\\(\\\\.[^']*\\|.\\)'" limit t))
      (throw 'found t))
    nil))

(defconst monad--commentary-heading-regexp
  "^[ \t]*;;;[ \t]*Commentary:[^\n]*"
  "Regexp matching the top-level Commentary heading.")

(defconst monad--code-heading-regexp
  "^[ \t]*;;;[ \t]*Code:[^\n]*"
  "Regexp matching the top-level Code heading.")

;; Commentary cache markers survive ordinary edits without forcing a whole-
;; buffer rescan.  `monad--commentary-cache-after-change' invalidates them only
;; when an edit can change a Commentary/Code heading.

(defun monad--clear-commentary-section-cache ()
  "Release and clear the cached Commentary markers."
  (when (consp monad--commentary-section-cache)
    (set-marker (car monad--commentary-section-cache) nil)
    (set-marker (cdr monad--commentary-section-cache) nil))
  (setq monad--commentary-section-cache nil))

(defun monad--commentary-cache-after-change (beg end _old-len)
  "Invalidate Commentary bounds touched by BEG through END when headings change."
  (let* ((line-beg (save-excursion (goto-char beg) (line-beginning-position)))
         (line-end (save-excursion (goto-char end) (line-end-position)))
         (cache monad--commentary-section-cache)
         (body-start (and (consp cache) (marker-position (car cache))))
         (body-end (and (consp cache) (marker-position (cdr cache)))))
    (when
        (or
         ;; A heading was inserted or edited on one of the touched lines.
         (save-excursion
           (goto-char line-beg)
           (re-search-forward
            "^[ \t]*;;;[ \t]*\\(?:Commentary:\\|Code:\\)"
            line-end t))
         ;; The Commentary heading is the line immediately preceding BODY-START.
         (and body-start
              (<= line-beg body-start)
              (>= (1+ line-end) body-start))
         ;; BODY-END points at the Code heading itself.
         (and body-end
              (<= line-beg body-end)
              (>= line-end body-end)))
      (monad--clear-commentary-section-cache))))

(defun monad--syntax-ppss-at (pos)
  "Like `(syntax-ppss POS)' but never move point.

`syntax-ppss' moves point to POS, which is fatal inside font-lock
matchers: a matcher scanning forward with `re-search-forward' gets its
point yanked back to an earlier match, re-finds the same token, and
loops forever.  All non-interactive code must use this wrapper."
  (save-excursion (syntax-ppss pos)))

(defun monad--commentary-section-cache-bounds ()
  "Return cached raw Commentary body bounds, scanning the buffer at most once.

The cached cons contains markers and is returned directly.  Markers are valid
number arguments in the comparisons used by font-lock, so allocating a fresh
cons and converting both markers for every code-position predicate would only
add garbage to the hottest matcher path."
  (cond
   ((and (zerop (logand monad--font-lock-feature-mask
                         monad--font-lock-feature-commentary))
         (not (consp monad--commentary-section-cache)))
    (setq monad--commentary-section-cache :none)
    nil)
   ((eq monad--commentary-section-cache :none)
    nil)
   ((consp monad--commentary-section-cache)
    monad--commentary-section-cache)
   (t
    (let (bounds)
      (save-match-data
        (save-excursion
          (goto-char (point-min))
          (when (re-search-forward monad--commentary-heading-regexp nil t)
            (forward-line 1)
            (let ((body-start (point))
                  (body-end (if (re-search-forward monad--code-heading-regexp nil t)
                                (match-beginning 0)
                              (point-max))))
              (setq bounds
                    (cons (copy-marker body-start)
                          (copy-marker body-end t)))))))
      (setq monad--commentary-section-cache (or bounds :none))
      bounds))))

(defun monad--commentary-section-boundaries (&optional pos)
  "Return the raw Commentary body bounds around POS, or nil.
The body starts after `;;; Commentary:' and ends before `;;; Code:'.
The Commentary heading itself is left to normal comment syntax."
  (let* ((here (or pos (point)))
         (bounds (monad--commentary-section-cache-bounds)))
    (when (and bounds
               (>= here (car bounds))
               (< here (cdr bounds)))
      bounds)))

(defun monad--comment-face-p (pos)
  "Return non-nil when POS carries Monad's comment face."
  (let ((face (or (get-char-property pos 'face)
                  (get-char-property pos 'font-lock-face))))
    (or (eq face 'font-lock-comment-face)
        (and (listp face)
             (memq 'font-lock-comment-face face)))))

(defun monad--comment-text-position-p (pos)
  "Return non-nil when POS belongs to any Monad comment form.

This recognizes both comments understood syntactically by Emacs and
Monad-specific comments recognized by the mode's font-lock matchers,
including Commentary prose."
  (or
   ;; Native ; / ;; / ;;; comments.
   (nth 4 (monad--syntax-ppss-at pos))

   ;; Commentary body, even before its comment face has been installed.
   (monad--commentary-section-boundaries pos)

   ;; Monad-specific comments:
   ;;   | top-level prose
   ;;   -| ... |- blocks
   ;;   -| paragraph comments
   ;;   decorative box comments
   ;;   • margin notes
   ;;   trailing define comments
   (monad--comment-face-p pos)))

(defun monad-commentary-code-matcher (limit)
  "Match =code= spans inside any Monad comment up to LIMIT.

The surrounding `=' delimiters are hidden and only the enclosed text is
fontified with `monad-commentary-code-face'.  Ordinary Monad code is
never affected."
  (catch 'found
    (while (and (monad--font-lock-feature-p
                 monad--font-lock-feature-comment-code)
                (re-search-forward "=\\([^=\n]+\\)=" limit t))
      (let ((whole-beg (match-beginning 0))
            (whole-end (match-end 0))
            (beg (match-beginning 1))
            (end (match-end 1)))
        (if (and
             (monad--comment-text-position-p whole-beg)
             (monad--comment-text-position-p (1- whole-end)))
            (progn
              (put-text-property whole-beg beg 'invisible t)
              (put-text-property end whole-end 'invisible t)
              (set-match-data (list beg end beg end))
              (goto-char whole-end)
              (throw 'found t))
          (goto-char whole-end))))
    nil))

(defun monad-commentary-section-matcher (limit)
  "Match only the raw top-level Commentary body up to LIMIT.
The `;;; Commentary:' heading is not part of this match."
  (unless (monad--font-lock-feature-p monad--font-lock-feature-commentary)
    (goto-char limit))
  (let (found)
    (while (and (not found)
                (< (point) limit))
      (let ((bounds (monad--commentary-section-boundaries (point))))
        (cond
         (bounds
          (let ((start (max (point) (car bounds)))
                (end (min limit (cdr bounds))))
            (if (< start end)
                (progn
                  (put-text-property start end 'font-lock-multiline t)
                  (set-match-data (list start end start end))
                  (goto-char end)
                  (setq found t))
              (goto-char limit))))
         ((re-search-forward monad--commentary-heading-regexp limit t)
          (forward-line 1))
         (t
          (goto-char limit)))))
    found))

(defun monad--font-lock-code-position-p (pos)
  "Return non-nil when POS is not inside a string, comment, or Commentary block."
  (let ((state (monad--syntax-ppss-at pos)))
    (and (not (or (nth 3 state)
                  (nth 4 state)))
         (not (monad--commentary-section-boundaries pos)))))

(defun monad--class-default-method-position-p (pos)
  "Return non-nil when POS starts a direct default implementation in a class."
  (save-excursion
    (goto-char pos)
    (let ((candidate-indent (current-indentation))
          class-pos
          class-indent
          body-indent
          found)

      ;; Find the surrounding top-level class declaration.
      (goto-char (line-beginning-position))
      (while (and (not found)
                  (= (forward-line -1) 0))
        (unless (looking-at-p "^[ \t]*$")
          (when (= (current-indentation) 0)
            (if (looking-at-p "class\\_>")
                (setq class-pos (point)
                      class-indent (current-indentation)
                      found t)
              (setq found 'blocked)))))

      (when (eq found t)
        ;; Establish the indentation of the direct class body from its first
        ;; non-blank, non-comment line.
        (goto-char class-pos)
        (forward-line 1)

        (while (and (not (eobp))
                    (or (looking-at-p "^[ \t]*$")
                        (looking-at-p "^[ \t]*;")))
          (forward-line 1))

        (setq body-indent (current-indentation))

        ;; Only direct children of the class qualify.  Nested guard clauses,
        ;; law bodies, branches, etc. are deliberately excluded.
        (and (> body-indent class-indent)
             (= candidate-indent body-indent))))))

(defconst monad-path-literal-regexp
  "\\(?:\\`\\|[[:space:]([{]\\)\\(\\(?:~/?\\|\\.\\.?/\\|/\\)[^][(){}\"'\n\t ]+\\)"
  "Regexp matching Monad path literals.
Group 1 is the actual path literal.")

(defconst monad-escape-literal-regexp
  "\\(?:\\`\\|[[:space:]([{]\\)\\(\\\\\\(?:e\\|E\\|x[[:xdigit:]][[:xdigit:]]\\|[0-7][0-7]?[0-7]?\\)[^][(){}\"'\n\t ]*\\)"
  "Regexp matching Monad escape literals.
Group 1 is the actual escape literal.")

(defconst monad-color-literal-regexp
  "\\((\\)\\s-*Color\\s-+\\([0-9]\\{1,3\\}\\)\\s-+\\([0-9]\\{1,3\\}\\)\\s-+\\([0-9]\\{1,3\\}\\)\\s-+\\([0-9]\\{1,3\\}\\)\\s-*\\()\\)"
  "Regexp matching Monad `(Color R G B A)' literals.")

(defconst monad-hex-color-literal-regexp
  "\\_<0[xX]\\([[:xdigit:]]\\{6\\}\\(?:[[:xdigit:]]\\{2\\}\\)?\\)\\_>"
  "Regexp matching Monad 0xRRGGBB and 0xRRGGBBAA color literals.")

(defconst monad--fast-literal-regexp
  (concat
   "\\(?:"
   monad-path-literal-regexp
   "\\|" monad-escape-literal-regexp
   "\\|\\(" monad-hex-color-literal-regexp "\\)"
   "\\)")
  "Combined regexp for path, escape, and hexadecimal color literals.")

(defvar-local monad--fast-literal-match-face nil
  "Face selected by `monad-fast-literal-matcher'.")

(defun monad--fast-literal-face ()
  "Return the face selected for the current fast literal match."
  monad--fast-literal-match-face)

(defun monad-fast-literal-matcher (limit)
  "Match path, escape, and hexadecimal color literals before LIMIT."
  (catch 'found
    (while (and (monad--font-lock-feature-p
                 monad--font-lock-feature-fast-literal)
                (re-search-forward monad--fast-literal-regexp limit t))
      (let* ((path-beg (match-beginning 1))
             (escape-beg (match-beginning 2))
             (hex-beg (match-beginning 3))
             (group (cond (path-beg 1) (escape-beg 2) (hex-beg 3)))
             (beg (and group (match-beginning group)))
             (end (and group (match-end group))))
        (when (and beg end
                   (monad--font-lock-code-position-p beg)
                   (cond
                    ((= group 1) monad-highlight-path-literals)
                    ((= group 2) monad-highlight-escape-literals)
                    ((= group 3) monad-highlight-color-literals)))
          (let ((face
                 (cond
                  ((= group 1) 'monad-path-literal-face)
                  ((= group 2) 'monad-escape-literal-face)
                  (t
                   (when-let* ((rgba
                                (monad--parse-hex-color
                                 (match-string-no-properties 4))))
                     (monad--color-preview-face
                      (nth 0 rgba) (nth 1 rgba)
                      (nth 2 rgba) (nth 3 rgba)))))))
            (when face
              (setq monad--fast-literal-match-face face)
              (set-match-data (list beg end beg end))
              (goto-char end)
              (throw 'found t))))))
    nil))


(defun monad--rgb-to-hex (r g b)
  "Return an #RRGGBB string for integer channels R, G, and B."
  (format "#%02x%02x%02x"
          (max 0 (min 255 r))
          (max 0 (min 255 g))
          (max 0 (min 255 b))))

(defun monad--darken-channel (value fraction)
  "Darken VALUE by FRACTION and return an integer channel."
  (max 0
       (min 255
            (round (* value (- 1.0 fraction))))))

(defvar-local monad--color-background-cache nil
  "Cached default background as (NAME R G B).")

(defun monad--default-background-rgb ()
  "Return the current default background as an (R G B) list in 0..255."
  (let ((name (face-background 'default nil t)))
    (if (and monad--color-background-cache
             (equal name (car monad--color-background-cache)))
        (cdr monad--color-background-cache)
      (let* ((values (and name (color-values name)))
             (rgb
              (if values
                  (mapcar
                   (lambda (value)
                     (round (* 255.0 (/ value 65535.0))))
                   values)
                '(0 0 0))))
        (setq monad--color-background-cache
              (cons name rgb))
        rgb))))

(defun monad--blend-channel (foreground background alpha)
  "Blend FOREGROUND over BACKGROUND using ALPHA in the range 0.0..1.0."
  (round
   (+ (* foreground alpha)
      (* background (- 1.0 alpha)))))

(defun monad--rgba-preview-rgb (r g b a)
  "Return the visible RGB produced by RGBA channels R G B A."
  (let* ((background (monad--default-background-rgb))
         (alpha (/ a 255.0)))
    (list
     (monad--blend-channel r (nth 0 background) alpha)
     (monad--blend-channel g (nth 1 background) alpha)
     (monad--blend-channel b (nth 2 background) alpha))))

(defun monad--valid-color-channel-p (value)
  "Return non-nil when VALUE is a valid 8-bit color channel."
  (and (integerp value)
       (<= 0 value)
       (<= value 255)))

(defun monad--parse-hex-color (digits)
  "Parse hexadecimal color DIGITS and return (R G B A), or nil.

DIGITS must contain either six RRGGBB digits or eight RRGGBBAA digits."
  (when (memq (length digits) '(6 8))
    (list
     (string-to-number (substring digits 0 2) 16)
     (string-to-number (substring digits 2 4) 16)
     (string-to-number (substring digits 4 6) 16)
     (if (= (length digits) 8)
         (string-to-number (substring digits 6 8) 16)
       255))))

(defun monad--srgb-channel-luminance (channel)
  "Return linear-light luminance for 8-bit sRGB CHANNEL."
  (let ((c (/ channel 255.0)))
    (if (<= c 0.04045)
        (/ c 12.92)
      (expt (/ (+ c 0.055) 1.055) 2.4))))

(defun monad--relative-luminance (r g b)
  "Return WCAG relative luminance for 8-bit channels R, G, and B."
  (+ (* 0.2126 (monad--srgb-channel-luminance r))
     (* 0.7152 (monad--srgb-channel-luminance g))
     (* 0.0722 (monad--srgb-channel-luminance b))))

(defun monad--contrast-foreground (r g b)
  "Return the stronger black or white contrast for channels R, G, and B."
  (let* ((luminance (monad--relative-luminance r g b))
         (black-ratio (/ (+ luminance 0.05) 0.05))
         (white-ratio (/ 1.05 (+ luminance 0.05))))
    (if (>= black-ratio white-ratio)
        "#000000"
      "#ffffff")))

(defun monad--color-preview-face (r g b a)
  "Return the preview face for channels R, G, B, and alpha A.

The represented color is used as the background after alpha compositing
over the current default background.  The foreground is automatically
chosen as black or white according to WCAG contrast."
  (let* ((rgb (monad--rgba-preview-rgb r g b a))
         (visible-r (nth 0 rgb))
         (visible-g (nth 1 rgb))
         (visible-b (nth 2 rgb)))
    `(:background ,(monad--rgb-to-hex visible-r visible-g visible-b)
      :foreground ,(monad--contrast-foreground
                    visible-r visible-g visible-b))))

(defun monad--color-paren-face (r g b a)
  "Return a foreground face for parentheses around channels R, G, B, and A.

The foreground is the represented color darkened by 30 percent.  The
background is deliberately unspecified so the buffer's normal background
remains visible."
  (let* ((r (monad--darken-channel r 0.30))
         (g (monad--darken-channel g 0.30))
         (b (monad--darken-channel b 0.30))
         (rgb (monad--rgba-preview-rgb r g b a)))
    `(:foreground
      ,(monad--rgb-to-hex
        (nth 0 rgb)
        (nth 1 rgb)
        (nth 2 rgb)))))

(defvar-local monad--color-match-face nil
  "Preview face computed once by the current color matcher.")

(defvar-local monad--color-match-paren-face nil
  "Parenthesis face computed once by the current `(Color ...)' matcher.")

(defun monad-color-literal-matcher (limit)
  "Match valid `(Color R G B A)' literals up to LIMIT.

Channel parsing and face construction happen here once per accepted match,
instead of being repeated by each font-lock face expression."
  (when (and monad-highlight-color-literals
             (monad--font-lock-feature-p monad--font-lock-feature-color))
    (catch 'found
      (while (re-search-forward monad-color-literal-regexp limit t)
        (let ((beg (match-beginning 0))
              (r (string-to-number (match-string-no-properties 2)))
              (g (string-to-number (match-string-no-properties 3)))
              (b (string-to-number (match-string-no-properties 4)))
              (a (string-to-number (match-string-no-properties 5))))
          (when (and
                 (monad--font-lock-code-position-p beg)
                 (monad--valid-color-channel-p r)
                 (monad--valid-color-channel-p g)
                 (monad--valid-color-channel-p b)
                 (monad--valid-color-channel-p a))
            (setq monad--color-match-face
                  (monad--color-preview-face r g b a)
                  monad--color-match-paren-face
                  (monad--color-paren-face r g b a))
            (throw 'found t))))
      nil)))

(defun monad--color-literal-face ()
  "Return the face precomputed for the current `(Color R G B A)' match."
  monad--color-match-face)

(defun monad--color-literal-paren-face ()
  "Return the precomputed parenthesis face for the current Color match."
  monad--color-match-paren-face)



(defconst monad--rx-rail-hline
  (regexp-quote (string ?\u2500)))

(defconst monad--rx-rail-open-left
  (regexp-quote (string ?\u256D)))

(defconst monad--rx-rail-close-left
  (regexp-quote (string ?\u2570)))

(defconst monad--rx-rail-open-right
  (regexp-quote (string ?\u256E)))

(defconst monad--rx-rail-close-right
  (regexp-quote (string ?\u256F)))

(defconst monad--rx-rail-tee
  (regexp-quote (string ?\u252C)))

(defconst monad--rx-rail-branch
  (regexp-quote (string ?\u251C)))

(defconst monad--rx-result-triangle
  (regexp-quote (string ?\u25B6)))

(defconst monad--rx-result-arrow
  (concat "\\(?:->\\|" monad--rx-result-triangle "\\)"))

(defconst monad--rx-rail-line-prefix
  "\\(?:\\`\\|[ \t]\\)")

(defconst monad--rx-guard-rail-open-left
  (concat monad--rx-rail-open-left monad--rx-rail-hline "+"))

(defconst monad--rx-guard-rail-open-top
  (concat monad--rx-rail-tee monad--rx-rail-hline "+"))

(defconst monad--rx-guard-rail-open-right
  (concat monad--rx-rail-hline "+" monad--rx-rail-open-right))

(defconst monad--rx-guard-rail-branch
  (concat monad--rx-rail-branch monad--rx-rail-hline "+"))

(defconst monad--rx-guard-rail-fallback
  (concat monad--rx-rail-close-left monad--rx-rail-hline "*" monad--rx-result-arrow))

(defconst monad--rx-guard-rail
  (concat "\\(?:"
          monad--rx-guard-rail-open-left
          "\\|" monad--rx-guard-rail-open-top
          "\\|" monad--rx-guard-rail-open-right
          "\\|" monad--rx-guard-rail-branch
          "\\|" monad--rx-guard-rail-fallback
          "\\)"))

(defconst monad--rx-box-comment
  (concat "\\(?:"
          "\\(" monad--rx-rail-open-left monad--rx-rail-hline
          "\\|" monad--rx-rail-close-left monad--rx-rail-hline
          "\\)[ \t]*\\(.*\\)$"
          "\\|"
          "^\\(.*?\\)\\([ \t]*\\(?:"
          monad--rx-rail-open-right
          "\\|" monad--rx-rail-close-right
          "\\)\\)\\(?:\\s-\\|$\\)"
          "\\)"))

(defun monad--font-lock-match-regexp (limit regexp predicate &optional group)
  "Match REGEXP up to LIMIT when PREDICATE accepts the match.
GROUP defaults to 0.  PREDICATE receives BEG and END."
  (let ((group (or group 0))
        found)
    (while (and (not found)
                (re-search-forward regexp limit t))
      (let ((beg (match-beginning group))
            (end (match-end group))
            (next (match-end 0)))
        (if (and beg end
                 (or (not predicate)
                     (funcall predicate beg end)))
            (progn
              (set-match-data (list beg end beg end))
              (goto-char end)
              (setq found t))
          (goto-char next))))
    found))

(defun monad--guard-rail-line-p (&optional pos)
  "Return non-nil when POS is on a Unicode guard rail line."
  (save-excursion
    (when pos
      (goto-char pos))
    (let ((line (buffer-substring-no-properties
                 (line-beginning-position)
                 (line-end-position))))
      (or
       (string-match-p
        (concat monad--rx-rail-line-prefix
                "\\(?:"
                monad--rx-guard-rail-open-left
                "\\|"
                monad--rx-guard-rail-open-top
                "\\)[ \t]+.*"
                monad--rx-result-arrow)
        line)
       (string-match-p
        (concat monad--rx-rail-line-prefix
                monad--rx-guard-rail-open-right
                "[ \t]*\\'")
        line)
       (string-match-p
        (concat monad--rx-rail-line-prefix
                monad--rx-guard-rail-open-right
                "[ \t]+.*"
                monad--rx-result-arrow)
        line)
       (string-match-p
        (concat monad--rx-rail-line-prefix
                monad--rx-guard-rail-branch
                "[ \t]+.*"
                monad--rx-result-arrow)
        line)
       (string-match-p
        (concat monad--rx-rail-line-prefix
                monad--rx-guard-rail-fallback
                "[ \t]+")
        line)))))

(defun monad-guard-rail-matcher (limit)
  "Match Unicode guard rail connectors up to LIMIT."
  (when (monad--font-lock-feature-p monad--font-lock-feature-rail)
    (monad--font-lock-match-regexp
     limit
     monad--rx-guard-rail
     (lambda (beg _end)
       (and (monad--guard-rail-line-p beg)
            (monad--font-lock-code-position-p beg))))))

(defun monad-box-comment-matcher (limit)
  "Match decorative box comments before LIMIT, but never Monad guard rails."
  (when (monad--font-lock-feature-p monad--font-lock-feature-rail)
    (monad--font-lock-match-regexp
     limit
     monad--rx-box-comment
     (lambda (beg _end)
       (and (not (monad--guard-rail-line-p beg))
            (monad--font-lock-code-position-p beg))))))

(defun monad-margin-note-matcher (limit)
  "Match a Monad bullet margin note (•) through the end of its line, up to LIMIT."
  (when (and monad-highlight-margin-notes
             (monad--font-lock-feature-p
              monad--font-lock-feature-margin-note))
    (catch 'found
      (while (re-search-forward "•" limit t)
        (let ((beg (match-beginning 0)))
          (if (monad--font-lock-code-position-p beg)
              (let ((end (min (line-end-position) limit)))
                (set-match-data (list beg end beg end))
                (goto-char end)
                (throw 'found t))
            (goto-char (match-end 0)))))
      nil)))

(defun monad--type-arrow-position-p (pos)
  "Return non-nil when POS is on a type signature arrow.
Preserves match data: font-lock matchers call this while their own
match is pending."
  (save-match-data
    (save-excursion
      (goto-char pos)
      (let ((line-beg (line-beginning-position))
            (line-end (line-end-position)))
        (or
         (save-excursion
           (goto-char line-beg)
           (re-search-forward
            (concat "^[ \t]*\\(?:define\\|method\\)\\s-+"
                    monad--identifier-regexp
                    "\\s-+::")
            pos t))
         (save-excursion
           (goto-char line-beg)
           (and (looking-at "^[ \t]*::")
                (>= pos (match-end 0))))
         (let ((open (save-excursion
                       (search-backward "[" line-beg t)))
               (close (save-excursion
                        (search-forward "]" line-end t))))
           (and open close
                (< open pos)
                (< pos close)
                (save-excursion
                  (goto-char open)
                  (search-forward "::" pos t)))))))))

(defun monad-class-default-method-matcher (limit)
  "Match default method names inside `class' bodies up to LIMIT."
  (catch 'found
    (while (and (monad--font-lock-feature-p monad--font-lock-feature-class)
                (re-search-forward
                 "^[ \t]+\\(\\(?:\\sw\\|\\s_\\)+\\)\\(?:[ \t]+[^:\n]+\\)?[ \t]*->"
                 limit t))
      (let ((beg (match-beginning 1))
            (end (match-end 1)))
        (when (and beg
                   end
                   (monad--font-lock-code-position-p beg)
                   (monad--class-default-method-position-p beg))
          (goto-char end)
          (set-match-data (list beg end beg end))
          (throw 'found t))))
    nil))

(defvar-local monad--arrow-match-face nil
  "Face selected by `monad-arrow-matcher' for the current match.")

(defun monad-arrow-matcher (limit)
  "Match any Monad arrow up to LIMIT in one pass.

The old implementation scanned every region twice and ran the type-arrow
classifier twice for each ASCII arrow.  This matcher classifies each candidate
exactly once and exposes the selected face through `monad--arrow-face'."
  (when monad-highlight-arrow
    (catch 'found
      (while (re-search-forward "\\(?:->\\|\u25B6\\|\u2192\\)" limit t)
        (let ((beg (match-beginning 0))
              (end (match-end 0)))
          (when (monad--font-lock-code-position-p beg)
            (setq monad--arrow-match-face
                  (if (and (memq (char-after beg) '(?- ?\u2192))
                           (monad--type-arrow-position-p beg))
                      'monad-type-arrow-face
                    'monad-arrow-face))
            ;; The classifier helpers run their own searches, which clobber
            ;; the match data.  Always hand font-lock the arrow's own extent.
            (set-match-data (list beg end beg end))
            (throw 'found t))))
      nil)))

(defun monad--arrow-face ()
  "Return the face selected for the current arrow match."
  monad--arrow-match-face)

(defun monad--assert-block-end (assert-line-start)
  "Return the end position of the assert body starting at ASSERT-LINE-START.
Mirrors ordinary Wisp-style body indentation: the block runs while
following non-blank lines are indented deeper than the `assert-*' line
itself."
  (save-excursion
    (goto-char assert-line-start)
    (let ((base-indent (current-indentation)))
      (forward-line 1)
      (while (and (not (eobp))
                  (or (looking-at-p "^[ \t]*$")
                      (> (current-indentation) base-indent)))
        (forward-line 1))
      (skip-chars-backward " \t\n")
      (point))))

(defun monad-test-string-matcher (limit)
  "Match the final string label on an assert-* line up to LIMIT."
  (let (found)
    (while (and (monad--font-lock-feature-p monad--font-lock-feature-assert)
                (not found)
                (re-search-forward
                 "^[ \t]+assert-\\(?:\\sw\\|\\s_\\)+\\_>"
                 limit t))
      (let* ((line-start (line-beginning-position))
             (search-start (point))
             (block-end (monad--assert-block-end line-start))
             match-start
             match-end)
        (save-excursion
          (goto-char search-start)
          (while (re-search-forward
                  "\"\\(?:[^\"\\]\\|\\\\.\\)*\""
                  block-end t)
            (setq match-start (match-beginning 0)
                  match-end (match-end 0))))
        (if (and match-start match-end (< match-start match-end))
            (progn
              (put-text-property line-start match-end 'font-lock-multiline t)
              (set-match-data
               (list match-start match-end match-start match-end))
              (goto-char match-end)
              (setq found t))
          (goto-char (min block-end (max (point) limit))))))
    found))

(defun monad--ascii-only-string-p (string)
  "Return non-nil when STRING contains only ASCII characters."
  (and string
       (string-match-p "\\`[[:ascii:]]+\\'" string)))

(defun monad--visual-secondary-alias-string (alias)
  "Return the visual replacement string for ALIAS."
  (let* ((width (max 1 monad-visual-secondary-alias-width))
         (padding (max 1 (- width (string-width alias)))))
    (concat alias (make-string padding ?\s))))

(defun monad--clear-visual-secondary-aliases (beg end)
  "Remove Monad visual secondary-alias display properties from BEG to END."
  (let ((pos beg)
        next)
    (while (< pos end)
      (setq next
            (or (next-single-property-change
                 pos 'monad-visual-secondary-alias nil end)
                end))
      (when (get-text-property pos 'monad-visual-secondary-alias)
        (remove-text-properties
         pos next
         '(display nil
                   monad-visual-secondary-alias nil)))
      (setq pos next))))

(defun monad--jit-fontify-visual-secondary-aliases (beg end)
  "Visually collapse leading ASCII aliases between BEG and END.

This is purely cosmetic and never edits the actual buffer text.
All property changes are silent so this JIT pass cannot recursively
invalidate fontification."
  (save-excursion
    (let ((beg (progn (goto-char beg) (line-beginning-position)))
          (end (progn (goto-char end) (line-end-position))))
      (with-silent-modifications
        (monad--clear-visual-secondary-aliases beg end)
        (when monad-hide-leading-ascii-alias
          (goto-char beg)
          (while (re-search-forward monad--visual-secondary-alias-regexp end t)
            (let* ((ascii (match-string-no-properties 1))
                   (alias (match-string-no-properties 3))
                   (field-beg (match-beginning 1))
                   (field-end (match-end 4)))
              (when (and (monad--ascii-only-string-p ascii)
                         (monad--font-lock-code-position-p field-beg))
                (put-text-property
                 field-beg field-end
                 'display
                 (propertize
                  (monad--visual-secondary-alias-string alias)
                  'face 'font-lock-function-name-face))
                (put-text-property
                 field-beg field-end
                 'monad-visual-secondary-alias t)))))))))

;;; Electric pair for backtick

(defun monad--setup-electric-pair ()
  "Setup electric pairing of backticks in `monad-mode'."
  (when (bound-and-true-p electric-pair-mode)
    (setq-local electric-pair-pairs electric-pair-pairs)
    (cl-pushnew '(?` . ?`) electric-pair-pairs :test #'equal)
    (setq-local electric-pair-text-pairs electric-pair-text-pairs)
    (cl-pushnew '(?` . ?`) electric-pair-text-pairs :test #'equal)))

;; Assembly syntax highlighting support

(defun monad--bare-asm-end (asm-line-start)
  "Return the end position of a bare (unparenthesized) asm block.
ASM-LINE-START is the beginning of the line containing the `asm' keyword.
The block runs while following non-blank lines are indented deeper than
the `asm' line itself, mirroring ordinary Wisp-style body indentation."
  (save-excursion
    (goto-char asm-line-start)
    (let ((base-indent (current-indentation)))
      (forward-line 1)
      (while (and (not (eobp))
                  (or (looking-at-p "^[ \t]*$")
                      (> (current-indentation) base-indent)))
        (forward-line 1))
      (skip-chars-backward " \t\n")
      (point))))

(defun monad--mark-paren-asm-region ()
  "Mark the `monad-asm-region' text property for a `(asm ...)' match."
  (let* ((asm-start (match-beginning 0))
         (asm-keyword-end (match-end 0))
         (asm-end (save-excursion
                    (goto-char asm-start)
                    (condition-case nil
                        (progn (forward-sexp 1) (1- (point)))
                      (error nil)))))
    (when asm-end
      (put-text-property asm-keyword-end asm-end 'monad-asm-region t))
    nil))

(defun monad--mark-bare-asm-region ()
  "Mark the `monad-asm-region' text property for a bare `asm ...' match."
  (let ((asm-keyword-end (match-end 0))
        (asm-end (monad--bare-asm-end (line-beginning-position))))
    (put-text-property asm-keyword-end asm-end 'monad-asm-region t)
    nil))

(defun monad--syntax-propertize-character-literals (start end)
  "Propertize character literals between START and END."
  (funcall
   (syntax-propertize-rules
    ("\\('\\)\\(?:\\\\.\\|[^'\\\\]\\)\\('\\)"
     (1 "\"")
     (2 "\"")))
   start end))

(defun monad--syntax-propertize-with-asm (start end)
  "Propertize character literals and asm regions between START and END."
  (funcall
   (syntax-propertize-rules
    ("\\('\\)\\(?:\\\\.\\|[^'\\\\]\\)\\('\\)"
     (1 "\"")
     (2 "\""))
    ("(\\s-*\\(asm\\)\\_>"
     (0 (ignore (monad--mark-paren-asm-region))))
    ("^[ \t]*\\(asm\\)\\_>"
     (0 (ignore (monad--mark-bare-asm-region)))))
   start end))

(defun monad-syntax-propertize (start end)
  "Apply syntax properties from START to END using the cheapest valid path."
  (goto-char start)
  (cond
   ((monad--font-lock-feature-p monad--font-lock-feature-asm)
    (monad--syntax-propertize-with-asm start end))
   ((monad--font-lock-feature-p monad--font-lock-feature-char-literal)
    (monad--syntax-propertize-character-literals start end))
   (t
    (goto-char end))))

(defun monad-font-lock-extend-region ()
  "Extend font-lock to complete syntax-propertized asm regions.

Block-comment expansion is deliberately delegated to
`font-lock-extend-region-multiline': block comment matchers already stamp
`font-lock-multiline', so rescanning up to 10k characters backward here was
pure duplicate work on every JIT refontification."
  (defvar font-lock-beg)
  (defvar font-lock-end)
  (let ((changed nil))
    (when (and (< font-lock-beg (point-max))
               (get-text-property font-lock-beg 'monad-asm-region))
      (let ((start (previous-single-property-change
                    font-lock-beg 'monad-asm-region nil (point-min))))
        (when (and start (< start font-lock-beg))
          (setq font-lock-beg start
                changed t))))
    (let ((probe (max (point-min) (1- font-lock-end))))
      (when (and (< probe (point-max))
                 (get-text-property probe 'monad-asm-region))
        (let ((end (next-single-property-change
                    probe 'monad-asm-region nil (point-max))))
          (when (and end (> end font-lock-end))
            (setq font-lock-end end
                  changed t)))))
    changed))

(defun monad-in-asm-form-p (&optional pos)
  "Return non-nil when POS (or point) is inside an asm form.
Recognize both parenthesized `(asm ...)' forms and bare Wisp-style
`asm' blocks, including instructions on the same line as `asm'."
  (let ((pos (or pos (point))))
    (or
     (get-text-property pos 'monad-asm-region)

     (save-excursion
       (goto-char pos)
       (catch 'inside
         (while (re-search-backward "^[ \t]*asm\\_>" nil t)
           (let* ((asm-start (line-beginning-position))
                  (asm-keyword-end (match-end 0))
                  (asm-indent (current-indentation))
                  (block-end
                   (save-excursion
                     (goto-char asm-start)
                     (forward-line 1)
                     (while (and (not (eobp))
                                 (or (looking-at-p "^[ \t]*$")
                                     (> (current-indentation) asm-indent)))
                       (forward-line 1))
                     (if (eobp)
                         (1+ (point-max))
                       (line-beginning-position)))))
             (when (and (>= pos asm-keyword-end)
                        (< pos block-end)
                        (monad--font-lock-code-position-p
                         (save-excursion
                           (goto-char asm-start)
                           (back-to-indentation)
                           (point))))
               (throw 'inside t))))
         nil)))))

(defun monad--asm-header-base-column (asm-start)
  "Return the base indentation column for an asm header at ASM-START.
For a parenthesized `(asm ...)' form this is the column of the opening
paren.  For a bare Wisp-style `asm ...' header this is the line's own
indentation column."
  (save-excursion
    (goto-char asm-start)
    (skip-chars-backward " \t")
    (if (eq (char-before) ?\()
        (progn (backward-char 1) (current-column))
      (progn (beginning-of-line) (current-indentation)))))

(defun monad-asm-indent-line ()
  "Indent the current line in an asm block."
  (interactive)
  (let* ((savep (point))
         (target-col
          (save-excursion
            (condition-case nil
                (progn
                  (re-search-backward "\\_<asm\\_>" nil t)
                  (let ((asm-start (match-beginning 0)))
                    (goto-char (match-end 0))
                    (skip-chars-forward " \t")
                    (if (not (eolp))
                        (current-column)
                      (+ (monad--asm-header-base-column asm-start) 2))))
              (error 2)))))
    (save-excursion
      (beginning-of-line)
      (skip-chars-forward " \t")
      (let ((indent-col (if (looking-at "\\sw+:") 0 target-col)))
        (unless (= (current-indentation) indent-col)
          (delete-horizontal-space)
          (indent-to indent-col))))
    (when (< savep (save-excursion (back-to-indentation) (point)))
      (back-to-indentation))))

(defun monad-indent-line ()
  "Indent current line."
  (interactive)
  (cond
   ((monad-in-asm-form-p)
    (monad-asm-indent-line))
   ;; Inside a paragraph comment -> match indentation of the -| opening line + 3
   ((save-excursion
      (catch 'in-para
        (while (not (bobp))
          (forward-line -1)
          (cond
           ((looking-at "^$")  (throw 'in-para nil))
           ((looking-at "^-|")
            (throw 'in-para
                   (not (string-match-p "|-" (buffer-substring-no-properties
                                              (line-beginning-position)
                                              (line-end-position))))))
           ((looking-at "^\\s-+") nil)  ; continue searching
           (t (throw 'in-para nil))))
        nil))
    ;; Inside a paragraph comment -> match indentation of the -| opening line + 3
    (let* ((old-col (current-column))
           (old-indent (current-indentation))
           (para-indent (save-excursion
                          (catch 'found
                            (while (not (bobp))
                              (forward-line -1)
                              (when (looking-at "^-|")
                                (throw 'found (+ (current-indentation) 3))))
                            3))))
      (save-excursion
        (beginning-of-line)
        (delete-horizontal-space)
        (indent-to para-indent))
      (move-to-column (max para-indent (+ para-indent (- old-col old-indent))))))
   ;; Previous non-blank line closes a top-level sexp -> go to col 0
   ((save-excursion
      (forward-line -1)
      (while (and (not (bobp)) (looking-at "^\\s-*$"))
        (forward-line -1))
      (end-of-line)
      (and (eq (char-before) ?\))
           (condition-case nil
               (progn
                 (backward-sexp)
                 (and (= (current-column) 0)
                      (= (car (syntax-ppss)) 0)))
             (error nil))))
    (save-excursion
      (beginning-of-line)
      (delete-horizontal-space))
    (beginning-of-line))
   ;; Current line starts with define -> always top-level, no indent
   ((save-excursion
      (beginning-of-line)
      (looking-at "^\\s-*define\\s-+"))
    (save-excursion
      (beginning-of-line)
      (delete-horizontal-space))
    (beginning-of-line))
   ;; Previous non-blank line is a wisp variable define (no ->) -> no indent
   ((save-excursion
      (forward-line -1)
      (while (and (not (bobp)) (looking-at "^\\s-*$"))
        (forward-line -1))
      (and (looking-at "^define\\s-+")
           (not (string-match-p "->" (buffer-substring-no-properties
                                      (line-beginning-position)
                                      (line-end-position))))))
    (save-excursion
      (beginning-of-line)
      (delete-horizontal-space))
    (beginning-of-line))
   ;; Previous non-blank line is a bare block header -> indent one level deeper.
   ((save-excursion
      (forward-line -1)
      (while (and (not (bobp)) (looking-at "^\\s-*$"))
        (forward-line -1))
      (looking-at "^\\s-*\\(?:define\\|method\\|layout\\|type\\)\\s-+\\|^\\s-*where\\_>"))
    (let* ((old-col (current-column))
           (old-indent (current-indentation))
           (target-indent (save-excursion
                            (forward-line -1)
                            (while (and (not (bobp)) (looking-at "^\\s-*$"))
                              (forward-line -1))
                            (+ (current-indentation) 2))))
      (save-excursion
        (beginning-of-line)
        (delete-horizontal-space)
        (indent-to target-indent))
      (move-to-column (max target-indent
                           (+ target-indent (- old-col old-indent))))))
   ;; Previous non-blank line is an indented wisp body line -> match its indent
   ;; but NOT if it's inside a paragraph comment (blank line separates us)
   ((save-excursion
      (and
       ;; There must be no blank line between us and the previous indented line
       (progn (forward-line -1) (not (looking-at "^$")))
       (progn
         (while (and (not (bobp)) (looking-at "^\\s-*$"))
           (forward-line -1))
         (and (looking-at "^\\s-+")
              (not (looking-at "^("))))))
    (let* ((old-col (current-column))
           (old-indent (current-indentation))
           (prev-indent (save-excursion
                          (forward-line -1)
                          (while (and (not (bobp)) (looking-at "^\\s-*$"))
                            (forward-line -1))
                          (current-indentation))))
      (save-excursion
        (beginning-of-line)
        (delete-horizontal-space)
        (indent-to prev-indent))
      (move-to-column (max prev-indent (+ prev-indent (- old-col old-indent))))))
   (t
    (lisp-indent-line))))

(defun monad--paragraph-comment-start (&optional pos)
  "Return the start of the paragraph comment containing POS, or nil.
A paragraph comment starts with `-|' and runs until the first truly
empty line.  If a matching `|-' appears before that line, treat it as a
block comment instead."
  (save-excursion
    (goto-char (or pos (point)))
    (let ((origin (point)))
      (beginning-of-line)
      (catch 'found
        (while t
          (let ((bol (line-beginning-position))
                (eol (line-end-position)))
            (cond
             ((looking-at "^[ \t]*-|")
              (let* ((open-start (match-beginning 0))
                     (after-open (match-end 0))
                     (para-end
                      (save-excursion
                        (goto-char after-open)
                        (catch 'end
                          (while (not (eobp))
                            (forward-line 1)
                            (when (= (line-beginning-position)
                                     (line-end-position))
                              (throw 'end (point))))
                          (point-max))))
                     (close-pos
                      (save-excursion
                        (goto-char after-open)
                        (search-forward "|-" para-end t))))
                (throw 'found
                       (and (<= origin para-end)
                            (not close-pos)
                            open-start))))
             ((= bol eol)
              (throw 'found nil))
             ((looking-at "^[ \t]")
              (if (bobp)
                  (throw 'found nil)
                (forward-line -1)))
             (t
              (throw 'found nil)))))))))

(defun monad--paragraph-comment-backward-delete ()
  "Delete backward by content inside a paragraph comment.
Whitespace between point and the previous non-whitespace character is
removed together with that character, making backspace behave like
paragraph text editing."
  (let ((comment-start (monad--paragraph-comment-start)))
    (when comment-start
      (let* ((origin (point))
             (content-start (save-excursion
                              (goto-char comment-start)
                              (search-forward "-|" nil t)
                              (point)))
             (delete-start
              (save-excursion
                (skip-chars-backward " \t\n" content-start)
                (when (> (point) content-start)
                  (1- (point))))))
        (when delete-start
          (delete-region delete-start origin)
          t)))))

(defun monad--electric-pair-adjacent-p ()
  "Return non-nil when point is between adjacent electric-pair delimiters."
  (let ((open (char-before))
        (close (char-after)))
    (and open close
         (or (eq (cdr (assq open electric-pair-pairs)) close)
             (eq (cdr (assq open electric-pair-text-pairs)) close)
             (eq (matching-paren open) close)))))

(defun monad--box-comment-backward-delete ()
  "Delete or collapse an empty box-comment line."
  (cond
   ;; Empty opening line: `╭─ ' -> remove only its contents, preserving newline.
   ((and (eolp)
         (save-excursion
           (beginning-of-line)
           (looking-at-p "^[ \t]*╭─[ \t]*$")))
    (delete-region (line-beginning-position) (line-end-position))
    t)

   ;; Empty continuation line: `│  ' -> collapse onto the preceding box line.
   ((and (eolp)
         (save-excursion
           (beginning-of-line)
           (looking-at-p "^[ \t]*│[ \t]*$")))
    (let ((indent (current-indentation))
          (current-end (point))
          previous-end)
      (save-excursion
        (forward-line -1)
        (when
            (and (= (current-indentation) indent)
                 (save-excursion
                   (back-to-indentation)
                   (or (looking-at-p "╭─")
                       (looking-at-p "│"))))
          (setq previous-end (line-end-position))))
      (when previous-end
        (delete-region previous-end current-end)
        t)))))

(defun monad-backward-delete-char-untabify (arg)
  "Delete backward ARG times, with Monad comment-aware behavior.
On an empty `│  ' box-comment continuation line, collapse back onto the
preceding `╭─' or `│' line.  With point in a `-|' paragraph comment,
backspace ignores indentation and blank continuation space, then deletes
the previous real character.  Everywhere else, behave like
`backward-delete-char-untabify'."
  (interactive "p")
  (cond
   ((use-region-p)
    (delete-region (region-beginning) (region-end)))
   ((and (= arg 1)
         (monad--box-comment-backward-delete)))
   ((and (= arg 1)
         (monad--paragraph-comment-backward-delete)))
   ((and (bound-and-true-p electric-pair-mode)
         (monad--electric-pair-adjacent-p))
    (electric-pair-delete-pair arg))
   (t
    (backward-delete-char-untabify arg))))

(defun monad--in-layout-block-p ()
  "Return non-nil when point is inside a parenthesized or bare layout block."
  (or (save-excursion
        (catch 'found
          (condition-case nil
              (while t
                (up-list -1)
                (when (and (eq (char-after) ?\()
                           (save-excursion
                             (forward-char 1)
                             (skip-chars-forward " \t\n")
                             (looking-at "layout\\_>")))
                  (throw 'found t)))
            (error nil))))
      (save-excursion
        (let ((indent (current-indentation)))
          (catch 'found
            (while (not (bobp))
              (forward-line -1)
              (unless (looking-at "^[ \t]*$")
                (let ((previous-indent (current-indentation)))
                  (cond
                   ((and (< previous-indent indent)
                         (looking-at "^[ \t]*layout\\s-+"))
                    (throw 'found t))
                   ((< previous-indent indent)
                    (throw 'found nil)))))))))))

(defun monad-insert-type-annotation ()
  "Insert ':: ' when typing a space inside [].
- Inside a layout block: trigger on single space after a word character.
- Otherwise: trigger on double space.
Aligns ':: ' to match the column of ':: ' on the previous line if present,
pushes previous lines right if the current name is longer, and cleans up
excess whitespace to the right."
  (when (save-excursion
          (backward-char 1)
          (condition-case nil
              (save-excursion (up-list -1) (eq (char-after) ?\[))
            (error nil)))
    (let* ((in-layout
            (monad--in-layout-block-p))
           (triggered
            (if in-layout
                (and (eq (char-before) ?\s)
                     (save-excursion
                       (backward-char 1)
                       (memq (char-syntax (char-before)) '(?w ?_))))
              (and (eq (char-before) ?\s)
                   (save-excursion
                     (backward-char 1)
                     (eq (char-before) ?\s))))))
      (when triggered
        (let ((target-col
               (save-excursion
                 (forward-line -1)
                 (when (re-search-forward "::" (line-end-position) t)
                   (- (match-beginning 0) (line-beginning-position))))))

          (delete-char (if in-layout -1 -2))

          (if target-col
              (let* ((base-col (current-column))
                     (required-col (+ base-col 1)))
                (if (< target-col required-col)
                    (let ((shift (- required-col target-col)))
                      (save-excursion
                        (forward-line -1)
                        (while (and (>= (point) (point-min))
                                    (save-excursion
                                      (beginning-of-line)
                                      (let ((match (re-search-forward "::" (line-end-position) t)))
                                        (and match (= (- (match-beginning 0) (line-beginning-position)) target-col)))))
                          (save-excursion
                            (beginning-of-line)
                            (re-search-forward "::" (line-end-position) t)
                            (goto-char (match-beginning 0))
                            (insert (make-string shift ?\s)))
                          (forward-line -1)))
                      (insert " :: "))
                  (let ((padding (- target-col base-col)))
                    (insert (make-string padding ?\s) ":: "))))
            (insert " :: "))

          ;; NEW: Vacuum up whitespace to the right
          (delete-region (point)
                         (save-excursion
                           (skip-chars-forward " \t")
                           (point))))))))

(defun monad--count-sexps (start end)
  "Count complete sexps between START and END."
  (save-excursion
    (goto-char start)
    (let ((count 0))
      (while (condition-case nil
                 (progn (forward-sexp 1) (<= (point) end))
               (error nil))
        (setq count (1+ count)))
      count)))

(defun monad--delete-space-and-forward-arrow ()
  "Delete horizontal space at point and one following `->' token."
  (delete-region (point)
                 (save-excursion
                   (skip-chars-forward " \t")
                   (point)))
  (when (looking-at "->")
    (delete-region (point) (match-end 0))
    (delete-region (point)
                   (save-excursion
                     (skip-chars-forward " \t")
                     (point)))))

(defun monad--in-refinement-type-body-p ()
  "Return non-nil when point is inside a `type' refinement body."
  (save-excursion
    (condition-case nil
        (progn
          (up-list -1)
          (when (eq (char-after) ?\{)
            (let ((brace-pos (point))
                  (brace-indent (current-indentation)))
              (or (save-excursion
                    (beginning-of-line)
                    (re-search-forward "\\_<type\\_>" brace-pos t))
                  (catch 'found
                    (while (not (bobp))
                      (forward-line -1)
                      (unless (looking-at "^[ \t]*$")
                        (if (< (current-indentation) brace-indent)
                            (throw 'found
                                   (looking-at "^[ \t]*(?type\\_>"))
                          (throw 'found nil))))
                    nil)))))
      (error nil))))


;; TODO We could also show eldoc showing the current param we are binding in pmatch before ->
(defun monad-insert-arrow-annotation ()
  "Insert `-> ' after the last expected pattern sexp when typing space.
Dynamically count expected parameters from peer lines or a parent signature.
Align `-> ' with previous lines and handle type signatures and guards."
  (when (and (eq (char-before) ?\s)
             (or (not (monad--in-layout-block-p))
                 (save-excursion
                   (beginning-of-line)
                   (looking-at "^\\s-*\\(?:define\\|method\\)\\s-+\\(?:\\sw\\|\\s_\\)+\\s-+::")))
             (not (monad--in-refinement-type-body-p))
             ;; Prevent triggering if the user manually typed "-> "
             (not (and (>= (point) 3)
                       (string= (buffer-substring-no-properties (- (point) 3) (1- (point))) "->")
                       (not (save-excursion
                              (beginning-of-line)
                              (looking-at "^\\s-*\\(?:define\\|method\\)\\s-+\\(?:\\sw\\|\\s_\\)+\\s-+::")))))
             ;; Ensure we are exactly after a sexp
             (save-excursion
               (backward-char 1)
               (let ((end-of-sexp (point)))
                 (beginning-of-line)
                 (skip-chars-forward " \t")
                 (or (string-suffix-p
                      "->"
                      (string-trim-right
                       (buffer-substring-no-properties (line-beginning-position)
                                                       end-of-sexp)))
                     (condition-case nil
                         (progn
                           ;; Move forward until we pass end-of-sexp to verify it's a boundary
                           (while (< (point) end-of-sexp)
                             (forward-sexp 1))
                           (= (point) end-of-sexp))
                       (error nil))))))

    ;; Determine context
    (let* ((line-beg (line-beginning-position))
           (line-str (buffer-substring-no-properties line-beg (line-end-position)))
           (text-before (string-trim-right (buffer-substring-no-properties line-beg (1- (point)))))
           (is-type-sig (or (string-match-p "^\\s-*\\(?:define\\|method\\)\\s-+\\(?:\\sw\\|\\s_\\)+\\s-+::" line-str)
                            (string-match-p "^\\s-*::" line-str)))
           (is-guard-line (string-match-p "^\\s-*|\\s-*" line-str)))

      (unless (string-suffix-p "|" text-before)
        (if (and is-type-sig (not (string-suffix-p "::" text-before)))
          ;; FAST PATH: Just insert the arrow, no counting or alignment needed.
          ;; (Bypassed if the token right before the space was "::")
          (progn
            (let ((repeat-type
                   (when (string-match "->\\s-*\\'" text-before)
                     (let ((type-prefix
                            (string-trim-right
                             (substring text-before 0 (match-beginning 0)))))
                       (when (string-match ".*\\(?:->\\|::\\)\\s-*\\(.+\\)\\'" type-prefix)
                         (string-trim (match-string 1 type-prefix)))))))
              (if repeat-type
                  (progn
                    (delete-horizontal-space)
                    (insert " " repeat-type " -> "))
                (delete-char -1)
                (insert " -> ")))
            (monad--delete-space-and-forward-arrow))

        ;; REGULAR PATH: Pattern matching parameter counting, guards, and alignment
        ;; Prevent insertion if an arrow already exists on this line!
        (unless (or is-type-sig (string-match-p "\\s-->\\(?:\\s-\\|\\'\\)" text-before))
          (let* ((current-sexp-count (monad--count-sexps line-beg (1- (point))))
                 (current-indent (save-excursion (beginning-of-line) (current-indentation)))
                 (expected-sexps nil)
                 (target-col nil)
                 (trigger-insert nil)
                 (valid-arrow-context nil))

            (save-excursion
              (catch 'found
                (while (not (bobp))
                  (forward-line -1)
                  (cond
                   ((looking-at "^\\s-*$") nil)
                   ((looking-at "^\\s-*\"") nil)
                   ((looking-at "^\\s-*;") nil)
                   ((= (current-indentation) current-indent)
                    ;; Peer line: count sexps before the arrow
                    (when (re-search-forward "\\s-->" (line-end-position) t)
                      (let ((arrow-start (- (match-end 0) 2)))
                        (unless is-guard-line
                          (setq expected-sexps (monad--count-sexps (line-beginning-position) arrow-start)))
                        (setq target-col (save-excursion (goto-char arrow-start) (current-column))))))
                   ((< (current-indentation) current-indent)
                    ;; Parent line: parse header to find expected parameters
                    (beginning-of-line)
                    (if is-guard-line
                        (throw 'found t) ; Guards don't inherit expected-sexps from parent
                      (cond
                       ((looking-at "^\\s-*(?match\\_>.*\\_<with\\_>")
                        (setq valid-arrow-context t)
                        (unless expected-sexps
                          (setq expected-sexps 1))
                        (throw 'found t))
                       ((looking-at "^\\s-*\\(?:define\\|method\\)\\s-+\\(?:\\sw\\|\\s_\\)+\\s-+::")
                        ;; Haskell style: define name :: A -> B -> C
                        (setq valid-arrow-context t)
                        (re-search-forward "::")
                        (let ((count 0) (limit (line-end-position)))
                          (while (re-search-forward "->" limit t)
                            (when (= (car (syntax-ppss)) 0) (setq count (1+ count))))
                          (unless expected-sexps
                            (setq expected-sexps (max 1 count))))
                        (throw 'found t))
                       ((looking-at "^\\s-*(define\\s-+(")
                        ;; Lisp style: (define (name p1 p2) or (define (name . Int -> Int)
                        (setq valid-arrow-context t)
                        (let ((count 0))
                          (condition-case nil
                              (progn
                                (down-list 1) (forward-sexp 1)
                                (down-list 1) (forward-sexp 1)
                                (skip-chars-forward " \t")
                                (while (not (or (looking-at "\\.") (looking-at "->") (looking-at ")")))
                                  (forward-sexp 1)
                                  (skip-chars-forward " \t")
                                  (setq count (1+ count))))
                            (error nil))
                          (if (= count 0)
                              (progn
                                (beginning-of-line)
                                (let ((arrow-count 0))
                                  (while (re-search-forward "->" (line-end-position) t)
                                    (setq arrow-count (1+ arrow-count)))
                                  (unless expected-sexps
                                    (setq expected-sexps (max 1 arrow-count)))))
                            (unless expected-sexps
                              (setq expected-sexps count))))
                        (throw 'found t))
                       ((looking-at "^\\s-*define\\s-+\\(?:\\sw\\|\\s_\\)+\\s-+.*->")
                        (setq valid-arrow-context t)
                        (unless expected-sexps
                          (setq expected-sexps 1))
                        (throw 'found t)))))))))

            ;; Evaluate if we should trigger the arrow insertion
            (if is-guard-line
                (let* ((guard-expr-start (save-excursion
                                           (beginning-of-line)
                                           (re-search-forward "^\\s-*|\\s-*" (line-end-position) t)
                                           (point)))
                       (guard-str (string-trim (buffer-substring-no-properties guard-expr-start (1- (point))))))
                  ;; Smarter Guard Heuristic: 'otherwise', '(...)', or contains a comparison operator WITH a right-hand operand
                  (when (or (string= guard-str "otherwise")
                            (string-prefix-p "(" guard-str)
                            (string-match-p "\\(?:\\`\\|\\s-\\)\\(?:=\\|<=\\|!=\\|>=\\|<\\|>\\)\\s-+\\S-" guard-str))
                    (setq trigger-insert t)))
              (when (and valid-arrow-context
                         expected-sexps
                         (= current-sexp-count expected-sexps))
                (setq trigger-insert t)))

            ;; Execute insertion and alignment
            (when trigger-insert
              (delete-char -1) ; remove trigger space
              (if (numberp target-col)
                  (let* ((base-col (current-column))
                         (required-col (+ base-col 1)))
                    (if (< target-col required-col)
                        ;; 1. Current pattern is longer. Push previous line(s) right.
                        (let ((shift (- required-col target-col)))
                          (save-excursion
                            (forward-line -1)
                            (while (and (>= (point) (point-min))
                                        (save-excursion
                                          (beginning-of-line)
                                          (let ((match (re-search-forward "\\s-->" (line-end-position) t)))
                                            (and match
                                                 (save-excursion
                                                   (goto-char (- (match-end 0) 2))
                                                   (= (current-column) target-col))))))
                              (save-excursion
                                (beginning-of-line)
                                (re-search-forward "\\s-->" (line-end-position) t)
                                (goto-char (- (match-end 0) 2))
                                (insert (make-string shift ?\s)))
                              (forward-line -1)))
                          (insert " -> "))
                      ;; 2. Previous pattern is longer or equal. Pad the current line.
                      (let ((padding (- target-col base-col)))
                        (insert (make-string padding ?\s) "-> "))))
                ;; 3. No previous line to align to (first pattern arm)
                (insert " -> "))
              ;; Vacuum up whitespace and a pre-existing arrow to the right.
              (monad--delete-space-and-forward-arrow)))))))))

(defun monad--in-module-form-p ()
  "Return non-nil when point is inside a module form.
Handles both `(module Name [...])' and bare Wisp-style `module Name [...]'
forms, the latter delimited by indentation like other bare top-level
forms in this file."
  (or
   (save-excursion
     (catch 'found
       (condition-case nil
           (while t
             (up-list -1)
             (when (and (eq (char-after) ?\()
                        (save-excursion
                          (forward-char 1)
                          (skip-chars-forward " \t\n")
                          (looking-at "module\\b")))
               (throw 'found t)))
         (error nil))))
   (save-excursion
     (let ((indent (current-indentation)))
       (catch 'found
         (while (not (bobp))
           (forward-line -1)
           (unless (looking-at "^[ \t]*$")
             (let ((previous-indent (current-indentation)))
               (cond
                ((and (< previous-indent indent)
                      (looking-at "^[ \t]*module\\s-+"))
                 (throw 'found t))
                ((< previous-indent indent)
                 (throw 'found nil))))))
         nil)))))

(defun monad-post-self-insert ()
  "Handle post-insertion actions."
  (let ((char (char-before)))
    (cond
     ((eq char ?|)
      (monad--expand-guard-pipe-after-self-insert))
     ((and (eq char ?:)
           (monad-in-asm-form-p))
      (save-excursion
        (let ((line-start (line-beginning-position))
              (line-end (line-end-position)))
          ;; Invalidate only.  JIT font-lock will repaint on redisplay; forcing
          ;; a synchronous fontification pass on every typed colon stalls input.
          (font-lock-flush line-start line-end))))
     ((eq char ?\s)
      (cond
       ((and (= (point) (1+ (line-beginning-position)))
             (eolp)
             (save-excursion
               (forward-line 1)
               (looking-at-p
                "^[ \t]*\\(?:define\\|method\\)\\s-+")))
        (delete-char -1)
        (insert "╭─ "))
       ((not (monad--in-module-form-p))
        (monad-insert-type-annotation)
        (monad-insert-arrow-annotation)))))))

(defun monad-insert-lambda ()
  "Insert λ smartly, building λx.λy.λz... chains."
  (interactive)
  (cond
   ;; After λX (letter right after λ, no dot yet) -> insert .λ
   ((and (> (point) 1)
         (let ((c (char-before)))
           (and (>= c ?a) (<= c ?z)))
         (eq (char-before (1- (point))) ?λ))
    (insert ".λ"))
   ;; After λX.λ -> increment letter and continue chain
   ;; Structure: prev-letter . λ  <- point is here
   ((and (> (point) 3)
         (eq (char-before) ?λ)
         (eq (char-before (1- (point))) ?.)
         (let ((c (char-before (- (point) 2))))
           (and (>= c ?a) (<= c ?z))))
    (let* ((prev-letter (char-before (- (point) 2)))
           (next-letter (if (< prev-letter ?z) (1+ prev-letter) ?a)))
      (insert (char-to-string next-letter) ".λ")))
   ;; After bare λ -> insert first param 'x'
   ((eq (char-before) ?λ)
    (insert "x"))
   ;; Fallback: insert λ
   (t
    (insert "λ"))))

(defconst monad--guard-rail-entry
  (string ?\u252c ?\u2500)
  "Compact guard rail entry token.")

(defconst monad--guard-rail-branch
  (string ?\u251c ?\u2500)
  "Guard rail branch token.")

(defconst monad--guard-rail-fallback
  (string ?\u2570 ?\u2500 ?\u2500 ?\u2500 ?\u25b6)
  "Guard rail fallback token.")

(defconst monad--guard-rail-hanging
  (string ?\u2500 ?\u256e)
  "Hanging guard rail entry token.")

(defun monad--line-blank-p ()
  "Return non-nil when the current line is blank."
  (save-excursion
    (beginning-of-line)
    (looking-at-p "^[ \t]*$")))

(defun monad--line-wisp-signature-p ()
  "Return non-nil when the current line is a Wisp define signature."
  (save-excursion
    (beginning-of-line)
    (looking-at-p
     (concat "^[ \t]*\\(?:define\\|method\\)\\s-+"
             monad--identifier-regexp
             "\\s-+::"))))

(defvar-local monad--guard-rail-aligning nil
  "Non-nil while Monad guard rail indentation is being updated.")

(defun monad--inside-wisp-definition-body-p ()
  "Return non-nil when point is in an indented Wisp definition body."
  (and (> (current-indentation) 0)
       (save-excursion
         (catch 'found
           (while (not (bobp))
             (forward-line -1)
             (unless (monad--line-blank-p)
               (cond
                ((monad--line-wisp-signature-p)
                 (throw 'found t))
                ((and (= (current-indentation) 0)
                      (looking-at-p
                       "^[ \t]*\\(?:define\\|method\\|layout\\|type\\|data\\|module\\|import\\|tests\\)\\_>"))
                 (throw 'found nil)))))
           nil))))

(defun monad--inside-square-brackets-p ()
  "Return non-nil when point is inside square brackets."
  (let ((open (nth 1 (syntax-ppss))))
    (and open
         (eq (char-after open) ?\[))))

(defun monad--guard-fallback-regexp ()
  "Return a regexp matching a Monad fallback rail."
  (concat (regexp-quote (string ?\u2570))
          (regexp-quote (string ?\u2500))
          "*"
          (regexp-quote (string ?\u25b6))))

(defun monad--line-has-guard-rail-p ()
  "Return non-nil when the current line already has a guard rail."
  (save-excursion
    (beginning-of-line)
    (re-search-forward
     (concat "\\(?:"
             (regexp-quote monad--guard-rail-entry)
             "\\|"
             (regexp-quote monad--guard-rail-hanging)
             "\\|"
             (regexp-quote monad--guard-rail-branch)
             "\\|"
             (monad--guard-fallback-regexp)
             "\\|->\\)")
     (line-end-position)
     t)))

(defun monad--smart-guard-entry-context-p (&optional pos)
  "Return non-nil when a pipe at POS should become a guard rail entry."
  (save-excursion
    (when pos
      (goto-char pos))
    (and (monad--font-lock-code-position-p (point))
         (monad--inside-wisp-definition-body-p)
         (not (monad--inside-square-brackets-p))
         (not (monad--line-has-guard-rail-p))
         (or (save-excursion
               (skip-chars-forward " \t")
               (eolp))
             (and (eq (char-after) ?|)
                  (save-excursion
                    (forward-char 1)
                    (skip-chars-forward " \t")
                    (eolp)))))))

(defun monad--insert-guard-rail-entry (token &optional trailing-space)
  "Insert guard rail entry TOKEN at point, adding TRAILING-SPACE if set."
  (unless (or (bolp)
              (member (char-before) '(?\s ?\t)))
    (insert " "))
  (insert token)
  (when trailing-space
    (insert " ")))

(defun monad--expand-guard-pipe-after-self-insert ()
  "Rewrite a just-inserted pipe into a guard rail entry when appropriate."
  (when (and (eq last-command-event ?|)
             (> (point) (line-beginning-position))
             (eq (char-before) ?|)
             (monad--smart-guard-entry-context-p (1- (point))))
    (delete-char -1)
    (monad--insert-guard-rail-entry monad--guard-rail-entry t)))

(defun monad-pipe ()
  "Insert a pipe, or start a compact Unicode guard rail in Wisp bodies."
  (interactive)
  (if (monad--smart-guard-entry-context-p)
      (monad--insert-guard-rail-entry monad--guard-rail-entry t)
    (insert "|")))

(defun monad-hanging-pipe ()
  "Start a hanging Unicode guard rail in Wisp bodies."
  (interactive)
  (if (monad--smart-guard-entry-context-p)
      (progn
        (monad--insert-guard-rail-entry monad--guard-rail-hanging nil)
        (monad--insert-guard-rail-line
         (monad--guard-rail-column-on-line)
         monad--guard-rail-branch))
    (insert "|")))

(defun monad--guard-rail-column-on-line ()
  "Return the visual column of the guard rail on the current line."
  (save-excursion
    (beginning-of-line)
    (catch 'found
      (dolist (token (list monad--guard-rail-entry
                           monad--guard-rail-branch))
        (goto-char (line-beginning-position))
        (when (search-forward token (line-end-position) t)
          (goto-char (match-beginning 0))
          (throw 'found (current-column))))
      (goto-char (line-beginning-position))
      (when (search-forward monad--guard-rail-hanging (line-end-position) t)
        (goto-char (1+ (match-beginning 0)))
        (throw 'found (current-column)))
      (goto-char (line-beginning-position))
      (when (re-search-forward (monad--guard-fallback-regexp)
                               (line-end-position)
                               t)
        (goto-char (match-beginning 0))
        (throw 'found (current-column)))
      nil)))

(defun monad--guard-rail-entry-line-p ()
  "Return non-nil when the current line starts a guard rail block."
  (save-excursion
    (beginning-of-line)
    (let ((line-end (line-end-position))
          (indent-pos (progn (back-to-indentation) (point))))
      (or
       (progn
         (goto-char (line-beginning-position))
         (search-forward monad--guard-rail-entry line-end t))
       (progn
         (goto-char (line-beginning-position))
         (search-forward monad--guard-rail-hanging line-end t))
       ;; The new compact form uses `├─' after a one-argument subject.
       ;; It is an entry only when it occurs to the right of real subject text;
       ;; branch continuation lines begin with `├─' at indentation.
       (progn
         (goto-char (line-beginning-position))
         (when (search-forward monad--guard-rail-branch line-end t)
           (> (match-beginning 0) indent-pos)))))))

(defun monad--guard-rail-branch-line-p ()
  "Return non-nil when the current line is a guard rail branch."
  (save-excursion
    (back-to-indentation)
    (or (looking-at-p (regexp-quote monad--guard-rail-branch))
        (looking-at-p (monad--guard-fallback-regexp)))))

(defun monad--guard-rail-fallback-line-p ()
  "Return non-nil when the current line is a guard rail fallback."
  (save-excursion
    (back-to-indentation)
    (looking-at-p (monad--guard-fallback-regexp))))

(defun monad--guard-rail-entry-line-position ()
  "Return the beginning of the guard rail entry line for point."
  (save-excursion
    (beginning-of-line)
    (cond
     ((monad--guard-rail-entry-line-p)
      (line-beginning-position))
     ((monad--guard-rail-branch-line-p)
      (catch 'found
        (while (not (bobp))
          (forward-line -1)
          (cond
           ((monad--guard-rail-entry-line-p)
            (throw 'found (line-beginning-position)))
           ((monad--guard-rail-branch-line-p)
            nil)
           ((monad--line-blank-p)
            nil)
           (t
            (throw 'found nil))))
        nil)))))

(defun monad--guard-rail-align-block-at-point (&optional pos)
  "Align the guard rail block around POS."
  (unless monad--guard-rail-aligning
    (save-excursion
      (when pos
        (goto-char pos))
      (let ((entry (monad--guard-rail-entry-line-position)))
        (when entry
          (let ((monad--guard-rail-aligning t)
                (inhibit-modification-hooks t))
            (with-silent-modifications
              (goto-char entry)
              (let ((column (monad--guard-rail-column-on-line)))
                (when column
                  (forward-line 1)
                  (while (and (not (eobp))
                              (monad--guard-rail-branch-line-p))
                    (unless (= (current-indentation) column)
                      (beginning-of-line)
                      (delete-horizontal-space)
                      (indent-to column))
                    (forward-line 1)))))))))))

(defun monad--guard-rail-align-block-near (pos)
  "Align any guard rail block near POS."
  (when pos
    (let ((marker (copy-marker pos t)))
      (unwind-protect
          (save-excursion
            (goto-char marker)
            (forward-line -4)
            (dotimes (_ 12)
              (ignore-errors
                (monad--guard-rail-align-block-at-point (point)))
              (unless (eobp)
                (forward-line 1))))
        (set-marker marker nil)))))

(defconst monad--guard-rail-char-regexp "[╭╮├╰─▶]"
  "Cheap trigger regexp for Unicode guard-rail editing.")

(defun monad--guard-rail-near-p (pos)
  "Return non-nil when a guard rail occurs near POS."
  (save-excursion
    (goto-char pos)
    (forward-line -4)
    (let ((beg (point))
          (end (save-excursion (forward-line 12) (point))))
      (goto-char beg)
      (re-search-forward monad--guard-rail-char-regexp end t))))

(defun monad--guard-rail-after-change (beg _end _len)
  "Keep nearby guard rail blocks aligned after relevant edits near BEG.

Most edits are unrelated to guard rails.  Avoid the old unconditional 12-line
structural walk on every buffer change by paying only a tiny local scan first."
  (unless (or monad--guard-rail-aligning
              (not (monad--guard-rail-near-p beg)))
    (monad--guard-rail-align-block-near beg)))

(defun monad--guard-rail-line-context-p ()
  "Return non-nil when the current line is an editable guard rail line."
  (and (monad--inside-wisp-definition-body-p)
       (monad--guard-rail-column-on-line)
       (not (monad--guard-rail-fallback-line-p))))

(defun monad--insert-guard-rail-line (column token)
  "Insert a new guard rail line at COLUMN with TOKEN."
  (delete-horizontal-space)
  (newline)
  (indent-to column)
  (insert token " "))

(defun monad--guard-rail-ret ()
  "Insert another guard branch when point is on a guard rail line."
  (when (monad--guard-rail-line-context-p)
    (let ((column (monad--guard-rail-column-on-line)))
      (end-of-line)
      (monad--insert-guard-rail-line column monad--guard-rail-branch)
      t)))

(defun monad--guard-layout-end (indent)
  "Return the last content position in the current Wisp arm at INDENT."
  (save-excursion
    (beginning-of-line)
    (let ((last-end (line-end-position))
          done)
      (forward-line 1)
      (while (and (not done) (not (eobp)))
        (cond
         ((> (current-indentation) indent)
          (setq last-end (line-end-position))
          (forward-line 1))
         ((monad--line-blank-p)
          (if (save-excursion
                (while (and (not (eobp)) (monad--line-blank-p))
                  (forward-line 1))
                (and (not (eobp))
                     (> (current-indentation) indent)))
              (progn
                (setq last-end (line-end-position))
                (forward-line 1))
            (setq done t)))
         (t
          (setq done t))))
      last-end)))

(defun monad--guard-subject-end ()
  "Return the end of the unguarded subject on the current Wisp arm."
  (save-excursion
    (beginning-of-line)
    (back-to-indentation)
    (let ((start (point))
          (line-end (line-end-position))
          found)
      (while (and (not found)
                  (re-search-forward
                   "\\(?:[ \t]+->\\(?:[ \t]+\\|$\\)\\|[ \t]+\\_<if\\_>\\)"
                   line-end t))
        (let ((candidate (match-beginning 0)))
          (when (monad--font-lock-code-position-p candidate)
            (setq found candidate))))
      (goto-char (or found line-end))
      (skip-chars-backward " \t" start)
      (point))))

(defun monad--guard-subject-info ()
  "Return plist describing an unguarded Wisp subject on the current line."
  (when (and (monad--inside-wisp-definition-body-p)
             (not (monad--guard-rail-column-on-line)))
    (save-excursion
      (beginning-of-line)
      (back-to-indentation)
      (let* ((start (point))
             (indent (current-indentation))
             (end (monad--guard-subject-end))
             (arity (and (> end start)
                         (monad--count-sexps start end))))
        (when (and arity (> arity 0))
          (list :start start
                :end end
                :indent indent
                :arity arity
                :layout-end (monad--guard-layout-end indent)))))))

(defun monad--guard-next-if-token (start end depth)
  "Return the next if/then/else token at DEPTH between START and END."
  (save-excursion
    (goto-char start)
    (catch 'found
      (while (re-search-forward "\\_<\\(if\\|then\\|else\\)\\_>" end t)
        (let ((keyword (match-string-no-properties 1))
              (beg (match-beginning 0))
              (token-end (match-end 0)))
          (when (and (= (car (monad--syntax-ppss-at beg)) depth)
                     (monad--font-lock-code-position-p beg))
            (throw 'found (list keyword beg token-end)))))
      nil)))

(defun monad--guard-find-outer-then (start end depth)
  "Find the THEN paired with the IF at START, bounded by END at DEPTH."
  (let ((cursor start)
        (nested 0)
        token
        result)
    (while (and (not result)
                (setq token (monad--guard-next-if-token cursor end depth)))
      (pcase (car token)
        ("if"
         (setq nested (1+ nested)))
        ("else"
         (when (> nested 0)
           (setq nested (1- nested))))
        ("then"
         (when (= nested 0)
           (setq result token))))
      (setq cursor (nth 2 token)))
    result))

(defun monad--guard-find-outer-else (start end depth)
  "Find the ELSE paired with the IF at START, bounded by END at DEPTH."
  (let ((cursor start)
        (nested 0)
        token
        result)
    (while (and (not result)
                (setq token (monad--guard-next-if-token cursor end depth)))
      (pcase (car token)
        ("if"
         (setq nested (1+ nested)))
        ("else"
         (if (> nested 0)
             (setq nested (1- nested))
           (setq result token))))
      (setq cursor (nth 2 token)))
    result))

(defun monad--guard-one-line-text (text)
  "Collapse layout whitespace in TEXT without changing string/comment contents."
  (with-temp-buffer
    (set-syntax-table monad-mode-syntax-table)
    (insert (string-trim text))
    (goto-char (point-min))
    (while (re-search-forward "[ \t\n\r]+" nil t)
      (let ((beg (match-beginning 0))
            (end (match-end 0)))
        (unless (let ((state (monad--syntax-ppss-at beg)))
                  (or (nth 3 state) (nth 4 state)))
          (delete-region beg end)
          (goto-char beg)
          (insert " "))))
    (string-trim
     (buffer-substring-no-properties (point-min) (point-max)))))

(defun monad--guard-parse-if-chain (start end)
  "Parse a legacy IF/THEN/ELSE chain between START and END.
Return (:arms ((COND . VALUE) ...) :fallback VALUE), or nil."
  (save-excursion
    (let ((cursor start)
          arms
          fallback)
      (catch 'failed
        (while (not fallback)
          (goto-char cursor)
          (skip-chars-forward " \t\n\r" end)
          (unless (and (< (point) end)
                       (looking-at "\\_<if\\_>")
                       (monad--font-lock-code-position-p (point)))
            (throw 'failed nil))
          (let* ((if-beg (point))
                 (depth (car (monad--syntax-ppss-at if-beg)))
                 (if-end (+ if-beg 2))
                 (then-token
                  (monad--guard-find-outer-then if-end end depth)))
            (unless then-token
              (throw 'failed nil))
            (let ((else-token
                   (monad--guard-find-outer-else
                    (nth 2 then-token) end depth)))
              (unless else-token
                (throw 'failed nil))
              (let* ((condition
                      (monad--guard-one-line-text
                       (buffer-substring-no-properties
                        if-end (nth 1 then-token))))
                     (value
                      (monad--guard-one-line-text
                       (buffer-substring-no-properties
                        (nth 2 then-token) (nth 1 else-token))))
                     (else-start (nth 2 else-token)))
                (when (or (string-empty-p condition)
                          (string-empty-p value))
                  (throw 'failed nil))
                (push (cons condition value) arms)
                (goto-char else-start)
                (skip-chars-forward " \t\n\r" end)
                (if (and (< (point) end)
                         (looking-at "\\_<if\\_>")
                         (monad--font-lock-code-position-p (point)))
                    (setq cursor (point))
                  (setq fallback
                        (monad--guard-one-line-text
                         (buffer-substring-no-properties
                          (point) end))))))))
        (when (and arms
                   fallback
                   (not (string-empty-p fallback)))
          (list :arms (nreverse arms)
                :fallback fallback))))))

(defun monad--guard-tail-after-subject (subject-end layout-end)
  "Return the legacy body start after SUBJECT-END, before LAYOUT-END."
  (save-excursion
    (goto-char subject-end)
    (skip-chars-forward " \t" layout-end)
    (when (looking-at "->")
      (goto-char (match-end 0)))
    (skip-chars-forward " \t\n\r" layout-end)
    (and (< (point) layout-end) (point))))

(defun monad--guard-insert-arm (arm)
  "Insert one parsed guard ARM."
  (insert (car arm) " -> " (cdr arm)))

(defun monad--guard-insert-parsed-chain (arity chain)
  "Insert CHAIN using the compact or hanging form selected by ARITY."
  (let ((arms (plist-get chain :arms))
        (fallback (plist-get chain :fallback)))
    (if (= arity 1)
        (progn
          (insert " " monad--guard-rail-branch " ")
          (let ((column
                 (save-excursion
                   (search-backward
                    monad--guard-rail-branch
                    (line-beginning-position)
                    t)
                   (current-column))))
            (monad--guard-insert-arm (car arms))
            (dolist (arm (cdr arms))
              (monad--insert-guard-rail-line
               column
               monad--guard-rail-branch)
              (monad--guard-insert-arm arm))
            (monad--insert-guard-rail-line
             column
             monad--guard-rail-fallback)
            (insert fallback)))
      (insert " " monad--guard-rail-hanging)
      (let ((column (1- (current-column))))
        (dolist (arm arms)
          (monad--insert-guard-rail-line
           column
           monad--guard-rail-branch)
          (monad--guard-insert-arm arm))
        (monad--insert-guard-rail-line
         column
         monad--guard-rail-fallback)
        (insert fallback)))))

(defun monad--guard-insert-empty (arity)
  "Start an empty Unicode guard tree for a subject of ARITY."
  (if (= arity 1)
      (insert " " monad--guard-rail-branch " ")
    (insert " " monad--guard-rail-hanging)
    (monad--insert-guard-rail-line
     (1- (current-column))
     monad--guard-rail-branch)))

(defun monad-guardify ()
  "Turn the current Wisp subject into the canonical Unicode guard tree.
One top-level subject uses inline `├─'.  Multiple subjects use `─╮' and
drop the first `├─' below it.  A following legacy if/then/else chain is
consumed and rewritten into guard branches; with no body, start an empty
tree and leave point after the first branch marker."
  (interactive)
  (let ((info (monad--guard-subject-info)))
    (when info
      (let* ((subject-end (plist-get info :end))
             (layout-end (plist-get info :layout-end))
             (arity (plist-get info :arity))
             (tail
              (monad--guard-tail-after-subject
               subject-end
               layout-end))
             (chain
              (and tail
                   (save-excursion
                     (goto-char tail)
                     (when (looking-at "\\_<if\\_>")
                       (monad--guard-parse-if-chain
                        tail
                        layout-end)))))
             (empty
              (save-excursion
                (goto-char subject-end)
                (skip-chars-forward " \t" layout-end)
                (when (looking-at "->")
                  (goto-char (match-end 0)))
                (skip-chars-forward " \t\n\r" layout-end)
                (>= (point) layout-end))))
        (when (or chain empty)
          (let ((origin (copy-marker subject-end nil)))
            (let ((monad--guard-rail-aligning t))
              (atomic-change-group
                (goto-char subject-end)
                (delete-region
                 subject-end
                 (if chain
                     layout-end
                   (line-end-position)))
                (if chain
                    (monad--guard-insert-parsed-chain
                     arity
                     chain)
                  (monad--guard-insert-empty arity))))
            (let ((pos (marker-position origin)))
              (set-marker origin nil)
              (monad--guard-rail-align-block-near pos))
            t))))))

(defun monad--guard-else-at-point ()
  "Return plist for an ELSE tail beginning at point, or nil."
  (save-excursion
    (let* ((origin (point))
           (rail-column
            (or (monad--guard-rail-column-on-line)
                (current-indentation)))
           (layout-end
            (monad--guard-layout-end rail-column)))
      (skip-chars-forward " \t" layout-end)
      (when (and (looking-at "\\_<else\\_>")
                 (monad--font-lock-code-position-p (point)))
        (let ((else-beg (point)))
          (goto-char (+ else-beg 4))
          (skip-chars-forward " \t\n\r" layout-end)
          (list
           :delete-beg
           (save-excursion
             (goto-char else-beg)
             (skip-chars-backward " \t" origin)
             (point))
           :value-beg (point)
           :end layout-end))))))

(defun monad--guard-insert-else-tail (column info)
  "Consume ELSE INFO and insert it at guard COLUMN."
  (let* ((value-beg (plist-get info :value-beg))
         (end (plist-get info :end))
         (chain
          (save-excursion
            (goto-char value-beg)
            (when (looking-at "\\_<if\\_>")
              (monad--guard-parse-if-chain
               value-beg
               end))))
         (value
          (unless chain
            (monad--guard-one-line-text
             (buffer-substring-no-properties
              value-beg
              end))))
         (delete-beg (plist-get info :delete-beg)))
    (delete-region delete-beg end)
    (end-of-line)
    (if chain
        (progn
          (dolist (arm (plist-get chain :arms))
            (monad--insert-guard-rail-line
             column
             monad--guard-rail-branch)
            (monad--guard-insert-arm arm))
          (monad--insert-guard-rail-line
           column
           monad--guard-rail-fallback)
          (insert (plist-get chain :fallback)))
      (monad--insert-guard-rail-line
       column
       monad--guard-rail-fallback)
      (insert value))))

(defun monad-guard-shift-ret ()
  "Do-what-I-mean Unicode guard editing.
On a guard branch, consume an `else' at point into a fallback (or expand
an `else if ... then ... else ...' chain).  With no else, append an empty
fallback.  On an unguarded Wisp subject, call `monad-guardify', choosing
`├─' for one argument and `─╮' plus a dropped `├─' for multiple arguments."
  (interactive)
  (cond
   ((monad--guard-rail-line-context-p)
    (let ((column (monad--guard-rail-column-on-line))
          (else-info (monad--guard-else-at-point)))
      (let ((monad--guard-rail-aligning t))
        (atomic-change-group
          (if else-info
              (monad--guard-insert-else-tail
               column
               else-info)
            (end-of-line)
            (monad--insert-guard-rail-line
             column
             monad--guard-rail-fallback))))
      (monad--guard-rail-align-block-near (point))))
   ((monad-guardify))
   (t
    (monad-newline))))

(defun monad--sexp-left-bounds ()
  "Return bounds of the sexp immediately left of point.
Horizontal whitespace between point and the sexp is ignored.  The sexp
must end on the current line."
  (save-excursion
    (let ((line-beg (line-beginning-position)))
      (skip-chars-backward " \t")
      (let ((end (point)))
        (when (> end line-beg)
          (condition-case nil
              (progn
                (backward-sexp 1)
                (when (>= (point) line-beg)
                  (cons (point) end)))
            (scan-error nil)
            (error nil)))))))

(defun monad-shift-ret ()
  "Split after the sexp immediately left of point.
The new line begins two columns to the right of the sexp's starting
column.  Horizontal whitespace at the split is removed so any expression
to the right moves cleanly onto the new line."
  (interactive)
  (let ((bounds (monad--sexp-left-bounds)))
    (unless bounds
      (user-error "No sexp immediately to the left"))
    (let* ((sexp-start (car bounds))
           (sexp-end (cdr bounds))
           (target-column
            (+ 2
               (save-excursion
                 (goto-char sexp-start)
                 (current-column)))))
      (atomic-change-group
        (delete-region sexp-end (point))
        (delete-horizontal-space)
        (newline)
        (indent-to target-column)))))

(defun monad-open-line (arg)
  "Open ARG lines and repair nearby guard rail alignment."
  (interactive "p")
  (let ((origin (copy-marker (point) t))
        (count (or arg 1)))
    (unwind-protect
        (progn
          (open-line count)
          (monad--guard-rail-align-block-near (marker-position origin))
          (save-excursion
            (goto-char origin)
            (forward-line count)
            (monad--guard-rail-align-block-near (point))))
      (set-marker origin nil))))

(defun monad-colon ()
  "Insert a colon and auto-indent if in asm block."
  (interactive)
  (insert ":")
  (when (monad-in-asm-form-p)
    (save-excursion
      (beginning-of-line)
      (when (looking-at "^[ \t]+\\(\\sw+:\\)")
        (delete-horizontal-space)
        (indent-to 0)))
    (save-excursion
      (beginning-of-line)
      ;; Redisplay will JIT-fontify the invalidated line.  Do not synchronously
      ;; run the complete keyword pipeline from an editing command.
      (font-lock-flush (point) (line-end-position)))))

(defun monad-syntactic-face-function (state)
  "Determine the syntactic face at STATE.

Syntax propertization already marks asm bodies, so font-lock must not perform a
backward structural asm search for every syntactic span."
  (unless (get-text-property (point) 'monad-asm-region)
    (lisp-font-lock-syntactic-face-function state)))

(defconst monad-asm-instructions
  '(;; Data movement
    "mov" "movq" "movl" "movb" "movw" "movabs" "movsx" "movzx"
    "push" "pop" "pushq" "popq" "lea" "leaq"
    ;; Arithmetic
    "add" "addq" "addl" "sub" "subq" "subl"
    "mul" "imul" "imulq" "div" "idiv"
    "inc" "incq" "incl" "dec" "decq" "decl"
    "neg" "not"
    ;; Logic
    "and" "andq" "andl" "or" "orq" "orl" "xor" "xorq" "xorl"
    "shl" "shr" "sal" "sar" "rol" "ror"
    ;; Comparison / test
    "cmp" "cmpq" "cmpl" "test" "testq" "testl"
    ;; Jumps
    "jmp" "je" "jz" "jne" "jnz" "jg" "jge" "jl" "jle"
    "ja" "jae" "jb" "jbe" "js" "jns" "jo" "jno"
    ;; Control flow
    "call" "ret" "leave" "enter" "nop"
    ;; System
    "syscall" "int" "int3" "rdtsc"
    ;; String ops
    "rep" "repe" "repz" "repne" "repnz"
    "cpuid"
    ;; ARM
    "swi" "mrs" "lsr" "cset" "csel")
  "Assembly instructions.")

(defconst monad-asm-registers
  '("%rax" "%rbx" "%rcx" "%rdx" "%rsi" "%rdi" "%rbp" "%rsp"
    "%r8"  "%r9"  "%r10" "%r11" "%r12" "%r13" "%r14" "%r15"
    "%eax" "%ebx" "%ecx" "%edx" "%esi" "%edi" "%ebp" "%esp"
    "%ax"  "%bx"  "%cx"  "%dx"
    "%al"  "%bl"  "%cl"  "%dl"  "%ah"  "%bh"  "%ch"  "%dh"
    "%rip" "%eip"
    ;; ARM
    "r0" "r1" "r2" "r3" "r4" "r5" "r6" "r7"
    "r8" "r9" "r10" "r11" "r12" "sp" "lr" "pc")
  "Assembly registers.")

(defconst monad--asm-instruction-regexp
  (concat "\\_<\\(?:" (regexp-opt monad-asm-instructions) "\\)\\_>")
  "Regexp matching native Monad asm instructions.")

(defconst monad--asm-register-regexp
  (concat "\\_<\\(?:" (regexp-opt monad-asm-registers) "\\)\\_>")
  "Regexp matching native Monad asm registers.")

(defconst monad--asm-token-regexp
  (concat
   "\\(?:"
   "\\(;.*$\\)"
   "\\|^[ \\t]*\\([.a-zA-Z_][a-zA-Z0-9_]*\\):"
   "\\|\\(" monad--asm-instruction-regexp "\\)"
   "\\|\\(" monad--asm-register-regexp "\\)"
   "\\|\\(\\.[a-zA-Z_][a-zA-Z0-9_]*\\)"
   "\\|\\(-?[0-9]+(%[a-z]+\\|\\$?0[xX][0-9a-fA-F]+\\|\\$?-?[0-9]+\\)"
   "\\)")
  "One-pass regexp for the asm tokens Monad highlights itself.")

(defvar-local monad--asm-match-face nil
  "Face selected by `monad-asm-token-matcher' for the current token.")

(defun monad--asm-token-face ()
  "Return the face selected for the current asm token."
  monad--asm-match-face)

(defun monad-asm-token-matcher (limit)
  "Match the next asm token before LIMIT in one pass.

The asm region is already identified by syntax propertization, so this matcher
walks only `monad-asm-region' spans.  This replaces one complete font-lock scan
per asm keyword class and avoids repeated structural `monad-in-asm-form-p'
queries."
  (unless (monad--font-lock-feature-p monad--font-lock-feature-asm)
    (goto-char limit))
  (catch 'found
    (while (< (point) limit)
      (if (get-text-property (point) 'monad-asm-region)
          (let ((region-end
                 (or (next-single-property-change
                      (point) 'monad-asm-region nil limit)
                     limit)))
            (if (re-search-forward monad--asm-token-regexp region-end t)
                (let ((group
                       (cond
                        ((match-beginning 1) 1)
                        ((match-beginning 2) 2)
                        ((match-beginning 3) 3)
                        ((match-beginning 4) 4)
                        ((match-beginning 5) 5)
                        ((match-beginning 6) 6))))
                  (when group
                    (setq monad--asm-match-face
                          (cond
                           ((= group 1) 'font-lock-comment-face)
                           ((= group 2) 'font-lock-function-name-face)
                           ((= group 3) 'font-lock-keyword-face)
                           ((= group 4) 'font-lock-variable-name-face)
                           ((= group 5) 'font-lock-builtin-face)
                           (t 'font-lock-constant-face)))
                    (let ((beg (match-beginning group))
                          (end (match-end group)))
                      (set-match-data (list beg end beg end))
                      (goto-char end)
                      (throw 'found t))))
              (goto-char region-end)))
        (goto-char
         (or (next-single-property-change
              (point) 'monad-asm-region nil limit)
             limit))))
    nil))

(defun monad-block-comment-matcher (limit)
  "Match -| ... |- block comments or -| paragraph comments up to LIMIT."
  (when (and (monad--font-lock-feature-p
              monad--font-lock-feature-block-comment)
             (re-search-forward "-|" limit t))
    (let* ((open-start (match-beginning 0))
           (after-open (match-end 0))
           (close-pos  (save-excursion
                         (goto-char after-open)
                         (search-forward "|-" nil t))))
      (cond
       ;; Block comment: found |- with no nested -| before it
       ((and close-pos
             (not (save-excursion
                    (goto-char after-open)
                    (search-forward "-|" close-pos t))))
        (put-text-property open-start close-pos 'font-lock-multiline t)
        (set-match-data (list open-start close-pos))
        (goto-char close-pos))
       ;; Paragraph comment: no valid |- — highlight until first empty line
       (t
        (let ((para-end (save-excursion
                          (goto-char after-open)
                          (catch 'done
                            (while (not (eobp))
                              (forward-line 1)
                              (when (looking-at "^$")
                                (throw 'done (point))))
                            (point)))))
          (put-text-property open-start para-end 'font-lock-multiline t)
          (set-match-data (list open-start para-end))
          ;; A function matcher must leave point at or beyond its match.
          ;; Returning with point just after `-|' makes font-lock rescan text
          ;; that the matcher has already claimed and can amplify multiline
          ;; refontification into pathological repeated work.
          (goto-char para-end))))
      t)))

(defun monad-define-line-comment-matcher (limit)
  "Match `| ...' comments in `define name value | ...' lines up to LIMIT."
  (let (found)
    (while (and (not found)
                (re-search-forward "^[ \t]*define\\_>" limit t))
      (let* ((line-beg (line-beginning-position))
             (line-end (line-end-position))
             (comment-start
              (save-excursion
                (save-restriction
                  (narrow-to-region line-beg line-end)
                  (goto-char (match-end 0))
                  (skip-chars-forward " \t")
                  (condition-case nil
                      (progn
                        (forward-sexp 1)
                        (skip-chars-forward " \t")
                        (forward-sexp 1)
                        (skip-chars-forward " \t")
                        (and (eq (char-after) ?|)
                             (point)))
                    (error nil))))))
        (if (and comment-start (< comment-start limit))
            (let ((comment-end (min line-end limit)))
              (set-match-data (list comment-start comment-end))
              (goto-char comment-end)
              (setq found t))
          (goto-char (min line-end limit)))))
    found))

(defun monad--skip-wisp-value-on-line (line-end)
  "Skip one Wisp value before LINE-END.
Return non-nil when the value is complete.

This handles normal Emacs sexps and Monad quoted list literals of the form
`⌜ ... ⌝'.  When a `⌜' has no matching `⌝' before LINE-END, move to
LINE-END and return nil so trailing text is not treated as a docstring yet."
  (skip-chars-forward " \t" line-end)
  (cond
   ((>= (point) line-end)
    nil)
   ((eq (char-after) ?⌜)
    (forward-char 1)
    (if (search-forward "⌝" line-end t)
        t
      (goto-char line-end)
      nil))
   (t
    (condition-case nil
        (progn
          (forward-sexp 1)
          (when (> (point) line-end)
            (goto-char line-end))
          t)
      (error
       (goto-char line-end)
       nil)))))

(defun monad-wisp-typed-value-docstring-matcher (limit)
  "Match docs after Wisp typed value defines up to LIMIT.
Supports same-line docs and an indented doc block on following lines.
This matcher is line-based so font-lock always moves forward."
  (let (found)
    (while (and (monad--font-lock-feature-p
                 monad--font-lock-feature-wisp-typed-doc)
                (not found)
                (re-search-forward
                 "^[ \t]*\\(?:([ \t]*\\)?\\(?:define\\|method\\)\\s-+\\["
                 limit t))
      (let ((header-indent (save-excursion
                             (goto-char (match-beginning 0))
                             (current-indentation)))
            (line-end (min (line-end-position) limit))
            match-start
            match-end)
        (save-excursion
          (goto-char (match-end 0))
          (condition-case nil
              (progn
                (backward-char 1)
                (forward-sexp 1)
                (skip-chars-forward " \t" line-end)
                (when (monad--skip-wisp-value-on-line line-end)
                  (skip-chars-forward " \t" line-end)
                  (cond
                   ((and (< (point) line-end)
                         (not (eq (char-after) ?\;))
                         (not (eq (char-after) ?:)))
                    (setq match-start (point)
                          match-end line-end))
                   ((>= (point) line-end)
                    (forward-line 1)
                    (when (and (< (point) limit)
                               (> (current-indentation) header-indent)
                               (not (looking-at-p "^[ \t]*$"))
                               (not (looking-at-p "^[ \t]*;"))
                               (not (looking-at-p "^[ \t]*:"))
                               (not (looking-at-p "^[ \t]*\\(?:define\\|method\\|layout\\|type\\|data\\|module\\|import\\|tests\\|test\\)\\_>")))
                      (setq match-start (save-excursion
                                          (back-to-indentation)
                                          (point)))
                      (while (and (< (point) limit)
                                  (> (current-indentation) header-indent)
                                  (not (looking-at-p "^[ \t]*$"))
                                  (not (looking-at-p "^[ \t]*;"))
                                  (not (looking-at-p "^[ \t]*:"))
                                  (not (looking-at-p "^[ \t]*\\(?:define\\|method\\|layout\\|type\\|data\\|module\\|import\\|tests\\|test\\)\\_>")))
                        (setq match-end (min (line-end-position) limit))
                        (forward-line 1)))))))
            (error nil)))
        (if (and match-start match-end (< match-start match-end))
            (progn
              (put-text-property match-start match-end
                                 'font-lock-multiline t)
              (set-match-data
               (list match-start match-end match-start match-end))
              (goto-char match-end)
              (setq found t))
          (goto-char line-end))))
    found))

(defun monad-refinement-type-docstring-matcher (limit)
  "Match indented docstrings following refinement type bodies up to LIMIT."
  (let (found)
    (while (and (monad--font-lock-feature-p
                 monad--font-lock-feature-refinement-doc)
                (not found)
                (re-search-forward
                 (concat "^[ \t]*(\\?type[ \t]+"
                         monad--identifier-regexp "\\_>")
                 limit t))
      (unless (nth 8 (syntax-ppss))
        (save-excursion
          (goto-char (match-end 0))
          (skip-chars-forward " \t\n")
          (when (and (< (point) limit)
                     (eq (char-after) ?\{))
            (condition-case nil
                (progn
                  (forward-sexp 1)
                  (skip-chars-forward " \t\n")
                  (when (and (< (point) limit)
                             (eq (char-after) ?\")
                             (> (current-indentation) 0))
                    (let ((s (point)))
                      (forward-sexp 1)
                      (when (<= (point) limit)
                        (set-match-data (list s (point) s (point)))
                        (setq found t)))))
              (error nil))))))
    found))

(defconst monad--layout-field-regexp
  "\\[[^][\n]*::[^][\n]*\\]"
  "Regexp matching one layout field form on a single line.")

(defun monad--layout-header-line-p ()
  "Return non-nil when the current line starts a layout form."
  (save-excursion
    (save-match-data
      (beginning-of-line)
      (looking-at-p "^[ \t]*\\(?:([ \t]*\\)?layout\\_>"))))

(defun monad--layout-line-in-layout-p ()
  "Return non-nil when the current line belongs to a layout.
This is deliberately indentation based and cheap for font-lock."
  (save-match-data
    (or
     (monad--layout-header-line-p)
     (save-excursion
       (let ((origin-indent (current-indentation))
             (done nil)
             (ok nil))
         (when (> origin-indent 0)
           (while (and (not done) (not (bobp)))
             (forward-line -1)
             (cond
              ((monad--layout-header-line-p)
               (setq ok (< (current-indentation) origin-indent)
                     done t))
              ((and (= (current-indentation) 0)
                    (not (looking-at-p "^[ \t]*$")))
               (setq done t))
              ((and (< (current-indentation) origin-indent)
                    (not (looking-at-p "^[ \t]*$")))
               (setq done t)))))
         ok)))))

(defun monad--layout-real-field-start-on-line (line-end)
  "Return the start of the next real layout field before LINE-END."
  (save-excursion
    (let ((found nil))
      (while (and (not found)
                  (re-search-forward monad--layout-field-regexp line-end t))
        (setq found (match-beginning 0)))
      found)))

(defun monad--layout-field-doc-end (field-end line-end)
  "Return the doc end after FIELD-END, before the next field or LINE-END."
  (save-excursion
    (goto-char field-end)
    (or (monad--layout-real-field-start-on-line line-end)
        line-end)))

(defun monad--layout-match-field-doc-on-line (line-end)
  "Match one layout field docstring on the current line before LINE-END."
  (let ((matched nil))
    (while (and (not matched)
                (re-search-forward monad--layout-field-regexp line-end t))
      (let* ((field-end (match-end 0))
             (doc-end (monad--layout-field-doc-end field-end line-end))
             doc-start)
        (goto-char field-end)
        (skip-chars-forward " \t" doc-end)
        (setq doc-start (point))
        (cond
         ((>= doc-start doc-end)
          (goto-char field-end))
         ((eq (char-after doc-start) ?:)
          (goto-char field-end))
         (t
          (put-text-property doc-start doc-end
                             'monad-layout-field-docstring t)
          (set-match-data (list doc-start doc-end doc-start doc-end))
          (goto-char doc-end)
          (setq matched t)))))
    matched))

(defun monad--layout-skip-balanced-token-on-line (line-end)
  "Skip one balanced bracket token before LINE-END.
Always make forward progress, including on temporarily malformed input."
  (when (and (< (point) line-end)
             (memq (char-after) '(?\( ?\[ ?\{)))
    (let ((before (point)))
      (condition-case nil
          (progn
            (forward-sexp 1)
            (when (> (point) line-end)
              (goto-char line-end))
            (> (point) before))
        (error
         ;; Never leave point on the same opening delimiter.
         (goto-char (min line-end (1+ before)))
         (skip-chars-forward "^ \t([{]" line-end)
         (> (point) before))))))

(defun monad--layout-skip-token-on-line (line-end)
  "Skip one layout metadata token before LINE-END.
This is delimiter-aware: v[x y] is skipped as v plus the whole [x y],
not as v[x followed by leaked doc text."
  (skip-chars-forward " \t" line-end)
  (cond
   ((>= (point) line-end)
    nil)
   ((monad--layout-skip-balanced-token-on-line line-end)
    t)
   (t
    (let ((before (point)))
      (skip-chars-forward "^ \t([{]" line-end)
      (while (and (< (point) line-end)
                  (monad--layout-skip-balanced-token-on-line line-end)))
      (> (point) before)))))

(defun monad--layout-skip-metadata-tail-on-line (line-end)
  "Skip metadata payload bracket/list tails before LINE-END.

Always advance point so malformed input cannot trap font-lock."
  (skip-chars-forward " \t" line-end)
  (while (and (< (point) line-end)
              (memq (char-after) '(?\[ ?\( ?\{))
              (not (looking-at-p monad--layout-field-regexp)))
    (let ((before (point)))
      (monad--layout-skip-token-on-line line-end)
      ;; Defensive progress guarantee: a font-lock scanner must never
      ;; return to the same position indefinitely.
      (when (= (point) before)
        (goto-char (min line-end (1+ before)))))
    (skip-chars-forward " \t" line-end)))

(defun monad--layout-skip-metadata-on-line (line-end)
  "Skip leading :metadata payloads before a layout docstring and LINE-END."
  (skip-chars-forward " \t" line-end)
  (while (and (< (point) line-end)
              (eq (char-after) ?:))
    (monad--layout-skip-token-on-line line-end)
    (skip-chars-forward " \t" line-end)
    (when (and (< (point) line-end)
               (not (eq (char-after) ?:))
               (not (eq (char-after) ?\[))
               (not (eq (char-after) ?\;))
               (not (looking-at-p monad--layout-field-regexp)))
      (monad--layout-skip-token-on-line line-end)
      (monad--layout-skip-metadata-tail-on-line line-end))
    (skip-chars-forward " \t" line-end)))

(defun monad--layout-header-doc-start (line-end)
  "Return an inline layout header docstring start before LINE-END, or nil."
  (save-excursion
    (beginning-of-line)
    (skip-chars-forward " \t" line-end)
    (when (looking-at "\\(?:([ \t]*\\)?layout\\_>")
      (goto-char (match-end 0))
      (skip-chars-forward " \t" line-end)
      (condition-case nil
          (forward-sexp 1)
        (error
         (goto-char line-end)))
      (skip-chars-forward " \t" line-end)
      (monad--layout-skip-metadata-on-line line-end)
      (let ((doc-start (point)))
        (unless (or (>= doc-start line-end)
                    (eq (char-after doc-start) ?\[)
                    (eq (char-after doc-start) ?:)
                    (eq (char-after doc-start) ?\;))
          doc-start)))))

(defun monad--layout-doc-end-on-line (doc-start line-end)
  "Return the end of a layout docstring from DOC-START through LINE-END."
  (save-excursion
    (goto-char doc-start)
    (let ((field-start (monad--layout-real-field-start-on-line line-end)))
      (goto-char (or field-start line-end))
      (skip-chars-backward " \t" doc-start)
      (point))))

(defun monad--layout-match-block-doc-on-line (line-end)
  "Match one whole-layout docstring line before LINE-END."
  (let* ((header-doc-start (monad--layout-header-doc-start line-end))
         (doc-start nil)
         (doc-end nil))
    (beginning-of-line)
    (skip-chars-forward " \t" line-end)
    (setq doc-start (or header-doc-start (point)))
    (goto-char doc-start)
    (setq doc-end (monad--layout-doc-end-on-line doc-start line-end))
    (cond
     ((>= doc-start doc-end)
      nil)
     ((and (not header-doc-start)
           (looking-at-p "\\(?:([ \t]*\\)?layout\\_>"))
      nil)
     ((eq (char-after doc-start) ?\[)
      nil)
     ((eq (char-after doc-start) ?:)
      nil)
     ((eq (char-after doc-start) ?\;)
      nil)
     ((looking-at-p (concat monad--identifier-regexp "[ \t]*::"))
      nil)
     (t
      (put-text-property doc-start doc-end
                         'monad-layout-docstring t)
      (set-match-data (list doc-start doc-end doc-start doc-end))
      (goto-char doc-end)
      t))))

(defun monad-layout-docstring-matcher (limit)
  "Match layout field and whole-layout docstrings up to LIMIT.
Inside a layout, text after a field closing bracket is a field docstring.
Indented non-field, non-metadata text lines are whole-layout docstrings.
This matcher always moves forward and does not call `up-list'."
  (when (and monad-highlight-layout-field-docstrings
             (monad--font-lock-feature-p monad--font-lock-feature-layout))
    (let ((matched nil))
      (while (and (not matched) (< (point) limit))
        (let* ((scan-start (point))
               (line-start (line-beginning-position))
               (line-end (min (line-end-position) limit))
               (content-start
                (save-excursion
                  (beginning-of-line)
                  (skip-chars-forward " \t" line-end)
                  (point))))
          (cond
           ((>= scan-start line-end)
            (forward-line 1))
           ((not (monad--layout-line-in-layout-p))
            (forward-line 1))
           ((monad--layout-match-field-doc-on-line line-end)
            (setq matched t))
           ((or (monad--layout-header-line-p)
                (<= scan-start content-start))
            (goto-char line-start)
            (if (monad--layout-match-block-doc-on-line line-end)
                (setq matched t)
              (goto-char line-start)
              (forward-line 1)))
           (t
            (goto-char line-start)
            (forward-line 1)))))
      matched)))

(defconst monad-metadata-keyword-regexp
  "\\(?:^\\|[ \t\n([{]\\)\\(:[[:alnum:]_-]+\\)"
  "Regexp matching a genuine Monad metadata keyword.
Group 1 contains only the colon-prefixed keyword.")

(defun monad-metadata-keyword-matcher (limit)
  "Match genuine Monad metadata keywords up to LIMIT."
  (catch 'found
    (while (and (monad--font-lock-feature-p monad--font-lock-feature-metadata)
                (re-search-forward monad-metadata-keyword-regexp limit t))
      (let ((beg (match-beginning 1))
            (end (match-end 1)))
        (when (and beg end
                   (> end beg)
                   (monad--font-lock-code-position-p beg))
          (set-match-data (list beg end beg end))
          ;; Font-lock matchers must finish beyond the returned match.
          (goto-char end)
          (throw 'found t))))
    nil))

(defun monad-metadata-link-matcher (limit)
  "Match values following :reference-* metadata keys up to LIMIT."
  (catch 'found
    (while (and (monad--font-lock-feature-p monad--font-lock-feature-metadata)
                (re-search-forward
                 "^\\s-*:reference-\\(?:\\sw\\|\\s_\\)+\\_>[ \t]+\\([^ \t\n]+\\)"
                 limit t))
      (let ((beg (match-beginning 1))
            (end (match-end 1)))
        (when (and beg end
                   (monad--font-lock-code-position-p beg))
          (set-match-data (list beg end beg end))
          (throw 'found t))))
    nil))

(defun monad-alias-value-matcher (limit)
  "Match the value after :alias up to LIMIT."
  (catch 'found
    (while (and (monad--font-lock-feature-p monad--font-lock-feature-metadata)
                (re-search-forward ":alias\\_>" limit t))
      (let ((line-end (min (line-end-position) limit))
            alias-start
            alias-end)
        (if (not (monad--font-lock-code-position-p (match-beginning 0)))
            (goto-char line-end)
          (skip-chars-forward " \t" line-end)
          (setq alias-start (point))
          (unless (or (>= alias-start line-end)
                      (eq (char-after alias-start) ?:)
                      (eq (char-after alias-start) ?\;))
            (skip-chars-forward "^ \t\n;" line-end)
            (setq alias-end (point)))
          (if (and alias-start alias-end (< alias-start alias-end))
              (progn
                (set-match-data (list alias-start alias-end alias-start alias-end))
                (goto-char alias-end)
                (throw 'found t))
            (goto-char line-end)))))
    nil))

(defun monad-doc-metadata-payload-matcher (limit)
  "Match :doc metadata and its payload up to LIMIT."
  (let (found)
    (while (and (monad--font-lock-feature-p monad--font-lock-feature-metadata)
                (not found)
                (re-search-forward ":doc\\_>" limit t))
      (let ((doc-keyword-start (match-beginning 0))
            (doc-keyword-end (match-end 0))
            (line-end (min (line-end-position) limit))
            doc-start
            doc-end)
        (if (not (monad--font-lock-code-position-p doc-keyword-start))
            (goto-char line-end)
          (skip-chars-forward " \t" line-end)
          (cond
           ((eq (char-after) ?\")
            (setq doc-start (point))
            (condition-case nil
                (progn
                  (forward-sexp 1)
                  (when (<= (point) limit)
                    (setq doc-end (point))))
              (error nil)))
           ((< (point) line-end)
            (setq doc-start (point)
                  doc-end line-end)))
          (if (and doc-start doc-end (< doc-start doc-end))
              (progn
                (set-match-data
                 (list doc-keyword-start doc-end
                       doc-keyword-start doc-keyword-end
                       doc-start doc-end))
                (goto-char doc-end)
                (setq found t))
            (goto-char line-end)))))
    found))

(defun monad--class-metadata-comment-p (pos)
  "Return non-nil for a direct class-body pipe comment at POS.

A class comment may be labeled, plain prose, a continuation, or a
standalone pipe.  Only pipes at the indentation of direct class members
are comments; more deeply indented guard clauses remain code."
  (save-excursion
    (goto-char pos)
    (beginning-of-line)
    (let ((indent (current-indentation)))
      (when (and (> indent 0)
                 (looking-at-p "^[ \t]*|\\(?:[ \t]\\|$\\)"))
        (catch 'class-header
          (while (= (forward-line -1) 0)
            (unless (looking-at-p "^[ \t]*$")
              (when (< (current-indentation) indent)
                (throw 'class-header
                       (and (looking-at-p "^[ \t]*class\\_>")
                            (save-excursion
                              (forward-line 1)
                              (while (and (< (point) pos)
                                          (looking-at-p "^[ \t]*$"))
                                (forward-line 1))
                              (= (current-indentation) indent)))))))
          nil)))))

(defun monad-leading-pipe-comment-matcher (limit)
  "Match top-level pipe prose and class metadata comments before LIMIT.

Column-zero pipe lines remain ordinary Monad prose comments.
Indented, labeled metadata lines inside class declarations also receive
`font-lock-comment-face', including the leading pipe and entire payload.

Ordinary guards, pattern alternatives, and pipelines are not comments."
  (catch 'found
    (while (and (or
                 (monad--font-lock-feature-p
                  monad--font-lock-feature-leading-pipe)
                 (monad--font-lock-feature-p
                  monad--font-lock-feature-class))
                (re-search-forward "^[ \t]*|.*$" limit t))
      (let* ((beg (line-beginning-position))
             (pipe-pos
              (save-excursion
                (goto-char beg)
                (skip-chars-forward " \t")
                (point)))
             end)
        (cond
         ;; Preserve consecutive column-zero prose comments.
         ((= beg pipe-pos)
          (goto-char beg)
          (while (looking-at "^|.*$")
            (setq end (line-end-position))
            (forward-line 1))
          (put-text-property beg end 'font-lock-multiline t)
          (set-match-data (list beg end beg end))
          (goto-char end)
          (throw 'found t))

         ;; Class annotations are comments even when indented.
         ((monad--class-metadata-comment-p beg)
          (setq end (line-end-position))
          (set-match-data (list beg end beg end))
          (goto-char end)
          (throw 'found t)))))
    nil))

(defun monad--todo-comment-position-p (pos)
  "Return non-nil when POS belongs to any Monad comment form."
  (monad--comment-text-position-p pos))

(defvar monad--todo-regexp-cache-key nil
  "Keyword names used to build `monad--todo-regexp-cache'.")

(defvar monad--todo-regexp-cache nil
  "Cached regexp used by `monad-todo-matcher'.")

(defun monad--todo-regexp ()
  "Return the cached regexp for `monad-todo-keyword-faces'."
  (let ((key (mapcar #'car monad-todo-keyword-faces)))
    (unless (equal key monad--todo-regexp-cache-key)
      (setq monad--todo-regexp-cache-key (copy-sequence key)
            monad--todo-regexp-cache (regexp-opt key 'symbols)))
    monad--todo-regexp-cache))

(defun monad--todo-face-for-match ()
  "Return the configured face for the current TODO match."
  (cdr (assoc (match-string-no-properties 1)
              monad-todo-keyword-faces)))

(defun monad-todo-matcher (limit)
  "Match a configured TODO keyword inside Monad comment text up to LIMIT."
  (when (and monad-highlight-todos
             monad-todo-keyword-faces)
    (let ((regexp (monad--todo-regexp)))
      (catch 'found
        (while (re-search-forward regexp limit t)
          (let* ((beg (match-beginning 0))
                 (keyword-end (match-end 0))
                 (keyword
                  (buffer-substring-no-properties beg keyword-end))
                 (face (cdr (assoc keyword monad-todo-keyword-faces))))
            (when (and face
                       (monad--todo-comment-position-p beg))
              (let ((end keyword-end))
                (when (and monad-todo-highlight-punctuation
                           (not
                            (string-empty-p
                             monad-todo-highlight-punctuation)))
                  (save-excursion
                    (goto-char keyword-end)
                    (when (looking-at monad-todo-highlight-punctuation)
                      (setq end (min limit (match-end 0))))))
                ;; Group 0 includes optional punctuation.
                ;; Group 1 remains exactly the keyword so its face can
                ;; be looked up without stripping punctuation.
                (set-match-data
                 (list beg end
                       beg keyword-end))
                (goto-char end)
                (throw 'found t)))))
        nil))))

(defun monad--disable-hl-todo ()
  "Disable external `hl-todo-mode' in the current Monad buffer."
  (when (and (derived-mode-p 'monad-mode)
             (bound-and-true-p hl-todo-mode)
             (fboundp 'hl-todo-mode))
    (hl-todo-mode -1)))

(defun monad--disable-rainbow-mode ()
  "Disable external `rainbow-mode' in the current Monad buffer."
  (when (and (derived-mode-p 'monad-mode)
             (bound-and-true-p rainbow-mode)
             (fboundp 'rainbow-mode))
    (rainbow-mode -1)))

(defun monad-bang-matcher (limit)
  "Match exclamation marks in Monad code up to LIMIT."
  (catch 'found
    (while (search-forward "!" limit t)
      (let ((beg (1- (point))))
        (when (monad--font-lock-code-position-p beg)
          (set-match-data (list beg (point)))
          (throw 'found t))))
    nil))

(defun monad--bang-face ()
  "Return the appropriate face for the current exclamation mark."
  (let* ((beg (match-beginning 0))
         (prev (char-before beg))
         (next (char-after (match-end 0))))
    (if (and prev
             (not (eq prev ?!))
             (memq (char-syntax prev) '(?w ?_))
             (not (and next
                       (memq (char-syntax next) '(?w ?_)))))
        'monad-bang-suffix-face
      'monad-negation-face)))

(defun monad-mixfix-underscore-matcher (limit)
  "Match mixfix operator argument-hole underscores before LIMIT."
  (catch 'found
    (while (re-search-forward
            "\\(_\\)[^[:alnum:]_[:space:]]+\\(_\\)"
            limit t)
      (let ((beg (match-beginning 0)))
        (when (and (monad--font-lock-code-position-p beg)
                   (not (monad--comment-text-position-p beg)))
          (throw 'found t))))
    nil))

(defconst monad--toplevel-declaration-regexp
  "^\\([[:alpha:]_]\\(?:\\sw\\|\\s_\\)*\\)\\(?:[ \t]\\|$\\)"
  "Match a column-zero identifier that may start a top-level declaration.
Group 1 is the candidate name.")

(defun monad--toplevel-declaration-line-p ()
  "Return non-nil when the current match is a signature or equation head.
Accepts `name : Type', a line containing ` = ', or a line whose body
continues on following indented lines (guards, match arms).  Must be
called right after matching `monad--toplevel-declaration-regexp'."
  (let ((name-end (match-end 1)))
    (or (save-excursion
          (goto-char name-end)
          (looking-at-p "[ \t]*:[ \t]"))
        (save-excursion
          (goto-char name-end)
          (let ((line-end (line-end-position)))
            (and (re-search-forward "[ \t]=" line-end t)
                 (or (memq (char-after) '(?\s ?\t))
                     (= (point) line-end)))))
        (save-excursion
          (forward-line 1)
          (looking-at-p "[ \t]+[^ \t\n]")))))

(defvar-local monad--infix-signatures-cache nil
  "Cached (MODIFIED-TICK . OPERATORS) for declared infix functions.")

(defconst monad--infix-signature-regexp
  "^[ \t]*_[ \t]*\\([^ \t\n:_]+\\)[ \t]*_[ \t]*:[ \t]"
  "Match a binary mixfix signature and capture its operator in group 1.

Both `_∧_' and `_ ∧ _' are equivalent declarations.
Whitespace around argument holes has no semantic significance.")

(defun monad--infix-signature-operators ()
  "Return operators declared by binary mixfix signatures.

Recognize `_OP_', `_ OP _', `_OP _', and `_ OP_'.
The underscores are argument holes; OP is the function name.

The index is buffer-local and rebuilt after source modifications."
  (let ((tick (buffer-chars-modified-tick)))
    (unless (and monad--infix-signatures-cache
                 (= (car monad--infix-signatures-cache) tick))
      (let ((operators (make-hash-table :test #'equal)))
        (save-excursion
          (save-restriction
            (widen)
            (save-match-data
              (goto-char (point-min))
              (while (re-search-forward
                      monad--infix-signature-regexp nil t)
                (let ((operator (match-string-no-properties 1))
                      (beg (match-beginning 1)))
                  (when (monad--font-lock-code-position-p beg)
                    (puthash operator t operators)))))))
        (setq monad--infix-signatures-cache
              (cons tick operators))))
    (cdr monad--infix-signatures-cache)))

(defun monad-infix-signature-matcher (limit)
  "Highlight operators in mixfix type signatures before LIMIT.

For both `_∧_ : Bool → Bool → Bool' and
`_ ∧ _ : Bool → Bool → Bool', only `∧' receives
`monad-toplevel-declaration-face'.

Argument holes retain `monad-underscore-face'."
  (catch 'found
    (while (re-search-forward
            monad--infix-signature-regexp limit t)
      (let ((beg (match-beginning 1))
            (end (match-end 1)))
        (when (monad--font-lock-code-position-p beg)
          (set-match-data (list beg end beg end))
          (goto-char end)
          (throw 'found t))))
    nil))

(defun monad--toplevel-infix-head-bounds (beg)
  "Return the bounds of an infix function head in the equation at BEG.

For `_∧_ : Bool → Bool → Bool', identify `∧' in `t ∧ b = b'.
Parse the operands as sexps, so nested patterns cannot masquerade as
an operator head.  Boolean literals remain ordinary patterns."
  (save-excursion
    (save-match-data
      (goto-char beg)
      (let ((eol (line-end-position))
            (operators (monad--infix-signature-operators)))
        (when (condition-case nil
                  (progn (forward-sexp 1) t)
                (error nil))
          (skip-chars-forward " \t" eol)
          (let ((head-beg (point)))
            (when (search-forward "=" eol t)
              (goto-char head-beg)
              (when (looking-at "[^ \t\n]+")
                (let* ((operator (match-string-no-properties 0))
                       (head-end (match-end 0)))
                  (goto-char head-end)
                  (when (and (gethash operator operators)
                             (monad--font-lock-code-position-p head-beg))
                    (skip-chars-forward " \t" eol)
                    (when (and (< (point) eol)
                               (condition-case nil
                                   (progn (forward-sexp 1) t)
                                 (error nil))
                               (progn
                                 (skip-chars-forward " \t" eol)
                                 (looking-at-p "=")))
                      (cons head-beg head-end))))))))))))

(defun monad-toplevel-declaration-matcher (limit)
  "Highlight the actual function head before LIMIT, not the first pattern.

A declaration `_∧_ : ...' introduces `∧'.  In `t ∧ b = b' the
function head is `∧', not the left operand t.  Prefix definitions
continue to use their first identifier as the head."
  (catch 'found
    (while (re-search-forward monad--toplevel-declaration-regexp limit t)
      (let* ((beg (match-beginning 1))
             (end (match-end 1))
             (keyword-p
              (save-excursion
                (save-match-data
                  (goto-char beg)
                  (and (looking-at monad--toplevel-keyword-regexp)
                       (= (match-end 0) end)))))
             (opaque-p
              (and (= (- end beg) 6)
                   (save-excursion
                     (goto-char beg)
                     (looking-at-p "opaque\\_>"))))
             (boolean-p
              (save-excursion
                (save-match-data
                  (goto-char beg)
                  (and (looking-at "\\(?:t\\|f\\|True\\|False\\)\\_>")
                       (= (match-end 0) end))))))
        (when (and (not keyword-p)
                   (not opaque-p)
                   (monad--font-lock-code-position-p beg))
          (let* ((infix (monad--toplevel-infix-head-bounds beg))
                 (signature-p
                  (save-excursion
                    (goto-char end)
                    (looking-at-p "[ \t]*:[ \t]")))
                 (prefix-p
                  (and (or signature-p
                           (not boolean-p))
                       (save-excursion
                         (save-match-data
                           (goto-char beg)
                           (when (looking-at monad--toplevel-declaration-regexp)
                             (monad--toplevel-declaration-line-p)))))))
            (when (or infix prefix-p)
              (let ((head-beg (if infix (car infix) beg))
                    (head-end (if infix (cdr infix) end)))
                (when (<= head-end limit)
                  (set-match-data
                   (list head-beg head-end head-beg head-end))
                  (goto-char head-end)
                  (throw 'found t)))))))
    nil)))

(defun monad-font-lock-keywords ()
  "Return font-lock keywords for Wisp mode."
  (append
   (list
    '(monad-class-default-method-matcher (0 'monad-class-default-method-face t))
    '(monad-arrow-matcher (0 (monad--arrow-face) t))
    '(monad-guard-rail-matcher (0 'monad-guard-rail-face t))
    '(monad-box-comment-matcher (0 font-lock-comment-face t))
    '(monad-margin-note-matcher (0 font-lock-comment-face t))
    '(monad-leading-pipe-comment-matcher (0 font-lock-comment-face t))
    '(monad-block-comment-matcher
      (0 (progn
           (put-text-property (match-beginning 0)
                              (match-end 0)
                              'font-lock-multiline t)
           font-lock-comment-face)
         t))
    '(monad-commentary-section-matcher (0 font-lock-comment-face t))
    '(monad-commentary-code-matcher
      (0 'monad-commentary-code-face t))
    '("^[ \t]*define[ \t]+[^ \t\n|]+[ \t]+[^ \t\n|]+[ \t]*\\(|.*\\)$"
      (1 font-lock-comment-face t))

    ;; Native Monad TODO highlighting.
    ;; Keep this after every comment matcher so custom Monad comments have
    ;; already received `font-lock-comment-face' before TODO recognition.
    '(monad-todo-matcher
      (0 (monad--todo-face-for-match) t))

    '(monad-wisp-typed-value-docstring-matcher (0 font-lock-doc-face t))
    '(monad-refinement-type-docstring-matcher (0 font-lock-doc-face t))
    '(monad-layout-docstring-matcher (0 font-lock-doc-face t))
    '(monad-fast-literal-matcher (0 (monad--fast-literal-face) t))
    '(monad-color-literal-matcher
      (0 (monad--color-literal-face) t)
      (1 (monad--color-literal-paren-face) t)
      (6 (monad--color-literal-paren-face) t))
    '("\\<include\\s-+\\(<[^>\n]+>\\)"
      (1 font-lock-string-face t))

    ;; Mixfix signatures:
    ;;
    ;;   _∧_   : Bool → Bool → Bool
    ;;   _ ∧ _ : Bool → Bool → Bool
    ;;
    ;; Both declare the same operator.  Only the actual function
    ;; name receives the declaration face; underscores remain
    ;; shadow-colored argument holes.
    '(monad-infix-signature-matcher
      (1 'monad-toplevel-declaration-face t))

    ;; Equations:
    ;;
    ;;   t ∧ b = b
    ;;   f ∧ _ = f
    ;;
    ;; The declaration matcher resolves the operator from the
    ;; signature index and highlights ∧, not the leading pattern.
    ;; Ordinary prefix function declarations remain supported.
    '(monad-toplevel-declaration-matcher
      (1 'monad-toplevel-declaration-face))

    ;; Standalone `:' (as in `name : Type').  `::' and `:keyword' are
    ;; not matched.  No OVERRIDE flag, so strings and comments keep
    ;; their own faces.
    '("\\(?:^\\|[ \t]\\)\\(:\\)\\(?:[ \t]\\|$\\)"
      (1 'shadow))

    ;; Boolean constructors and literals.
    ;; True, t, #t: success (green).
    ;; False, f, #f: error (red).
    ;; The # prefix inherits shadow.
    ;; Strings and comments retain their faces.
    '("\\_<True\\_>" (0 'monad-true-face))
    '("\\_<False\\_>" (0 'monad-false-face))
    '("\\(#\\)\\(t\\)\\_>"
      (1 'shadow)
      (2 'monad-true-face))
    '("\\(#\\)\\(f\\)\\_>"
      (1 'shadow)
      (2 'monad-false-face))
    '("\\_<t\\_>" (0 'monad-true-face))
    '("\\_<f\\_>" (0 'monad-false-face))
    '("\\_<opaque\\_>" (0 'monad-opaque-face))

    ;; Wisp-style typed value:
    ;;   define [name :: Type] value
    ;; Color NAME exactly like the unbracketed:
    ;;   define name :: Type value
    '("^\\s-*\\(?:define\\|method\\)\\s-+\\[[ \t]*\\(\\(?:\\sw\\|\\s_\\)+\\)[ \t]*::"
      (1 font-lock-function-name-face))

    ;; Wisp-style (Haskell-like) defines — aliases may appear before ::
    ;; Only the canonical (first) name receives the definition face.
    '("^\\s-*\\(?:define\\|method\\)\\s-+\\(\\(?:\\sw\\|\\s_\\)+\\)\\(?:\\s-+[^ \t\n:]+\\)*\\s-+::[^\n]*->"
      (1 font-lock-function-name-face))
    '("^\\s-*\\(?:define\\|method\\)\\s-+\\(\\(?:\\sw\\|\\s_\\)+\\)\\(?:\\s-+[^ \t\n:]+\\)*\\s-+::[^\n]*"
      (1 font-lock-function-name-face))
    '("^\\s-*\\(?:define\\|method\\)\\s-+(\\(\\(?:\\sw\\|\\s_\\)+\\)"
      (1 font-lock-function-name-face))
    '("^\\s-*\\(?:define\\|method\\)\\s-+\\(\\(?:\\sw\\|\\s_\\)+\\)\\s-+->"
      (1 font-lock-function-name-face))

    '("(\\s-*\\(asm\\)\\_>" 1 font-lock-keyword-face)
    '("^[ \t]*\\(asm\\)\\_>" 1 font-lock-keyword-face)
    (cons monad--font-lock-keyword-regexp 'font-lock-keyword-face)
    '("::" . font-lock-builtin-face)
    '(monad-metadata-keyword-matcher
      (0 font-lock-builtin-face t))

    '("^\\s-*:keywords\\_>[ \t]+\\([^;\n]+\\)"
      (1 'monad-metadata-keyword-value-face t))

    '(monad-metadata-link-matcher
      (0 'monad-link-face t))

    '("\\(:doc\\_>\\)[ \t\n]+\\(\"\\(?:[^\"\\]\\|\\\\.\\)*\"\\)"
      (1 font-lock-builtin-face t)
      (2 font-lock-doc-face t))
    '("^\\s-*:\\(?:\\sw\\|\\s_\\)+\\_>[ \t]+\\(\"\\(?:[^\"\\]\\|\\\\.\\)*\"\\)"
      (1 font-lock-doc-face t))
    '(monad-test-string-matcher
      (0 font-lock-doc-face t))
    '(monad-char-literal-matcher . font-lock-string-face)
    ;; Standalone wildcard: _.
    '("\\<_\\>" (0 'monad-underscore-face))

    ;; Mixfix argument holes: _∧_, _∨_, _+_, _∷_.
    ;; Preserve the operator's normal face while rendering
    ;; each underscore exactly like a standalone wildcard.
    '(monad-mixfix-underscore-matcher
      (1 'monad-underscore-face t)
      (2 'monad-underscore-face t))
    '("#\\+\\>" . 'shadow)
    '("\\(#\\+\\)\\(\\sw+\\)"
      (1 'shadow t)
      (2 font-lock-function-name-face t))
    '("#-\\sw+" . 'shadow)
    '("#-+\\>" . 'shadow)
    '("(\\(define\\|method\\)\\s-+(\\(\\(?:\\sw\\|\\s_\\)+\\)"
      (1 font-lock-keyword-face)
      (2 font-lock-function-name-face))
    '("(\\(define\\|method\\)\\s-+\\[?\\(\\(?:\\sw\\|\\s_\\)+\\)"
      (1 font-lock-keyword-face)
      (2 font-lock-variable-name-face))
    '(monad-bang-matcher
      (0 (monad--bang-face) t)))
   (list '(monad-asm-token-matcher
           (0 (monad--asm-token-face) t)))
   ;; Embedded Org source blocks are intentionally opt-in: invoking Org's
   ;; block fontifier on every JIT region is not part of the fast default path.
   (when monad-highlight-org-source-blocks
     (list '(org-fontify-meta-lines-and-blocks)))))

;; Set up docstring detection
(put 'lambda 'monad-doc-string-elt 2)
(put 'define 'monad-doc-string-elt
     (lambda ()
       (forward-comment (point-max))
       (cond
        ((eq (char-after) ?\() 2)
        (t
         (condition-case nil
             (progn
               (forward-sexp 1)
               (forward-comment (point-max))
               (forward-sexp 1)
               (forward-comment (point-max))
               (if (eq (char-after) ?\")
                   3
                 0))
           (error 0))))))

(put 'type 'monad-doc-string-elt
     (lambda ()
       (forward-comment (point-max))
       (condition-case nil
           (progn
             (forward-sexp 1) ; skip name
             (forward-comment (point-max))
             (if (eq (char-after) ?\{)
                 (progn
                   (forward-sexp 1) ; skip { ... }
                   (forward-comment (point-max))
                   (if (eq (char-after) ?\") 3 0))
               (if (eq (char-after) ?\") 2 0)))
         (error 0))))

;;; Eldoc integration
;;
;; - No eldoc when the cursor is immediately after (touching) a symbol.
;;   "After a symbol" means: the char before point is a word/symbol
;;   constituent AND point is NOT preceded by whitespace or an open paren.
;;   In practice: `x|' → silent; `(f |' → show f's signature.
;;
;; - When inside a function call `(fn arg1 arg2 ...)' the current parameter
;;   (zero-based index among the arguments) is highlighted with
;;   font-lock-variable-name-face; all other parameter names use the
;;   default face — matching emacs-lisp-mode behaviour.

(defun monad--point-after-symbol-p ()
  "Return non-nil when point is immediately after a symbol/word token.
Suppresses eldoc for `x|' (cursor at the trailing edge of a token)."
  (and (> (point) (point-min))
       (memq (char-syntax (char-before)) '(?w ?_))))

(defun monad--point-on-argument-symbol-p ()
  "Return non-nil when point is anywhere ON a symbol in argument position.
Covers single-char tokens, start-of-token, and interior-of-token.
Uses the nearest enclosing PAREN (not bracket) to find the call head."
  (when-let* ((sym (symbol-at-point)))
    (let* ((sym-start (save-excursion
                        (skip-syntax-backward "w_") (point)))
           ;; Walk up paren levels until we find a `(' (not `[')
           (fn-end (save-excursion
                     (condition-case nil
                         (progn
                           (let ((found nil))
                             (while (not found)
                               (up-list -1)
                               (when (eq (char-after) ?\()
                                 (setq found t)))
                             (forward-char 1)
                             (skip-chars-forward "
")
                             (skip-syntax-forward "w_")
                             (point)))
                       (error nil)))))
      (and fn-end (> sym-start fn-end)))))

(defun monad--point-in-define-annotation-p ()
  "Return non-nil when point is inside a typed `define' annotation bracket.
Matches `(define [name :: Type] value)' -- point is anywhere inside [...].
Returns non-nil when the condition holds, nil otherwise."
  (save-excursion
    (condition-case nil
        (progn
          (up-list -1)                        ; go up into enclosing [...]
          (when (eq (char-after) ?\[)
            (up-list -1)                      ; go up into enclosing (define ...)
            (when (eq (char-after) ?\()
              (forward-char 1)
              (skip-chars-forward "
")
              (when (looking-at "define\_>")
                t))))                         ; confirmed: inside (define [...])
      (error nil))))

(defun monad--point-is-function-name-in-call-p ()
  "Return non-nil when point is ON the function-name token of a call form.
Example: in `(multo x y)', if point is anywhere inside `multo', returns t.
Requires the enclosing delimiter to be `(' -- bracket-enclosed symbols like
`i' in `[i :: Int]' are NOT considered function names."
  (save-excursion
    (condition-case nil
        (let ((orig-start
               (progn (skip-syntax-forward "w_")
                      (skip-syntax-backward "w_")
                      (point))))
          (up-list -1)
          ;; Must be a paren, not a bracket -- [i :: Int] is not a call form.
          (when (eq (char-after) ?\()
            (forward-char 1)
            (skip-chars-forward "
")
            (= (point) orig-start)))
      (error nil))))

(defun monad--depth-face (depth)
  "Return the rainbow-delimiters face for DEPTH."
  (intern (format "rainbow-delimiters-depth-%d-face"
                  (max 1 (min 9 (1+ depth))))))

(defun monad--propertize-signature (sig)
  "Return SIG as a propertized string with syntax colours."
  (let ((s (copy-sequence sig))
        (depth 0))
    ;; Delimiters first
    (dotimes (i (length s))
      (let ((ch (aref s i)))
        (cond
         ((memq ch '(?\( ?\[))
          (setq depth (1+ depth))
          (add-face-text-property i (1+ i) (monad--depth-face depth) t s))
         ((memq ch '(?\) ?\]))
          (add-face-text-property i (1+ i) (monad--depth-face depth) t s)
          (setq depth (max 0 (1- depth)))))))
    ;; :: operator
    (let ((i 0))
      (while (string-match "::" s i)
        (add-face-text-property (match-beginning 0) (match-end 0)
                                'font-lock-builtin-face t s)
        (setq i (match-end 0))))

    ;; Type arrows
    (let ((i 0))
      (while (string-match "->" s i)
        (add-face-text-property (match-beginning 0) (match-end 0)
                                'monad-type-arrow-face t s)
        (setq i (match-end 0))))

    ;; Function name
    (when (string-match "^(\\([A-Za-z_][A-Za-z0-9_'!?$%&*/+<=>.^~-]*\\)" s)
      (add-face-text-property (match-beginning 1) (match-end 1)
                              'font-lock-function-name-face t s))
    ;; Variable name at top-level "[name :: ..." (typed variable, not a param list)
    ;; Only apply when the signature is NOT a function header (no leading `(')
    (when (and (> (length s) 0) (not (eq (aref s 0) ?\())
               (string-match "^\\[\\([A-Za-z_][A-Za-z0-9_'!?$%&*/+<=>.^~-]*\\)[ \t]*::" s))
      (add-face-text-property (match-beginning 1) (match-end 1)
                              'font-lock-variable-name-face t s))
    ;; Parameter names inside [...] are intentionally NOT colored here.
    ;; monad--propertize-signature-with-active-param handles them with
    ;; per-slot highlighting (active = variable-name-face, others = default).
    ;; String literals
    (let ((i 0) (len (length s)))
      (while (< i len)
        (if (eq (aref s i) ?\")
            (let ((start i))
              (setq i (1+ i))
              (while (and (< i len)
                          (not (and (eq (aref s i) ?\")
                                    (not (eq (aref s (1- i)) ?\\)))))
                (setq i (1+ i)))
              (when (< i len) (setq i (1+ i)))
              (add-face-text-property start i 'font-lock-string-face t s))
          (setq i (1+ i)))))
    ;; Character literals
    (let ((i 0))
      (while (string-match "'\\(.\\)'" s i)
        (add-face-text-property (match-beginning 0) (match-end 0)
                                'font-lock-string-face t s)
        (setq i (match-end 0))))
    s))

;;;; Parameter extraction

(defun monad--parse-param-names (header-str)
  "Parse parameter names from a function HEADER-STR.
Example: \"(fn [x :: T] -> [y :: T] -> R)\".
Returns a list of parameter name strings in order."
  (let (params (i 0))
    (while (string-match "\\[\\([a-z_][A-Za-z0-9_']*\\)[ \t]*::" header-str i)
      (push (match-string-no-properties 1 header-str) params)
      (setq i (match-end 0)))
    (nreverse params)))

(defun monad--current-arg-index ()
  "Return the zero-based index of the argument position at point.
Returns nil when point is not inside a function application form.
The index is the number of complete sexps between the function position
and point (i.e. 0 means we haven't typed any argument yet, 1 means we
are past the first argument, etc.)."
  (save-excursion
    (condition-case nil
        (let ((orig (point)))
          (up-list -1)
          (forward-char 1)
          (skip-chars-forward " \t\n")
          ;; Skip the function name; if it fails, signal so outer handler returns nil
          (condition-case nil
              (forward-sexp 1)
            (error (error "Skip-fn-failed")))
          ;; Count argument sexps between function name and orig
          (catch 'monad--arg-done
            (let ((idx 0))
              (while (and (< (point) orig) (not (eobp)))
                (skip-chars-forward " \t\n")
                (when (>= (point) orig)
                  (throw 'monad--arg-done idx))
                (condition-case nil
                    (progn
                      (forward-sexp 1)
                      (when (<= (point) orig)
                        (setq idx (1+ idx))))
                  (error (throw 'monad--arg-done idx))))
              idx)))
      (error nil))))

;;;; Propertize signature with active-parameter highlighting

(defun monad--propertize-signature-with-active-param (sig active-idx)
  "Return SIG propertized with ACTIVE-IDX parameter highlighted.
ACTIVE-IDX is zero-based.  Pass -1 to put ALL param names in default face
\(used when hovering the function name — no slot is being filled)."
  (let ((s (monad--propertize-signature sig))
        (param-spans '())
        (i 0))
    (while (string-match "\\[\\([a-z_][A-Za-z0-9_']*\\)[ \t]*::" sig i)
      (push (cons (match-beginning 1) (match-end 1)) param-spans)
      (setq i (match-end 0)))
    (setq param-spans (nreverse param-spans))
    (cl-loop for span in param-spans
             for param-idx from 0
             do (let ((b (car span))
                      (e (cdr span)))
                  (if (and (>= active-idx 0) (= param-idx active-idx))
                      (add-face-text-property b e 'font-lock-variable-name-face nil s)
                    (add-face-text-property b e 'default nil s))))
    s))

;;;; Context detection: are we in a function call?

(defun monad--enclosing-call-function-name ()
  "Return the name of the function being called in the enclosing sexp, or nil.
Returns nil when point is at the function-name position itself (i.e. arg-idx=0
would mean we haven't started arguments yet and we ARE the function name).
Only returns a name when we are inside the argument list of a call."
  (save-excursion
    (condition-case nil
        (progn
          (up-list -1)
          (forward-char 1)
          (skip-chars-forward " \t\n")
          ;; Read what's at the function position
          (when (looking-at "\\(?:\\sw\\|\\s_\\)+")
            (let ((fn-name (match-string-no-properties 0)))
              ;; Make sure point (before up-list) was PAST the function name
              ;; i.e. we are in the argument portion of the form, not on the fn itself
              fn-name)))
      (error nil))))

;;;; Main eldoc function

(defun monad--extract-function-header (name)
  "Return the header sexp string for function NAME, or nil."
  (or
   (monad--haskell-define-signature name)
   (save-excursion
     (goto-char (point-min))
     (let ((rx (concat "^(define[ \t\n]+(\\("
                       (regexp-quote name)
                       "\\)\\b")))
       (when (re-search-forward rx nil t)
         (goto-char (match-beginning 0))
         (condition-case nil
             (progn
               (down-list 1)
               (forward-sexp 1)
               (skip-chars-forward " \t\n")
               (let ((hdr-start (point)))
                 (forward-sexp 1)
                 (buffer-substring-no-properties hdr-start (point))))
           (error nil)))))))

(defun monad--extract-variable-info (name)
  "Return eldoc string for a variable NAME, or nil."
  (save-excursion
    (goto-char (point-min))
    (let ((typed-rx (concat "^(define[ \t\n]+\\(\\["
                            (regexp-quote name)
                            "[ \t]*::[^]\n]+\\]\\)")))
      (if (re-search-forward typed-rx nil t)
          (let ((annotation (match-string-no-properties 1)))
            (skip-chars-forward " \t\n")
            (condition-case nil
                (let ((val-start (point)))
                  (forward-sexp 1)
                  (concat annotation " "
                          (string-trim
                           (buffer-substring-no-properties val-start (point)))))
              (error nil)))
        (goto-char (point-min))
        (let ((plain-rx (concat "^(define[ \t\n]+"
                                (regexp-quote name)
                                "\\b")))
          (when (re-search-forward plain-rx nil t)
            (unless (string-match-p "(define[ \t\n]+(" (match-string 0))
              (skip-chars-forward " \t\n")
              (condition-case nil
                  (let ((val-start (point)))
                    (forward-sexp 1)
                    (string-trim
                     (buffer-substring-no-properties val-start (point))))
                (error nil)))))))))

(defun monad--extract-enclosing-param-type (name)
  "Return \"[NAME :: Type]\" when NAME is a typed enclosing parameter.
Only parenthesized definitions can contain this legacy parameter-header form.
Walk outward through actual enclosing lists instead of using generic
`beginning-of-defun', which is inappropriate for bare Wisp definitions."
  (save-excursion
    (catch 'found
      (let ((walking t))
        (while walking
          ;; Keep the outward-walk cursor independent from header inspection.
          ;; Cycle 3 searched the header in-place; a miss left point inside that
          ;; header, so the next `up-list' returned to the same definition and
          ;; could loop forever.
          (setq walking
                (condition-case nil
                    (progn
                      (up-list -1)
                      t)
                  (scan-error nil)
                  (error nil)))
          (when (and walking
                     (looking-at "(define[ \t\n]*("))
            (save-excursion
              (condition-case nil
                  (progn
                    (down-list 1)
                    (forward-sexp 1)
                    (skip-chars-forward " \t\n")
                    (when (eq (char-after) ?\()
                      (let ((header-start (point)))
                        (forward-sexp 1)
                        (let ((header-end (point))
                              (pattern
                               (concat "\\["
                                       (regexp-quote name)
                                       "[ \t]*::[^]\n]+\\]")))
                          ;; Search the real buffer directly without disturbing
                          ;; the cursor used by the enclosing-list walk.
                          (goto-char (1+ header-start))
                          (when (re-search-forward
                                 pattern (1- header-end) t)
                            (throw 'found
                                   (match-string-no-properties 0)))))))
                (scan-error nil)
                (error nil)))))
        nil))))

(defun monad--eldoc-from-module-file (file bare-name)
  "Return an eldoc string for BARE-NAME found in FILE, or nil."
  (when (and file (file-readable-p file))
    (with-current-buffer (find-file-noselect file)
      (or (monad--extract-function-header bare-name)
          (monad--extract-variable-info   bare-name)))))

(defun monad--eldoc-from-imports (name)
  "Return a raw eldoc string for NAME found in any imported module."
  (let* ((imports (monad--parse-imports))
         (qualified-p (string-match "^\\([A-Z][^.]*\\)\\.\\(.+\\)$" name))
         (mod-name    (and qualified-p (match-string 1 name)))
         (bare        (if qualified-p (match-string 2 name) name))
         result)
    (if qualified-p
        (let ((file (monad--module-file mod-name)))
          (setq result (monad--eldoc-from-module-file file bare)))
      (cl-dolist (entry imports)
        (let* ((plist     (cdr entry))
               (qualified (plist-get plist :qualified))
               (file      (plist-get plist :file)))
          (unless qualified
            (when-let* ((doc (monad--eldoc-from-module-file file bare)))
              (setq result doc)
              (cl-return))))))
    result))

(defun monad--hover-doc (name)
  "Return a propertized Eldoc string for identifier NAME.
Monad language keywords never participate in definition or import lookup."
  (unless (monad--keyword-p name)
    (or
     (when-let* ((ann (monad--extract-enclosing-param-type name)))
       (monad--propertize-signature ann))
     (when-let* ((hdr (monad--extract-function-header name)))
       (monad--propertize-signature hdr))
     (when-let* ((info (monad--extract-variable-info name)))
       (monad--propertize-signature info))
     (when-let* ((info (monad--eldoc-from-imports name)))
       (monad--propertize-signature info)))))

(defun monad--call-signature (fn-name arg-idx)
  "Return a propertized signature for FN-NAME with ARG-IDX highlighted.
When ARG-IDX is -1 no parameter is highlighted (all use default face)."
  (let ((hdr (or (monad--extract-function-header fn-name)
                 (monad--eldoc-from-imports fn-name))))
    (when hdr
      (monad--propertize-signature-with-active-param hdr arg-idx))))

(defun monad--eldoc-get-doc-uncached ()
  "Return a propertized eldoc string for the current context, or nil.

Language keywords are rejected immediately: they have no value/function
signature and must never trigger definition or import lookup.

Priority rules:
  1. Trailing edge of a symbol and NOT on an argument symbol => nil (silent).
  2. Point ON the function-name token of a call => signature, all params dimmed.
  3. Point ON an argument symbol => hover: show that symbol type/value.
  4. Point in a gap inside a call => signature with current param highlighted.
  5. Fallback: hover over any non-keyword symbol at point."
  (let* ((sym      (symbol-at-point))
         (sym-name (and sym (symbol-name sym))))
    (cond
     ;; Keywords are syntax, not identifiers.  Bail out before any structural
     ;; parsing, definition scan, or import lookup.
     ((monad--keyword-p sym-name)
      nil)
     ;; Rule 1: trailing edge, not sitting on an argument token -> silent,
     ;; UNLESS we are not inside any call at all (top-level hover is always ok).
     ((and (monad--point-after-symbol-p)
           (not (monad--point-on-argument-symbol-p))
           (not (monad--point-is-function-name-in-call-p))
           ;; Still show hover when there is no enclosing call context at all
           ;; (e.g. hovering `i' at the end of `(define [i :: Int] 20)').
           (monad--current-arg-index))
      nil)

     ;; Rule 2: cursor ON the function-name token -> show signature, all params dimmed.
     ((monad--point-is-function-name-in-call-p)
      (when sym-name
        (monad--call-signature sym-name -1)))

     ;; Rule 2.5: cursor inside a `(define [name :: Type] ...)' annotation bracket.
     ;; Show the variable's own type+value via hover, not a call signature.
     ((monad--point-in-define-annotation-p)
      (when sym-name
        (monad--hover-doc sym-name)))

     ;; Rule 3: cursor ON a written argument symbol -> hover for that symbol.
     ((monad--point-on-argument-symbol-p)
      (when sym-name
        (or (monad--hover-doc sym-name)
            ;; Symbol has no definition info; fall back to call signature.
            (let ((arg-idx (monad--current-arg-index))
                  (fn-name (monad--enclosing-call-function-name)))
              (when (and fn-name arg-idx)
                (monad--call-signature fn-name arg-idx))))))

     ;; Rule 4: gap inside a call -> highlighted parameter signature.
     (t
      (let* ((arg-idx (monad--current-arg-index))
             (fn-name (when arg-idx (monad--enclosing-call-function-name))))
        (or
         (when (and fn-name arg-idx)
           (monad--call-signature fn-name arg-idx))
         ;; Rule 5: outside any call form, generic hover.
         (when sym-name
           (monad--hover-doc sym-name))))))))

(defvar-local monad--eldoc-cache-valid-p nil
  "Non-nil when the one-entry Eldoc cache is valid.")

(defvar-local monad--eldoc-cache-tick -1
  "Buffer modification tick associated with the cached Eldoc value.")

(defvar-local monad--eldoc-cache-point -1
  "Point associated with the cached Eldoc value.")

(defvar-local monad--eldoc-cache-value nil
  "Cached result of `monad--eldoc-get-doc-uncached'.")

(defun monad--eldoc-get-doc ()
  "Return Eldoc documentation for point, reusing an unchanged-point result.
The cache key is the buffer modification tick plus point.  Eldoc timers often
ask for the same documentation repeatedly; keeping this cache allocation-free
on a hit avoids re-running structural scans while the user is idle."
  (let ((tick (buffer-chars-modified-tick))
        (pos (point)))
    (if (and monad--eldoc-cache-valid-p
             (= tick monad--eldoc-cache-tick)
             (= pos monad--eldoc-cache-point))
        monad--eldoc-cache-value
      (setq monad--eldoc-cache-valid-p t
            monad--eldoc-cache-tick tick
            monad--eldoc-cache-point pos
            monad--eldoc-cache-value (monad--eldoc-get-doc-uncached)))))

(defun monad-eldoc-function (callback &rest _ignored)
  "Call CALLBACK with the eldoc documentation string for the current context."
  (when-let* ((doc (monad--eldoc-get-doc)))
    (funcall callback doc)
    t))

(declare-function flycheck-select-checker "flycheck" (checker))
(defvar flycheck-checkers)

(defun monad--flycheck-register-checker ()
  "Register the Monad checker after Flycheck has been loaded."
  ;; `flycheck-define-checker' is an optional-package macro.  Keep its form
  ;; out of byte compilation so clean `emacs -Q' builds need no Flycheck.
  (unless (memq 'monad flycheck-checkers)
    (eval
     '(flycheck-define-checker monad
        "A Monad syntax/type checker using the monad compiler."
        :command ("monad" source "-o" "/dev/null")
        :error-patterns
        ((error line-start (file-name) ":" line ":" column ": error: "
                (message) line-end)
         (warning line-start (file-name) ":" line ":" column ": warning: "
                  (message) line-end)
         (info line-start (file-name) ":" line ":" column ": note: "
               (message) line-end))
        :modes monad-mode))
    (add-to-list 'flycheck-checkers 'monad)))

(defun monad-mode-variables ()
  "Set up variables for Monad mode."
  (set-syntax-table monad-mode-syntax-table)

  ;; Monad owns TODO and color-literal highlighting.  Disable competing
  ;; external minor modes immediately, then repeat after global major-mode
  ;; hooks so their global variants cannot turn themselves back on.
  (monad--disable-hl-todo)
  (monad--disable-rainbow-mode)

  (add-hook 'after-change-major-mode-hook
            #'monad--disable-hl-todo
            t t)

  (add-hook 'after-change-major-mode-hook
            #'monad--disable-rainbow-mode
            t t)

  (cond
   ((fboundp 'flycheck-mode)
     (flycheck-mode 1)
     (monad--flycheck-register-checker)
     (flycheck-select-checker 'monad))
   ((fboundp 'flymake-mode)
     (monad--setup-flymake)
     (flymake-mode 1)))
  (when monad-enable-default-abbrevs
    (require 'monad-abbrevs)
    (monad-abbrevs-install))
  (setq local-abbrev-table monad-mode-abbrev-table)
  (setq-local paragraph-start (concat "$\\|" page-delimiter))
  (setq-local paragraph-separate paragraph-start)
  (setq-local paragraph-ignore-fill-prefix t)
  (setq-local fill-paragraph-function 'lisp-fill-paragraph)
  (setq-local adaptive-fill-mode nil)
  (setq-local indent-line-function 'monad-indent-line)
  (setq-local parse-sexp-ignore-comments t)
  (setq-local outline-regexp ";;; \\|(....")
  (setq-local add-log-current-defun-function #'lisp-current-defun-name)
  (setq-local comment-start ";")
  (setq-local comment-add 1)
  (setq-local comment-start-skip ";+[ \t]*")
  (setq-local comment-use-syntax t)
  (setq-local comment-column 40)
  (setq-local lisp-indent-function 'scheme-indent-function)
  (setq-local imenu-case-fold-search t)
  (setq-local imenu-create-index-function #'monad--imenu-build-index)
  (setq-local imenu-syntax-alist '(("+-*/.<>=?!$%_&~^:" . "w")))
  (setq-local completion-extra-properties
              (list :annotation-function #'monad-imenu-annotate))

  (cond
   ((boundp 'marginalia-annotator-registry)
    (add-to-list 'marginalia-annotator-registry
                 '(imenu monad-imenu-annotate builtin none)))
   ((boundp 'marginalia-annotators)
    (add-to-list 'marginalia-annotators
                 '(imenu monad-imenu-annotate builtin none))))

  (add-hook 'after-change-functions
            (lambda (&rest _) (monad--invalidate-docstring-cache))
            nil t)
  (add-hook 'after-change-functions #'monad--commentary-cache-after-change nil t)
  (monad--font-lock-initialize-features)
  (add-hook 'after-change-functions #'monad--font-lock-features-after-change nil t)
  (add-hook 'after-change-functions #'monad--guard-rail-after-change nil t)
  (setq-local syntax-propertize-function #'monad-syntax-propertize)
  (setq-local font-lock-extend-region-functions
              (list #'monad-font-lock-extend-region
                    #'font-lock-extend-region-wholelines
                    #'font-lock-extend-region-multiline))
  (setq font-lock-defaults
        '((monad-font-lock-keywords)
          nil t (("+-*/.<>=!?$%_&~^:" . "w") (?#. "w 14"))
          beginning-of-defun
          (font-lock-mark-block-function . mark-defun)
          (font-lock-syntactic-face-function
           . monad-syntactic-face-function)))

  ;; Avoid an extra JIT pass in the default configuration.  The alias
  ;; transformer is purely cosmetic and is registered only when requested.
  (when monad-hide-leading-ascii-alias
    (jit-lock-register #'monad--jit-fontify-visual-secondary-aliases))

  (add-hook
   'change-major-mode-hook
   (lambda ()
     (jit-lock-unregister
      #'monad--jit-fontify-visual-secondary-aliases))
   nil t)

  (setq-local lisp-doc-string-elt-property 'monad-doc-string-elt)
  (local-set-key (kbd "M-;") #'monad-comment-dwim)
  (local-set-key (kbd "C-o") #'monad-open-line)
  (when (fboundp 'evil-local-set-key)
    (evil-local-set-key 'insert (kbd "C-o") #'monad-open-line)
    (evil-local-set-key 'insert (kbd "h") #'monad-paren-h)
    (evil-local-set-key 'insert (kbd "j") #'monad-guard-j)
    (evil-local-set-key 'insert (kbd "k") #'monad-guard-k)
    (evil-local-set-key 'insert (kbd "l") #'monad-paren-l)
    (evil-local-set-key 'insert (kbd "s") #'monad-paren-s))
  (add-hook 'xref-backend-functions #'monad-xref-backend nil t)
  (add-hook 'completion-at-point-functions #'monad-completion-at-point nil t)
  (add-hook 'post-self-insert-hook #'monad-post-self-insert nil t)
  (add-hook 'electric-pair-mode-hook #'monad--setup-electric-pair nil t)
  (monad--setup-electric-pair)
  (when (and monad-enable-rainbow-delimiters
             (require 'rainbow-delimiters nil t))
    (rainbow-delimiters-mode 1))
  (when (and monad-enable-porg
             (require 'porg nil t))
    (porg-mode 1))
  (when monad-highlight-org-source-blocks
    (require 'org))
  (eldoc-mode 1)
  (setq-local eldoc-documentation-functions '(monad-eldoc-function))
  (setq-local eldoc-documentation-strategy #'eldoc-documentation-default))

(defun monad-xref-go-back ()
  "Go back with xref, keeping the REPL in its own window."
  (interactive)
  (let* ((repl-buf    (and (boundp 'monad-repl-buffer-name)
                           (get-buffer monad-repl-buffer-name)))
         (history     (funcall xref-history-storage))
         (top-marker  (car (car history)))
         (top-buf     (and (markerp top-marker) (marker-buffer top-marker)))
         (origin-win  (selected-window)))
    (cond
     ;; History points back to the REPL
     ((and repl-buf top-buf (eq top-buf repl-buf))
      ;; Don't call xref-go-back, handle the pop ourselves
      (let* ((marker (pop (car (funcall xref-history-storage))))
             (win    (or (get-buffer-window repl-buf)
                         (let ((w (split-window-sensibly origin-win)))
                           (or w (split-window origin-win nil 'below))))))
        (select-window win)
        (switch-to-buffer repl-buf)
        (goto-char (marker-position marker))
        (run-hooks 'xref-after-return-hook)))
     ;; Normal xref go back
     (t
      (xref-go-back)))))

;;; Module system

(defun monad--current-file-dir ()
  "Return the directory of the current buffer's file, or nil."
  (when buffer-file-name
    (file-name-directory buffer-file-name)))

(defcustom monad-core-lib-path "/usr/local/lib/monad"
  "Path to the installed Monad core library."
  :type 'string
  :group 'monad)

(defun monad--module-file (module-name)
  "Return the path to MODULE-NAME's .mon file, or nil if not found.
Searches the current buffer's directory first, then the installed core
library at `monad-core-lib-path' (including any subdirectories such as
`prelude').  A candidate file matches when its dot-separated trailing
path components (relative to the search root, extension stripped)
equal MODULE-NAME's dot-separated components — so `Text.Parser' matches
`Text/Parser.mon' and `Data.Nat' matches `prelude/Data/Nat.mon'."
  (let ((filename (concat module-name ".mon"))
        (mn-parts (split-string module-name "\\.")))
    (or
     ;; 1. Sibling of current file
     (when-let* ((dir (monad--current-file-dir)))
       (let ((f (expand-file-name filename dir)))
         (when (file-readable-p f) f)))
     ;; 2. Core library — search recursively, matching trailing path components
     (when (file-directory-p monad-core-lib-path)
       (let (found)
         (dolist (f (directory-files-recursively monad-core-lib-path "\\.mon$"))
           (unless found
             (let* ((rel (file-relative-name f monad-core-lib-path))
                    (rel-noext (if (string-suffix-p ".mon" rel)
                                   (substring rel 0 (- (length rel) 4))
                                 rel))
                    (fp-parts (split-string rel-noext "/")))
               (when (and (>= (length fp-parts) (length mn-parts))
                          (equal (last fp-parts (length mn-parts)) mn-parts))
                 (setq found f)))))
         found)))))

(defun monad--parse-exports (file)
  "Return the list of exported symbol names from FILE.
Each symbol is propertized with the correct `company-kind': `function' or
`variable', determined by inspecting the actual definitions in FILE."
  (when (and file (file-readable-p file))
    (with-temp-buffer
      (insert-file-contents file)
      (goto-char (point-min))
      (if (re-search-forward
           "^\\(?:([ \t]*\\)?module\\s-+\\(?:\\sw\\|\\s_\\)+\\s-+\\[\\([^]]*\\)\\]" nil t)
          (let* ((export-names (split-string (match-string-no-properties 1)
                                             "[ \t\n]+" t))
                 ;; Build a kind-lookup table from the actual definitions in this file.
                 (defines (monad--collect-defines))
                 (kind-table (make-hash-table :test #'equal)))
            (dolist (d defines)
              (puthash d (get-text-property 0 'company-kind d) kind-table))
            (mapcar (lambda (s)
                      (propertize s 'company-kind
                                  (or (gethash s kind-table) 'function)))
                    export-names))
        ;; No explicit export list -- return all defines with their real kinds.
        (monad--collect-defines)))))

(defun monad--collect-defines ()
  "Collect all top-level define names in the current buffer."
  (let (names)
    (save-excursion
      (goto-char (point-min))
      (while (re-search-forward (monad--define-name-regexp) nil t)
        (let* ((name-start (match-beginning 1))
               (name      (match-string-no-properties 1))
               (kind      (if (or (eq (char-before name-start) ?\()
                                   (save-excursion
                                     (goto-char (match-beginning 0))
                                     (looking-at
                                      (concat "^define\\s-+"
                                              (regexp-quote name)
                                              "\\_>\\s-+::"))))
                              'function
                            'variable)))
          (when name
            (push (propertize name 'company-kind kind) names)))))
    (nreverse names)))

(defun monad--parse-imports ()
  "Return an alist of imported modules in the current buffer."
  (let (imports)
    (save-excursion
      (goto-char (point-min))
      (while (re-search-forward
              "^(import\\s-+\\(qualified\\s-+\\)?\\(\\(?:\\sw\\|\\s_\\)+\\)\\(.*\\))"
              nil t)
        (let* ((qualified  (match-string-no-properties 1))
               (modname    (match-string-no-properties 2))
               (rest       (string-trim (match-string-no-properties 3)))
               (alias      (when (string-match ":as\\s-+\\(\\(?:\\sw\\|\\s_\\)+\\)" rest)
                             (match-string-no-properties 1 rest)))
               (hiding     (when (string-match "hiding\\s-+\\[\\([^]]*\\)\\]" rest)
                             (split-string (match-string-no-properties 1 rest)
                                           "[ \t\n]+" t)))
               (only       (when (and (not hiding)
                                      (string-match "\\[\\([^]]*\\)\\]" rest))
                             (split-string (match-string-no-properties 1 rest)
                                           "[ \t\n]+" t)))
               (file       (monad--module-file modname)))
          (push (list modname
                      :qualified (if qualified t nil)
                      :alias     alias
                      :hiding    hiding
                      :only      only
                      :file      file)
                imports))))
    (nreverse imports)))

(defun monad--import-completions (imports)
  "Return completion candidates derived from IMPORTS."
  (let (candidates)
    (dolist (entry imports)
      (let* ((modname   (car entry))
             (plist     (cdr entry))
             (qualified (plist-get plist :qualified))
             (alias     (plist-get plist :alias))
             (hiding    (plist-get plist :hiding))
             (only      (plist-get plist :only))
             (file      (plist-get plist :file))
             (exports   (monad--parse-exports file))
             (symbols   (cond
                         (hiding (cl-remove-if (lambda (s) (member s hiding)) exports))
                         (only   (cl-remove-if-not (lambda (s) (member s only)) exports))
                         (t      exports)))
             (prefix    (or alias modname)))
        (unless qualified
          (dolist (sym symbols)
            (push sym candidates)))
        (dolist (sym symbols)
          (let ((kind (get-text-property 0 'company-kind sym)))
            (push (propertize (concat prefix "." sym) 'company-kind kind)
                  candidates)))))
    (nreverse candidates)))

(defun monad--asm-first-token-p (start)
  "Return t if START is an asm instruction position.
Recognize both ordinary asm body lines and the first instruction
following an inline `asm' keyword."
  (save-excursion
    (goto-char start)
    (skip-chars-backward " \t")
    (or
     (bolp)
     (looking-back "\\_<asm\\_>" (line-beginning-position)))))

(defun monad--asm-operand-candidates ()
  "Completion candidates for asm operand positions."
  (delete-dups
   (append
    (mapcar (lambda (r) (propertize r 'company-kind 'variable))
            monad-asm-registers)
    (monad--collect-defines))))

(defun monad--asm-candidates ()
  "Return asm completion candidates."
  (delete-dups
   (append
    (mapcar (lambda (i) (propertize i 'company-kind 'monad-asm))
            monad-asm-instructions)
    (mapcar (lambda (r) (propertize r 'company-kind 'variable))
            monad-asm-registers)
    (monad--collect-defines))))

(defun monad--keyword-candidates ()
  "Return monad keywords as propertized candidates."
  (mapcar (lambda (kw) (propertize kw 'company-kind 'keyword))
          monad-keywords))

(defun monad--all-completions ()
  "Return all Monad completion candidates."
  (delete-dups
   (append (monad--keyword-candidates)
           (monad--collect-defines)
           (monad--import-completions (monad--parse-imports)))))

;;;; Completion-at-point

(defun monad--kind-function (candidates)
  "Return a `company-kind' function over CANDIDATES."
  (let ((table (make-hash-table :test #'equal)))
    (dolist (c candidates)
      (puthash c (get-text-property 0 'company-kind c) table))
    (lambda (cand) (gethash cand table))))

(when (boundp 'nerd-icons-corfu-mapping)
  (add-to-list 'nerd-icons-corfu-mapping
               '(monad-asm :fn (lambda (_cand)
                                 (concat (nerd-icons-sucicon "nf-seti-asm") " "))
                           :face font-lock-keyword-face)))

(defun monad-completion-at-point ()
  "Completion-at-point for Monad mode."
  (let ((ppss (syntax-ppss)))
    (unless (or (nth 3 ppss)
                (nth 4 ppss))
      (let* ((end   (point))
             (start (save-excursion
                      (skip-syntax-backward "w_%")
                      (when (and (> (point) (point-min))
                                 (eq (char-before) ?.))
                        (skip-syntax-backward "w_"))
                      (point)))
             (in-asm (monad-in-asm-form-p start))
             (candidates
              (cond
               ((and in-asm (monad--asm-first-token-p start))
                (mapcar (lambda (i) (propertize i 'company-kind 'monad-asm))
                        monad-asm-instructions))
               (in-asm
                (monad--asm-operand-candidates))
               (t
                (monad--all-completions))))
             (kind-fn (monad--kind-function candidates)))
        (list start end
              (completion-table-dynamic (lambda (_) candidates))
              :exclusive    'no
              :company-kind kind-fn
              :annotation-function
              (lambda (cand)
                (pcase (funcall kind-fn cand)
                  ('function
                   (if-let* ((hdr (monad--extract-function-header cand)))
                       (concat " " hdr)
                     " <function>"))
                  ('variable
                   (if-let* ((info (monad--extract-variable-info cand)))
                       (concat " " info)
                     " <variable>"))
                  ('monad-asm " <asm>")
                  ('keyword   " <keyword>")
                  (_          ""))))))))

;;; Xref backend

(defun monad-xref-backend ()
  "Monad backend for xref."
  'monad)

(cl-defmethod xref-backend-identifier-at-point ((_backend (eql monad)))
  "Return the identifier at point."
  (let* ((sym (symbol-at-point))
         (name (and sym (symbol-name sym))))
    (when name
      (save-excursion
        (let ((end (point)))
          (skip-syntax-backward "w_")
          (when (and (> (point) (point-min))
                     (eq (char-before) ?.))
            (backward-char 1)
            (skip-syntax-backward "w_")
            (setq name (buffer-substring-no-properties (point) end)))))
      name)))

(defun monad--find-data-constructor-locations (buf symbol)
  "Return xref locations where SYMBOL is a data constructor in BUF.
Scans each `data Name = ...' block for `= Ctor ...' and `| Ctor ...'
lines and matches SYMBOL against the constructor name on each line."
  (let (locs)
    (with-current-buffer buf
      (save-excursion
        (goto-char (point-min))
        (while (re-search-forward "^\\(?:([ \t]*\\)?data\\s-+\\(?:\\sw\\|\\s_\\)+\\_>" nil t)
          (forward-line 1)
          (let (done)
            (while (and (not done) (not (eobp)))
              (cond
               ((looking-at "^[ \t]*\\(?:=\\||\\)[ \t]*\\([A-Za-z_][A-Za-z0-9_']*\\)\\_>")
                (when (string= (match-string-no-properties 1) symbol)
                  (push (xref-make symbol
                                   (xref-make-buffer-location buf (match-beginning 1)))
                        locs))
                (forward-line 1))
               (t (setq done t))))))))
    locs))

(defun monad--find-all-defines (buf symbol)
  "Return a list of all xref locations where SYMBOL is defined in BUF."
  (let (locs)
    (with-current-buffer buf
      (dolist (rx (monad--definition-name-regexps symbol))
        (save-excursion
          (goto-char (point-min))
          (while (re-search-forward rx nil t)
            (push (xref-make symbol
                             (xref-make-buffer-location buf (match-beginning 1)))
                  locs))))
      (setq locs (append locs (monad--find-data-constructor-locations buf symbol))))
    (sort locs (lambda (a b)
                 (< (marker-position
                     (xref-location-marker (xref-item-location a)))
                    (marker-position
                     (xref-location-marker (xref-item-location b))))))))

(defun monad--find-define-pos (buf symbol)
  "Return the first xref location for SYMBOL's definition in BUF, or nil."
  (car (monad--find-all-defines buf symbol)))

(defun monad--find-parameters (symbol)
  "Search for SYMBOL as a typed parameter in the enclosing define."
  (save-excursion
    (condition-case nil
        (progn
          (beginning-of-defun)
          (when (looking-at "(define[ \t\n]*(")
            (down-list 1)
            (forward-sexp 1)
            (skip-chars-forward " \t\n")
            (when (eq (char-after) ?\()
              (let* ((hdr-open  (point))
                     (hdr-open1 (1+ hdr-open))
                     (_dummy    (forward-sexp 1))
                     (hdr-close (1- (point)))
                     (hdr-str   (buffer-substring-no-properties
                                 hdr-open1 hdr-close))
                     (pat       (concat "\\[" (regexp-quote symbol)
                                        "[ \t]*::"))
                     result)
                (with-temp-buffer
                  (insert hdr-str)
                  (goto-char (point-min))
                  (when (re-search-forward pat nil t)
                    (setq result (+ hdr-open1 (match-beginning 0)))))
                (when result
                  (xref-make (concat symbol " (parameter)")
                             (xref-make-buffer-location
                              (current-buffer) result)))))))
      (error nil))))

(defun monad--find-in-file (file symbol)
  "Search FILE for all definitions of SYMBOL."
  (when (and file (file-readable-p file))
    (with-current-buffer (find-file-noselect file)
      (let ((bare (if (string-match "\\." symbol)
                      (replace-regexp-in-string "^[^.]+\\." "" symbol)
                    symbol)))
        (monad--find-all-defines (current-buffer) bare)))))

(defvar monad--last-module-jump-marker nil
  "Marker for the last module-declaration position.

Produced by
`monad--find-module-location'.  Consumed once by
`monad--xref-after-jump-recenter' to decide whether an xref jump landed
on a module declaration and should be recentered to the top line.")

(defun monad--find-module-location (module-name)
  "Return an xref location for MODULE-NAME inside its module declaration.
Files may declare themselves using their full dotted MODULE-NAME or just
their trailing (leaf) component, relying on directory nesting for the
rest of the qualification -- e.g. `core/IO/Readline.mon' may contain
`(module Readline ...)' rather than `(module IO.Readline ...)'.  Both
parenthesized `(module ...)' and bare Wisp-style `module ...' forms are
accepted."
  (when-let* ((file (monad--module-file module-name)))
    (when (file-readable-p file)
      (with-current-buffer (find-file-noselect file)
        (save-excursion
          (goto-char (point-min))
          (let* ((leaf (car (last (split-string module-name "\\."))))
                 (rx (concat "^\\(?:([ \t]*\\)?module\\s-+\\("
                             (regexp-quote module-name)
                             "\\|" (regexp-quote leaf)
                             "\\)")))
            (when (re-search-forward rx nil t)
              (setq monad--last-module-jump-marker
                    (copy-marker (match-beginning 1) t))
              (xref-make (concat "module " module-name)
                         (xref-make-buffer-location
                          (current-buffer)
                          (match-beginning 1))))))))))

(defun monad--xref-after-jump-recenter ()
  "Use Monad's module navigation when xref lands on a module declaration."
  (let ((marker monad--last-module-jump-marker))
    (setq monad--last-module-jump-marker nil)
    (when (and marker
               (eq (marker-buffer marker) (current-buffer))
               (= (marker-position marker) (point)))
      (monad-goto-module))))

(add-hook 'xref-after-jump-hook #'monad--xref-after-jump-recenter 90)

(cl-defmethod xref-backend-definitions ((_backend (eql monad)) symbol)
  "Find definitions of SYMBOL.
For member access like `sample-scratch.yp', try the complete symbol first,
then fall back to the base identifier `sample-scratch'."
  (catch 'monad-xref-done
    (let (defs)
      ;; Module lookup, e.g. Data.Map.lookup.
      (when (string-match-p "^[A-Z]" symbol)
        (when-let* ((loc (monad--find-module-location symbol)))
          (push loc defs)))

      (when (and (null defs)
                 (string-match "^\\([A-Z][^.]*\\)\\.\\(.+\\)$" symbol))
        (let* ((modname (match-string 1 symbol))
               (bare    (match-string 2 symbol))
               (file    (monad--module-file modname)))
          (dolist (loc (monad--find-in-file file bare))
            (push loc defs))))

      ;; Normal exact lookup.
      (when (null defs)
        (when-let* ((param-loc (monad--find-parameters symbol)))
          (throw 'monad-xref-done (list param-loc)))

        (dolist (loc (monad--find-all-defines (current-buffer) symbol))
          (push loc defs))

        (when (null defs)
          (dolist (entry (monad--parse-imports))
            (let ((file (plist-get (cdr entry) :file)))
              (dolist (loc (monad--find-in-file file symbol))
                (push loc defs))))))

      ;; Member-access fallback:
      ;;   sample-scratch.yp -> sample-scratch
      ;;
      ;; Only do this after the complete symbol failed, and do not interfere
      ;; with capitalized module-qualified names.
      (when (and (null defs)
                 (not (string-match-p "^[A-Z]" symbol))
                 (string-match "\\`\\([^.]+\\)\\." symbol))
        (let ((base (match-string 1 symbol)))
          (when-let* ((param-loc (monad--find-parameters base)))
            (throw 'monad-xref-done (list param-loc)))

          (dolist (loc (monad--find-all-defines (current-buffer) base))
            (push loc defs))

          (when (null defs)
            (dolist (entry (monad--parse-imports))
              (let ((file (plist-get (cdr entry) :file)))
                (dolist (loc (monad--find-in-file file base))
                  (push loc defs)))))))

      (nreverse defs))))

(cl-defmethod xref-backend-identifier-completion-table ((_backend (eql monad)))
  "Return all identifiers."
  (let* ((imports (monad--parse-imports))
         (mods    (mapcar (lambda (m) (propertize (car m) 'company-kind 'module))
                          imports)))
    (delete-dups
     (append (monad--keyword-candidates)
             (monad--collect-defines)
             mods
             (monad--import-completions imports)))))

;;; Flycheck backend

(defcustom monad-compiler-executable "monad"
  "Path to the Monad compiler executable."
  :type 'string
  :group 'monad)

;;; Flymake backend

(defvar-local monad--flymake-proc nil)

(defun monad-flymake-backend (report-fn &rest _args)
  "Flymake backend for Monad.  REPORT-FN is called with diagnostics."
  (unless (executable-find monad-compiler-executable)
    (error "Cannot find monad compiler '%s'" monad-compiler-executable))

  ;; Kill any running check process
  (when (process-live-p monad--flymake-proc)
    (kill-process monad--flymake-proc))

  (let* ((source (current-buffer))
         (tmpfile (make-temp-file "monad-flymake-" nil ".mon")))

    ;; Write buffer contents to temp file
    (write-region nil nil tmpfile nil 'silent)

    (setq monad--flymake-proc
          (make-process
           :name "monad-flymake"
           :noquery t
           :connection-type 'pipe
           :buffer (generate-new-buffer " *monad-flymake*")
           :stderr (generate-new-buffer " *monad-flymake*")
           :command (list monad-compiler-executable tmpfile)
           :sentinel
           (lambda (proc _event)
             (when (memq (process-status proc) '(exit signal))
               (unwind-protect
                   (if (with-current-buffer source
                         (eq proc monad--flymake-proc))
                       (with-current-buffer (process-buffer proc)
                         (goto-char (point-min))
                         (let (diags)
                           (while (re-search-forward
                                   ;; Pattern: file:line:col: level: message
                                   (rx bol
                                       (? (group (+ (not ":"))) ":")  ; optional file
                                       (group (+ digit)) ":"          ; line
                                       (group (+ digit)) ": "         ; col
                                       (group (or "error" "warning" "note")) ": "
                                       (group (+ anychar)) eol)
                                   nil t)
                             (let* ((line    (string-to-number (match-string 2)))
                                    (col     (string-to-number (match-string 3)))
                                    (level   (match-string 4))
                                    (msg     (match-string 5))
                                    (type    (pcase level
                                               ("error"   :error)
                                               ("warning" :warning)
                                               (_         :note)))
                                    (region  (flymake-diag-region source line col)))
                               (push (flymake-make-diagnostic
                                      source
                                      (car region) (cdr region)
                                      type
                                      msg)
                                     diags)))
                           (funcall report-fn (nreverse diags))))
                     (flymake-log :warning "Obsolete monad-flymake process"))
                 (ignore-errors (delete-file tmpfile))
                 (kill-buffer (process-buffer proc)))))))))

(defun monad--setup-flymake ()
  "Register the Monad Flymake backend in the current buffer."
  (add-hook 'flymake-diagnostic-functions #'monad-flymake-backend nil t))

(defun monad--read-full-docstring-at-point ()
  "Return the full docstring text for the define form at point."
  (condition-case nil
      (progn
        (down-list 1)
        (forward-sexp 1)
        (skip-chars-forward " \t\n")
        (let ((is-function (eq (char-after) ?\()))
          (forward-sexp 1)
          (unless is-function
            (skip-chars-forward " \t\n")
            (condition-case nil (forward-sexp 1) (error nil))))
        (let (doc done)
          (while (not done)
            (skip-chars-forward " \t\n")
            (cond
             ((looking-at ":doc[ \t\n]+\"")
              (goto-char (match-end 0))
              (let ((s (1- (point))))
                (goto-char s)
                (forward-sexp 1)
                (setq doc  (buffer-substring-no-properties (1+ s) (1- (point)))
                      done t)))
             ((looking-at ":\\(?:\\sw\\|\\s_\\)+")
              (forward-sexp 1)
              (skip-chars-forward " \t\n")
              (condition-case nil (forward-sexp 1) (error (setq done t))))
             ((looking-at "\"")
              (let ((s (point)))
                (forward-sexp 1)
                (setq doc  (buffer-substring-no-properties (1+ s) (1- (point)))
                      done t)))
             (t (setq done t))))
          (and doc (not (string-empty-p doc)) (string-trim doc))))
    (error nil)))

(defun monad--full-docstring-for (name)
  "Return the full docstring text for NAME, or nil."
  (save-excursion
    (goto-char (point-min))
    (let ((fn-rx  (concat "^(define[ \t\n]+(\\(" (regexp-quote name) "\\)\\b"))
          (var-rx (concat "^(define[ \t\n]+\\[?\\(" (regexp-quote name) "\\)\\b")))
      (let ((pos (or (and (re-search-forward fn-rx nil t)  (match-beginning 0))
                     (progn (goto-char (point-min))
                            (and (re-search-forward var-rx nil t) (match-beginning 0))))))
        (when pos
          (goto-char pos)
          (monad--read-full-docstring-at-point))))))

(defun monad-show-docstring ()
  "Show the full docstring of the symbol at point in the minibuffer."
  (interactive)
  (let* ((sym  (symbol-at-point))
         (name (and sym (symbol-name sym))))
    (unless name
      (user-error "No symbol at point"))
    (let ((doc (monad--full-docstring-for name)))
      (unless doc
        (user-error "No docstring for `%s'" name))
      (message "%s" (propertize doc 'face 'font-lock-doc-face)))))

(defun monad--guard-pipe-p (pos)
  "Return non-nil when POS holds a real guard `|'.
Excludes cons-pattern pipes like the one in `[byte|rest]' and any `|'
found inside a string or comment."
  (and (eq (char-after pos) ?|)
       (let ((state (monad--syntax-ppss-at pos)))
         (and (not (nth 3 state))
              (not (nth 4 state))
              (not (eq (char-after (nth 1 state)) ?\[))))))

(defconst monad--modal-keyword-regexp
  (regexp-opt monad-keywords 'symbols)
  "Regexp matching a Monad keyword as a complete symbol.")

(defconst monad--modal-mixed-regexp
  (concat
   "\\(?:"
   (regexp-opt (cl-remove "data" monad-keywords :test #'string=) 'symbols)
   "\\|[|]\\)")
  "Regexp matching a non-`data' Monad keyword or a pipe.")

(defvar-local monad--modal-navigation-state nil
  "Current j/k navigation state.
`keyword' means keyword-only navigation; `mixed' means keywords plus guards.")

(defun monad--modal-keyword-at-point-p ()
  "Return non-nil when point is at the start of a real Monad keyword."
  (and (looking-at monad--modal-keyword-regexp)
       (monad--modal-keyword-code-position-p (point))))

(defconst monad--modal-drawer-regexp
  "^[ \t]*:\\([^:\n]+\\):[ \t]*$"
  "Regexp matching a Monad drawer delimiter line.")

(defun monad--modal-drawer-marker-info-at (pos)
  "Return drawer marker information for the line containing POS.

The result is:

  (NAME INDENT MARKER-POS)

where MARKER-POS is the position of the opening colon.

Return nil when the line is not a real Monad drawer delimiter."
  (save-excursion
    (goto-char pos)
    (beginning-of-line)
    (when (looking-at monad--modal-drawer-regexp)
      (let ((name (match-string-no-properties 1))
            (indent (current-indentation)))
        (back-to-indentation)
        (let ((marker-pos (point)))
          (when (monad--font-lock-code-position-p marker-pos)
            (list name indent marker-pos)))))))

(defun monad--modal-drawer-opening-position-p (pos)
  "Return non-nil when POS belongs to an opening drawer delimiter.

Monad drawers use identical opening and closing delimiters, so markers
with the same name and indentation are paired in source order:

  :name:       opening
  ...
  :name:       closing"
  (when-let* ((info (monad--modal-drawer-marker-info-at pos)))
    (pcase-let ((`(,name ,indent ,marker-pos) info))
      (let ((regexp
             (format "^[ \t]*:%s:[ \t]*$"
                     (regexp-quote name)))
            (count 0))
        (save-excursion
          (goto-char (point-min))
          (while (re-search-forward regexp marker-pos t)
            ;; Inspect the match without changing the search cursor.
            (let ((match-pos (match-beginning 0)))
              (save-excursion
                (goto-char match-pos)
                (when (= (current-indentation) indent)
                  (back-to-indentation)
                  (when (monad--font-lock-code-position-p (point))
                    (setq count (1+ count))))))))
        ;; Include the marker at POS itself.  `re-search-forward' with
        ;; MARKER-POS as its bound stops before that marker's contents.
        (setq count (1+ count))
        (= (% count 2) 1)))))

(defun monad--modal-drawer-at-point-p ()
  "Return non-nil when point is on an opening Monad drawer delimiter."
  (and (eq (char-after) ?:)
       (= (point)
          (save-excursion
            (back-to-indentation)
            (point)))
       (monad--modal-drawer-opening-position-p (point))))

(defun monad--modal-drawer-search (direction)
  "Return the next opening drawer position in DIRECTION.

DIRECTION is positive for forward navigation and negative for backward
navigation.  Closing drawer delimiters are always skipped."
  (let ((forwardp (> direction 0)))
    (save-excursion
      ;; Never rediscover the drawer on the current line.
      (if forwardp
          (forward-line 1)
        (beginning-of-line))
      (catch 'target
        (while
            (if forwardp
                (re-search-forward monad--modal-drawer-regexp nil t)
              (re-search-backward monad--modal-drawer-regexp nil t))
          (goto-char (match-beginning 0))
          (back-to-indentation)
          (let ((pos (point)))
            (if (monad--modal-drawer-opening-position-p pos)
                (throw 'target pos)
              (when forwardp
                (forward-line 1)))))
        nil))))

(defun monad--modal-target-at-point ()
  "Return the modal target kind at point, or nil."
  (cond
   ((monad--modal-heading-at-point-p)
    'heading)
   ((and (eq (char-after) ?|)
         (monad--guard-pipe-p (point)))
    'pipe)
   ((monad--modal-keyword-at-point-p)
    'keyword)))

(defconst monad--modal-heading-regexp
  "^[ \t]*;\\{3,\\}"
  "Regexp matching a Monad section/comment heading with three or more semicolons.")

(defun monad--modal-heading-search (direction)
  "Return the next triple-or-more comment heading in DIRECTION."
  (save-excursion
    (when (> direction 0)
      (forward-line 1))
    (when (if (> direction 0)
              (re-search-forward monad--modal-heading-regexp nil t)
            (re-search-backward monad--modal-heading-regexp nil t))
      ;; Land on the first semicolon, not indentation.
      (goto-char (match-beginning 0))
      (skip-chars-forward " \t")
      (point))))

(defun monad--modal-next-keyword ()
  "Return the next real Monad keyword after point."
  (save-excursion
    (forward-char 1)
    (catch 'target
      (while (re-search-forward monad--modal-keyword-regexp nil t)
        (let ((pos (match-beginning 0)))
          (when (monad--modal-keyword-code-position-p pos)
            (throw 'target pos))))
      nil)))

(defun monad-goto-next-keyword ()
  "Jump to the beginning of the next real Monad keyword."
  (interactive)
  (let ((target
         (and (< (point) (point-max))
              (monad--modal-next-keyword))))
    (if target
        (goto-char target)
      (message "No next Monad keyword"))))

(defun monad--modal-search (direction state)
  "Return the nearest modal target in DIRECTION for STATE.
DIRECTION is positive for forward motion and negative for backward motion.
In `keyword' state, only keywords are considered.  In `mixed' state,
non-`data' keywords and real guard pipes are considered together."
  (let* ((forwardp (> direction 0))
         (mixedp (eq state 'mixed))
         (regexp (if mixedp
                     monad--modal-mixed-regexp
                   monad--modal-keyword-regexp))
         (limit (if forwardp (point-max) (point-min))))
    (save-excursion
      ;; Do not rediscover the target currently under point.
      (when (and forwardp (< (point) limit))
        (forward-char 1))
      (catch 'target
        (while (if forwardp
                   (re-search-forward regexp limit t)
                 (re-search-backward regexp limit t))
          (let ((pos (match-beginning 0)))
            (when (if (and mixedp (eq (char-after pos) ?|))
                      (monad--guard-pipe-p pos)
                    (monad--modal-keyword-code-position-p pos))
              (throw 'target pos))))
        nil))))

(defun monad--modal-drawer-or-keyword-search (direction)
  "Return the nearest opening drawer or Monad keyword in DIRECTION.

This is used when lowercase j/k starts on a drawer.  It lets a drawer
act as a structural stop without creating a separate navigation mode:

  :outer:
    :inner:
    assert-eq ...

j from :outer: visits :inner:, then the keyword."
  (let ((drawer (monad--modal-drawer-search direction))
        (keyword (monad--modal-search direction 'keyword)))
    (cond
     ((and drawer keyword)
      (if (> direction 0)
          (min drawer keyword)
        (max drawer keyword)))
     (drawer drawer)
     (keyword keyword)
     (t nil))))

(defun monad--modal-jump-or-insert (direction)
  "Move through modal targets in DIRECTION, or self-insert off a target.

Starting on a keyword enters keyword-only navigation.
Starting on a guard enters mixed keyword/guard navigation.
Starting on a triple-or-more semicolon heading enters heading navigation.

The exact heading `;;; Code:' has one special forward rule: j jumps to
the next real Monad keyword instead of another heading."
  (let ((current (monad--modal-target-at-point)))
    (if (not current)
        (progn
          (setq monad--modal-navigation-state nil)
          (self-insert-command 1))

      ;; Preserve the state only across consecutive j/k commands.
      (unless (and (memq last-command '(monad-guard-j monad-guard-k))
                   (memq monad--modal-navigation-state
                         '(keyword mixed heading)))
        (setq monad--modal-navigation-state
              (pcase current
                ('pipe    'mixed)
                ('heading 'heading)
                (_        'keyword))))

      (let
          ((target
            (cond
             ;; Special escape from the Code heading into actual source.
             ((and (> direction 0)
                   (eq current 'heading)
                   (monad--modal-code-heading-p))
              (setq monad--modal-navigation-state 'keyword)
              (monad--modal-next-keyword))

             ;; Heading chain.
             ((eq monad--modal-navigation-state 'heading)
              (monad--modal-heading-search direction))

             ;; Existing keyword / mixed behavior.
             (t
              (monad--modal-search
               direction
               monad--modal-navigation-state)))))

        (if target
            (monad--modal-goto target)
          (message "No %s modal target"
                   (if (> direction 0)
                       "next"
                     "previous")))))))

(defun monad--modal-face-p (pos face)
  "Return non-nil when POS is already fontified with FACE."
  (let ((value (or (get-char-property pos 'face)
                   (get-char-property pos 'font-lock-face))))
    (or (eq value face)
        (and (listp value)
             (memq face value)))))

(defun monad--modal-fontified-noncode-p (pos)
  "Return non-nil when POS is visibly fontified as string/comment text."
  (or (monad--modal-face-p pos 'font-lock-comment-face)
      (monad--modal-face-p pos 'font-lock-comment-delimiter-face)
      (monad--modal-face-p pos 'font-lock-string-face)
      (monad--modal-face-p pos 'font-lock-doc-face)))

(defun monad--modal-full-line-comment-p (pos)
  "Return non-nil when POS lies on a semicolon comment-only line.
This deliberately requires no syntax parsing."
  (save-excursion
    (goto-char pos)
    (back-to-indentation)
    (eq (char-after) ?\;)))

(defun monad--modal-keyword-code-position-p (pos)
  "Return non-nil when the keyword at POS is actual Monad code.

The common paths require no parser:
- whole-line comments are rejected lexically;
- fontified comments/strings are rejected by text property;
- fontified keywords are accepted immediately.

Only an unfontified or ambiguous position falls back to `syntax-ppss'."
  (cond
   ((monad--modal-full-line-comment-p pos)
    nil)

   ((monad--modal-fontified-noncode-p pos)
    nil)

   ((monad--modal-face-p pos 'font-lock-keyword-face)
    t)

   (t
    (monad--font-lock-code-position-p pos))))

(defun monad--modal-heading-at-point-p ()
  "Return non-nil when point is at the semicolons of a triple-or-more comment."
  (and (eq (char-after) ?\;)
       (save-excursion
         (let ((pos (point)))
           (beginning-of-line)
           (skip-chars-forward " \t")
           (and (= (point) pos)
                (looking-at ";\\{3,\\}"))))))

(defun monad--modal-code-heading-p (&optional pos)
  "Return non-nil when POS is at the exact heading `;;; Code:'."
  (save-excursion
    (when pos
      (goto-char pos))
    (beginning-of-line)
    (looking-at-p "^[ \t]*;;; Code:[ \t]*$")))

(defun monad--modal-goto (pos)
  "Move to modal target POS.
Recenter every `;;;' heading at the top of the window."
  (goto-char pos)
  (when (monad--modal-heading-at-point-p)
    (recenter 0)))

(defun monad--modal-open-paren-at-point-p ()
  "Return non-nil when point is on a real code opening parenthesis."
  (and (eq (char-after) ?\()
       (monad--font-lock-code-position-p (point))))

(defun monad--modal-paren-search (direction)
  "Return the next or previous code opening parenthesis in DIRECTION."
  (let* ((forwardp (> direction 0))
         (limit (if forwardp (point-max) (point-min))))
    (save-excursion
      ;; Do not rediscover the opening paren currently under point.
      (when (and forwardp (< (point) limit))
        (forward-char 1))
      (catch 'target
        (while (if forwardp
                   (search-forward "(" limit t)
                 (search-backward "(" limit t))
          (let ((pos (if forwardp
                         (1- (point))
                       (point))))
            (when (monad--font-lock-code-position-p pos)
              (throw 'target pos))))
        nil))))

(defun monad--modal-close-paren-at-point-p ()
  "Return non-nil when point is immediately after a real code closing parenthesis."
  (and (> (point) (point-min))
       (eq (char-before) ?\))
       (monad--font-lock-code-position-p (1- (point)))))

(defun monad--modal-close-paren-search (direction)
  "Return the end position of the next or previous code list in DIRECTION."
  (if (> direction 0)
      ;; Forward: find the next real list, then jump to its matching end.
      (save-excursion
        (catch 'target
          (while (search-forward "(" nil t)
            (let ((open (1- (point))))
              (when (monad--font-lock-code-position-p open)
                (let ((end
                       (condition-case nil
                           (scan-sexps open 1)
                         (scan-error nil))))
                  (when end
                    (throw 'target end))))))
          nil))

    ;; Backward: walk previous closing parens.
    (save-excursion
      ;; Skip the close paren belonging to the list we're currently after.
      (when (> (point) (point-min))
        (backward-char 1))
      (catch 'target
        (while (search-backward ")" nil t)
          (let ((close (point)))
            (when (monad--font-lock-code-position-p close)
              (throw 'target (1+ close)))))
        nil))))

(defun monad--paren-call-info (open)
  "Return call information for the parenthesis at OPEN.

The result is:

  (STYLE NAME-START NAME-END ARGS-START)

STYLE is `lisp' for:

  (function args)

and `c' for:

  function(args)

Return nil when OPEN does not look like a function-call parenthesis."
  (save-excursion
    (goto-char open)
    (when (and (eq (char-after) ?\()
               (monad--font-lock-code-position-p open))
      (cond
       ;; C-style:
       ;;
       ;;   function(...)
       ;;           ^
       ((and (> open (point-min))
             (memq (char-syntax (char-before open)) '(?w ?_)))
        (let ((name-end open))
          (skip-syntax-backward "w_")
          (let ((name-start (point)))
            (when (< name-start name-end)
              (list 'c name-start name-end (1+ open))))))

       ;; Lisp-style:
       ;;
       ;;   (function ...)
       ;;   ^
       (t
        (forward-char 1)
        (skip-chars-forward " \t")
        (let ((name-start (point)))
          (skip-syntax-forward "w_")
          (let ((name-end (point)))
            (when (< name-start name-end)
              (skip-chars-forward " \t")
              (list 'lisp name-start name-end (point))))))))))


(defun monad--paren-toggle-call-style (open)
  "Toggle the function call whose opening parenthesis is at OPEN.

Convert:

  (function args)

to:

  function(args)

and vice versa.

Return the new opening-parenthesis position, or nil when OPEN is not a
recognized function call."
  (when-let* ((info (monad--paren-call-info open)))
    (pcase-let ((`(,style ,name-start ,name-end ,args-start) info))
      (let ((name (buffer-substring-no-properties name-start name-end)))
        (atomic-change-group
          (pcase style
            ('lisp
             ;; (function args)
             ;; ->
             ;; function(args)
             (delete-region open args-start)
             (goto-char open)
             (insert name "(")
             (+ open (length name)))

            ('c
             ;; function(args)
             ;; ->
             ;; (function args)
             (let ((empty-call
                    (eq (char-after (1+ open)) ?\))))
               (delete-region name-start (1+ open))
               (goto-char name-start)
               (insert "(" name (if empty-call "" " "))
               name-start))))))))


(defun monad-paren-s ()
  "Toggle the function call at point between Lisp and C call syntax.

On an opening parenthesis, keep point on the transformed opening paren.
Immediately after a closing parenthesis, keep point immediately after
the transformed call's matching closing parenthesis.

Otherwise insert `s' normally."
  (interactive)
  (let* ((from-open
          (monad--modal-open-paren-at-point-p))

         (from-end
          (and (> (point) (point-min))
               (eq (char-before) ?\))
               (monad--font-lock-code-position-p (1- (point)))))

         (open
          (cond
           (from-open
            (point))

           (from-end
            (nth 1 (monad--syntax-ppss-at (1- (point)))))

           (t nil))))

    (if (not open)
        (self-insert-command 1)

      (if-let* ((new-open
                 (monad--paren-toggle-call-style open)))
          (if from-end
              ;; Recompute the exact end structurally after the rewrite.
              (let ((new-end
                     (condition-case nil
                         (scan-sexps new-open 1)
                       (scan-error nil))))
                (if new-end
                    (goto-char new-end)
                  (goto-char new-open)))

            ;; Invoked from the opening paren: remain on the new opening paren.
            (goto-char new-open))

        (self-insert-command 1)))))

(defun monad-guard-j ()
  "Jump forward according to Monad modal navigation.

On an opening drawer, move to the nearest following opening drawer or
Monad keyword.

On `(', jump to the next code opening parenthesis.
Immediately after `)', jump to the end of the next code list.
Otherwise preserve the existing j behavior."
  (interactive)
  (cond
   ((monad--modal-drawer-at-point-p)
    (if-let* ((target (monad--modal-drawer-or-keyword-search 1)))
        (goto-char target)
      (message "No next drawer or Monad keyword")))

   ((monad--modal-open-paren-at-point-p)
    (if-let* ((target (monad--modal-paren-search 1)))
        (goto-char target)
      (message "No next opening parenthesis")))

   ((monad--modal-close-paren-at-point-p)
    (if-let* ((target (monad--modal-close-paren-search 1)))
        (goto-char target)
      (message "No next closing parenthesis")))

   (t
    (monad--modal-jump-or-insert 1))))

(defun monad-guard-k ()
  "Jump backward according to Monad modal navigation.

On an opening drawer, move to the nearest preceding opening drawer or
Monad keyword.

On `(', jump to the previous code opening parenthesis.
Immediately after `)', jump to the end of the previous code list.
Otherwise preserve the existing k behavior."
  (interactive)
  (cond
   ((monad--modal-drawer-at-point-p)
    (if-let* ((target (monad--modal-drawer-or-keyword-search -1)))
        (goto-char target)
      (message "No previous drawer or Monad keyword")))

   ((monad--modal-open-paren-at-point-p)
    (if-let* ((target (monad--modal-paren-search -1)))
        (goto-char target)
      (message "No previous opening parenthesis")))

   ((monad--modal-close-paren-at-point-p)
    (if-let* ((target (monad--modal-close-paren-search -1)))
        (goto-char target)
      (message "No previous closing parenthesis")))

   (t
    (monad--modal-jump-or-insert -1))))

(defun monad-paren-l ()
  "Jump from an opening parenthesis to just after its matching close.
Otherwise insert `l' normally."
  (interactive)
  (if (monad--modal-open-paren-at-point-p)
      (condition-case nil
          (forward-list 1)
        (scan-error
         (message "No matching closing parenthesis")))
    (self-insert-command 1)))

(defun monad-paren-h ()
  "Jump from just after a closing parenthesis to its matching open.
Otherwise insert `h' normally."
  (interactive)
  (if (and (> (point) (point-min))
           (eq (char-before) ?\))
           (monad--font-lock-code-position-p (1- (point))))
      (let* ((close (1- (point)))
             (open (nth 1 (monad--syntax-ppss-at close))))
        (if (and open
                 (eq (char-after open) ?\())
            (goto-char open)
          (message "No matching opening parenthesis")))
    (self-insert-command 1)))

(defun monad--modal-toplevel-keyword-p (pos)
  "Return non-nil when POS is a real keyword at column zero."
  (and (monad--modal-keyword-code-position-p pos)
       (= pos
          (save-excursion
            (goto-char pos)
            (line-beginning-position)))))

(defun monad--modal-toplevel-pipe-comment-p (pos)
  "Return non-nil when POS is the leading `|' of a top-level pipe comment."
  (save-excursion
    (goto-char pos)
    (and (= pos (line-beginning-position))
         (looking-at-p "[|]\\(?:[ \t]\\|$\\)"))))

(defun monad--modal-nested-guard-p (pos)
  "Return non-nil when POS is a real non-top-level guard pipe.
Top-level pipe comments, pipelines, strings, comments, and cons pipes such
as `[x|xs]' are not guards."
  (and (> pos
          (save-excursion
            (goto-char pos)
            (line-beginning-position)))
       (not (eq (char-after (1+ pos)) ?>))
       (monad--guard-pipe-p pos)))

(defun monad--modal-toplevel-search (direction)
  "Return the nearest top-level keyword in DIRECTION from point."
  (let* ((forwardp (> direction 0))
         (limit (if forwardp (point-max) (point-min))))
    (save-excursion
      (when (and forwardp (< (point) limit))
        (forward-char 1))
      (catch 'target
        (while (if forwardp
                   (re-search-forward monad--modal-keyword-regexp limit t)
                 (re-search-backward monad--modal-keyword-regexp limit t))
          (let ((pos (match-beginning 0)))
            (when (monad--modal-toplevel-keyword-p pos)
              (throw 'target pos))))
        nil))))

(defun monad--modal-nested-keyword-search (direction)
  "Return the next nested keyword in DIRECTION without crossing top level.
Once another top-level keyword is reached, stop immediately.  This keeps
navigation confined to keywords belonging to the current top-level form."
  (let* ((forwardp (> direction 0))
         (limit (if forwardp (point-max) (point-min))))
    (save-excursion
      (when (and forwardp (< (point) limit))
        (forward-char 1))
      (catch 'target
        (while (if forwardp
                   (re-search-forward monad--modal-keyword-regexp limit t)
                 (re-search-backward monad--modal-keyword-regexp limit t))
          (let ((pos (match-beginning 0)))
            (when (monad--modal-keyword-code-position-p pos)
              (if (monad--modal-toplevel-keyword-p pos)
                  (throw 'target nil)
                (throw 'target pos)))))
        nil))))

(defun monad--modal-toplevel-pipe-comment-search (direction)
  "Return the next top-level pipe comment in DIRECTION."
  (let* ((forwardp (> direction 0))
         (limit (if forwardp (point-max) (point-min))))
    (save-excursion
      (when (and forwardp (< (point) limit))
        (forward-char 1))
      (catch 'target
        (while (if forwardp
                   (re-search-forward "^[|]" limit t)
                 (re-search-backward "^[|]" limit t))
          (let ((pos (match-beginning 0)))
            (when (monad--modal-toplevel-pipe-comment-p pos)
              (throw 'target pos))))
        nil))))

(defun monad--modal-pipeline-at-point-p (&optional pos)
  "Return non-nil when POS is at a real `|>' pipeline operator."
  (save-excursion
    (when pos
      (goto-char pos))
    (and (looking-at-p "|>")
         (monad--font-lock-code-position-p (point))
         (not (monad--comment-text-position-p (point))))))

(defun monad--modal-pipeline-search (direction)
  "Return the next or previous `|>' pipeline operator in DIRECTION."
  (let* ((forwardp (> direction 0))
         (limit (if forwardp (point-max) (point-min))))
    (save-excursion
      ;; Do not rediscover the pipeline currently under point.
      (when (and forwardp (< (point) limit))
        (forward-char 1))
      (catch 'target
        (while (if forwardp
                   (search-forward "|>" limit t)
                 (search-backward "|>" limit t))
          (let ((pos (if forwardp
                         (- (point) 2)
                       (point))))
            (when (monad--modal-pipeline-at-point-p pos)
              (throw 'target pos))))
        nil))))

(defun monad--modal-guard-search (direction)
  "Return the next real nested guard pipe in DIRECTION.
Top-level pipe comments, `|>' pipelines, strings/comments, and cons pipes
such as `[x|xs]' are skipped."
  (let* ((forwardp (> direction 0))
         (limit (if forwardp (point-max) (point-min))))
    (save-excursion
      (when (and forwardp (< (point) limit))
        (forward-char 1))
      (catch 'target
        (while (if forwardp
                   (re-search-forward "[|]" limit t)
                 (re-search-backward "[|]" limit t))
          (let ((pos (match-beginning 0)))
            (when (monad--modal-nested-guard-p pos)
              (throw 'target pos))))
        nil))))

(defun monad--modal-shift-kind-at-point ()
  "Return the J/K navigation class at point."
  (cond
   ;; A ;;; heading jumps directly into code.
   ((monad--modal-heading-at-point-p)
    'heading)

   ((monad--modal-keyword-at-point-p)
    (if (monad--modal-toplevel-keyword-p (point))
        'toplevel-keyword
      'nested-keyword))

   ((monad--modal-toplevel-pipe-comment-p (point))
    'toplevel-pipe-comment)

   ;; Pipeline navigation is completely separate from guard navigation.
   ((monad--modal-pipeline-at-point-p)
    'pipeline)

   ((monad--modal-nested-guard-p (point))
    'guard)

   (t nil)))

(defun monad--modal-shift-search (direction kind)
  "Return the J/K target in DIRECTION for KIND."
  (pcase kind
    ;; From a ;;; heading, move to the nearest real Monad keyword.
    ;; Keywords occurring in the heading/comment text are ignored.
    ('heading
     (monad--modal-search direction 'keyword))

    ('toplevel-keyword
     (monad--modal-toplevel-search direction))

    ('nested-keyword
     (monad--modal-nested-keyword-search direction))

    ('toplevel-pipe-comment
     (monad--modal-toplevel-pipe-comment-search direction))

    ('pipeline
     (monad--modal-pipeline-search direction))

    ('guard
     (monad--modal-guard-search direction))

    (_ nil)))

(defun monad--modal-shift-jump (direction)
  "Perform strict J/K navigation in DIRECTION.
The navigation class is determined entirely by the object under point:

- ;;; comment heading     -> nearest next/previous real keyword
- top-level keyword       -> next/previous top-level keyword
- nested keyword          -> nested keyword within its top-level boundary
- top-level pipe comment  -> next/previous top-level pipe comment
- nested guard pipe       -> next/previous real guard

Anything else is left untouched."
  (let* ((kind (monad--modal-shift-kind-at-point))
         (target (and kind
                      (monad--modal-shift-search direction kind))))
    (when target
      (goto-char target))))

(defun monad-guard-shift-j ()
  "Navigate forward according to the strict J rules.

When point is on an opening Monad drawer, jump to the next opening
drawer.  Otherwise preserve the existing strict J navigation logic."
  (interactive)
  (if (monad--modal-drawer-at-point-p)
      (if-let* ((target (monad--modal-drawer-search 1)))
          (goto-char target)
        (message "No next Monad drawer"))
    (monad--modal-shift-jump 1)))

(defun monad-guard-shift-k ()
  "Navigate backward according to the strict K rules.

When point is on an opening Monad drawer, jump to the previous opening
drawer.  Otherwise preserve the existing strict K navigation logic."
  (interactive)
  (if (monad--modal-drawer-at-point-p)
      (if-let* ((target (monad--modal-drawer-search -1)))
          (goto-char target)
        (message "No previous Monad drawer"))
    (monad--modal-shift-jump -1)))

(defun monad-comment-dwim ()
  "Insert -| comment, or close with |- if current line has an unclosed -|."
  (interactive)
  (let ((line (buffer-substring-no-properties (line-beginning-position) (point))))
    (if (string-match-p "-|" line)
        (if (and (> (point) (line-beginning-position))
                 (not (eq (char-before) ?\s)))
            (insert " |-")
          (insert "|-"))
      (insert "-| "))))

(defun monad-compile-and-run ()
  "Compile and run current Monad file using compilation mode."
  (interactive)
  (unless buffer-file-name
    (user-error "Buffer is not visiting a file"))
  (let ((file (file-name-nondirectory buffer-file-name))
        (exe (file-name-nondirectory (file-name-sans-extension buffer-file-name))))
    (compile (format "monad %s && ./%s" file exe))))

(defun monad-compile-and-run-tests ()
  "Compile with --test flag and run current Monad file."
  (interactive)
  (unless buffer-file-name
    (user-error "Buffer is not visiting a file"))
  (let ((file (file-name-nondirectory buffer-file-name))
        (exe (file-name-nondirectory (file-name-sans-extension buffer-file-name))))
    (compile (format "monad --test %s && ./%s" file exe))))

(defun monad-goto-tests ()
  "Move cursor to the `tests' form, parenthesized or bare."
  (interactive)
  (goto-char (point-min))
  (if (re-search-forward "^(?tests\\_>" nil t)
      (progn
        (goto-char (match-beginning 0))
        (recenter-top-bottom 0))
    (user-error "No tests form found in buffer")))

(defun monad-goto-module ()
  "Move cursor to the `module' form, parenthesized or bare."
  (interactive)
  (goto-char (point-min))
  (if (re-search-forward "^(?module\\_>" nil t)
      (progn
        (goto-char (match-beginning 0))
        (recenter-top-bottom 0))
    (user-error "No module form found in buffer")))

;; Modal i guess
(defun monad-insert-or (key action)
  "Bind KEY to insert itself or run ACTION on region.
Fully preserves undo behavior for self-insertion."
  (if (string= key (char-to-string (string-to-char key))) ; single character keys only
      (define-key (current-global-map) (kbd key)
                  `(menu-item "" nil :filter
                              (lambda (&optional _)
                                (if (use-region-p)
                                    (progn
                                      (setq this-command ',action)
                                      ',action)
                                  (setq this-command 'self-insert-command)
                                  (let ((last-command-event ,(string-to-char key)))
                                    'self-insert-command)))))
    (define-key (current-global-map) (kbd key)
                `(lambda ()
                   (interactive)
                   (if (use-region-p)
                       (call-interactively ',action)
                     (insert ,key))))))

(defun monad-newline ()
  "Insert a newline smartly based on context.
- Inside layout/module blocks: inserts [] and copies types.
- Inside pattern match clauses: auto-inserts [] for list types.
- Inside guards: auto-continues the | symbol.
- Before guards: detects clause heads and auto-indents with |."
  (interactive)
  (let* ((at-eol (save-excursion (skip-chars-forward " \t)") (eolp)))
         (ppss (syntax-ppss))
         (paren-depth (car ppss))
         (at-target-entry-end
          (save-excursion
            (skip-chars-forward " \t")
            (when (eq (char-after) ?\])
              (forward-char 1)
              (skip-chars-forward " \t)")
              (eolp))))
         (bare-block-header
          (and at-eol
               (save-excursion
                 (beginning-of-line)
                 (when (looking-at (concat "^[ \t]*(?\\(layout\\|type\\)\\s-+"
                                           "\\(" monad--identifier-regexp "\\)"
                                           "\\_>[ \t)]*$"))
                   (list (match-string-no-properties 1)
                         (match-beginning 2)
                         (current-indentation))))))
         ;; Renamed variable to reflect it handles multiple block types
         (in-target-block (or (monad--in-layout-block-p)
                              (save-excursion
                                (catch 'found
                                  (condition-case nil
                                      (while t
                                        (up-list -1)
                                        (when (and (eq (char-after) ?\()
                                                   (save-excursion
                                                     (forward-char 1)
                                                     (skip-chars-forward " \t\n")
                                                     (looking-at "\\(?:layout\\|module\\)\\_>")))
                                          (throw 'found t)))
                                    (error nil)))))))

    ;; 1. If currently inside an empty target [] block, just jump inside it
    (if (and in-target-block
             (save-excursion
               (beginning-of-line)
               (looking-at "[ \t]*\\[[ \t]*\\][ \t)]*$")))
        (progn
          (beginning-of-line)
          (search-forward "["))

      ;; 2. Target block layout type inheritance
      (when in-target-block
        (let (prev-type target-col)
          (save-excursion
            (forward-line -1)
            (beginning-of-line)
            (when (re-search-forward "::[ \t]*\\([^]\n]+?\\)[ \t]*\\]" (line-end-position) t)
              (setq prev-type (match-string 1)
                    target-col (save-excursion
                                 (goto-char (match-beginning 0))
                                 (current-column)))))
          (when prev-type
            (save-excursion
              (beginning-of-line)
              (cond
               ((re-search-forward "\\[[ \t]*[^: \t]+[ \t]*::\\([ \t]*\\)\\][ \t)]*$" (line-end-position) t)
                (delete-region (match-beginning 1) (match-end 1))
                (goto-char (match-beginning 1))
                (insert " " prev-type))
               ((progn
                  (beginning-of-line)
                  (re-search-forward "\\[[ \t]*[^]: \t]+\\([ \t]*\\)\\][ \t)]*$" (line-end-position) t))
                (delete-region (match-beginning 1) (match-end 1))
                (goto-char (match-beginning 1))
                (insert (make-string (max 1 (- target-col (current-column))) ?\s)
                        ":: " prev-type)))))))

      ;; 3. Smart Newline Execution
      (when (and in-target-block at-target-entry-end)
        (search-forward "]" (line-end-position) t))
      (cond
       ;; Refinement type set body: split before the closing brace and start a guard.
       ((save-excursion
          (and (condition-case nil
                   (save-excursion
                     (up-list -1)
                     (eq (char-after) ?{))
                 (error nil))
               (let ((line-before-point
                      (buffer-substring-no-properties (line-beginning-position)
                                                      (point))))
                 (and (string-match-p "∈" line-before-point)
                      (not (string-match-p "^\\s-*|" line-before-point))))
               (progn
                 (skip-chars-forward " \t")
                 (eq (char-after) ?}))))
        (delete-region (point)
                       (save-excursion
                         (skip-chars-forward " \t")
                         (point)))
        (newline)
        (indent-to (save-excursion
                     (forward-line -1)
                     (current-indentation)))
        (insert "|  ")
        (backward-char))

       ;; Refinement guard line: split before the closing brace and indent continuation.
       ((save-excursion
          (and (condition-case nil
                   (save-excursion
                     (up-list -1)
                     (eq (char-after) ?{))
                 (error nil))
               (string-match-p "^\\s-*|"
                               (buffer-substring-no-properties
                                (line-beginning-position)
                                (point)))
               (progn
                 (skip-chars-forward " \t")
                 (eq (char-after) ?}))))
        (let ((indent (+ (current-indentation) 2)))
          (delete-region (point)
                         (save-excursion
                           (skip-chars-forward " \t")
                           (point)))
          (newline)
          (indent-to indent)))

       ;; Splitting immediately after a Wisp clause arrow opens its body,
       ;; even when an expression already exists to the right of point.
       ;;
       ;;   output-index ->| expression
       ;;
       ;; becomes:
       ;;
       ;;   output-index ->
       ;;     |expression
       ((and (<= paren-depth 1)
             (not in-target-block)
             (let ((left
                    (string-trim
                     (buffer-substring-no-properties
                      (line-beginning-position)
                      (point)))))
               (and (string-match-p "->[ \t]*\\'" left)
                    (not (string-match-p "^|" left)))))
        (let ((indent (current-indentation)))
          (newline)
          ;; Remove whitespace that used to separate -> from the expression.
          (delete-horizontal-space)
          (indent-to (+ indent 2))))

       ;; If not at EOL, fallback to standard newline to avoid messing up
       ;; ordinary mid-line splits.
       ((and (not at-eol)
             (not (and in-target-block at-target-entry-end)))
        (newline-and-indent))

       ;; Bare layout/type headers use the same two-space body indentation as define.
       (bare-block-header
        (pcase-let ((`(,kind ,name-start ,indent) bare-block-header))
          (monad--capitalize-initial-at name-start)
          (newline)
          (indent-to (+ indent 2))
          (pcase kind
            ("layout"
             (insert "[]")
             (backward-char))
            ("type"
             (insert "{  }")
             (backward-char 2)))))

       ;; Where opens a plain block, including inside layout blocks.
       ((string= (string-trim (buffer-substring-no-properties
                               (line-beginning-position)
                               (line-end-position)))
                 "where")
        (let ((indent (current-indentation)))
          (newline)
          (indent-to (+ indent 2))))

       ;; Pattern matching / Guard logic (only trigger if we are at top-level depth)
       ((and (<= paren-depth 1) (not in-target-block))
        (let ((line-str (string-trim (buffer-substring-no-properties (line-beginning-position) (line-end-position))))
              (indent (current-indentation)))
          (cond
           ;; Case A: Continue a pipeline at the same column.
           ((string-match-p "^|>" line-str)
            (newline)
            (indent-to indent)
            (insert "|> "))

           ;; Case A.1: Continuing a guard line (starts with |, but not |>).
           ((and (string-match-p "^|" line-str)
                 (not (string-match-p "^|>" line-str))
                 (not (string-match-p "}" line-str)))
            (newline)
            (indent-to indent)
            (insert "| "))

           ;; Case B: End of an inline guard arm.
           ((string-match-p "\\_<|\\_>.*->" line-str)
            (let ((guard-column
                   (save-excursion
                     (beginning-of-line)
                     (search-forward "|" (line-end-position) t)
                     (1- (current-column)))))
              (newline)
              (indent-to guard-column)
              (insert "| ")))

           ;; Case C: A clause ending exactly in -> opens its body.
           ((string-match-p "->[ \t]*\\'" line-str)
            (newline)
            (indent-to (+ indent 2)))

           ;; Case C.1: Completed pattern clause containing ->.
           ((string-match-p "->" line-str)
            (newline-and-indent)
            ;; Check if the first arg in the define signature is a List or [a]
            (when (save-excursion
                    (when (re-search-backward
                           "^\\s-*\\(?:(define\\|define\\)\\_>" nil t)
                      ;; Look up to 2 lines ahead to catch signatures split
                      ;; across a newline.
                      (re-search-forward
                       "::\\s-*\\(\\[.*?\\]\\|List\\b\\)"
                       (save-excursion
                         (forward-line 2)
                         (point))
                       t)))
              (insert "[]")
              (backward-char)))

           ;; Case D: Start of guards (clause head without ->)
           ((and (not (string-empty-p line-str))
                 (not (string-match-p "->" line-str))
                 (not (string-match-p "::" line-str)))
            (let ((should-guard
                   (save-excursion
                     (forward-line -1)
                     (while (and (not (bobp)) (looking-at "^\\s-*$"))
                       (forward-line -1))
                     ;; Trigger if peer line has -> OR parent define/match line has ->
                     (or (and (= (current-indentation) indent)
                              (string-match-p "->" (thing-at-point 'line t)))
                         (and (< (current-indentation) indent)
                              (looking-at "^\\s-*\\(?:(define\\|define\\|case\\|match\\)\\_>")
                              (string-match-p "->" (thing-at-point 'line t)))))))
              (if should-guard
                  (progn
                    (newline)
                    (indent-to (+ indent 2))
                    (insert "| "))
                (newline-and-indent))))

           ;; Default: normal newline
           (t (newline-and-indent)))))

       ;; 4. Fallback for Target blocks (insert [])
       (t
        (newline-and-indent)
        (when (and (or at-eol at-target-entry-end) in-target-block)
          (insert "[]")
          (backward-char)))))))


(defvar-keymap monad-unicode-map
  :doc "Keymap for inserting Unicode symbols in Monad mode."
  "o" (lambda () (interactive) (insert "∘"))
  "e" (lambda () (interactive) (insert "∈"))
  "E" (lambda () (interactive) (insert "∃"))
  "A" (lambda () (interactive) (insert "∀"))
  "p" (lambda () (interactive) (insert "π"))
  "P" (lambda () (interactive) (insert "Π"))
  "t" (lambda () (interactive) (insert "θ"))
  "T" (lambda () (interactive) (insert "Θ"))
  "u" (lambda () (interactive) (insert "∪"))
  "n" (lambda () (interactive) (insert "∩"))
  "l" (lambda () (interactive) (insert "λ"))
  "L" (lambda () (interactive) (insert "Λ"))
  "S" (lambda () (interactive) (insert "Σ"))
  "s" (lambda () (interactive) (insert "σ"))
  "d" (lambda () (interactive) (insert "Δ"))
  "a" (lambda () (interactive) (insert "α"))
  "b" (lambda () (interactive) (insert "β"))
  "g" (lambda () (interactive) (insert "γ"))
  "G" (lambda () (interactive) (insert "Γ"))
  "m" (lambda () (interactive) (insert "μ"))
  "x" (lambda () (interactive) (insert "×"))
  "*" (lambda () (interactive) (insert "×"))
  "-" (lambda () (interactive) (insert "→"))
  "_" (lambda () (interactive) (insert "↦"))
  "=" (lambda () (interactive) (insert "⇒"))
  "<" (lambda () (interactive) (insert "⟨"))
  ">" (lambda () (interactive) (insert "⟩"))
  "[" (lambda () (interactive) (progn (insert "⌜⌝") (backward-char)))
  "]" (lambda () (interactive) (insert "⌝"))
  "{" (lambda () (interactive) (progn (insert "⌞⌟") (backward-char)))
  "}" (lambda () (interactive) (insert "⌟")))



;;; Matrix literal support

(defvar-local monad--matrix-start nil
  "Marker at the beginning of the first matrix content line.")

(defvar-local monad--matrix-bottom nil
  "Marker at the beginning of the ─╯ line.")

(defun monad--matrix-update-bottom ()
  "Rewrite the ─╯ line to align with the widest content line."
  (when (and monad--matrix-start
             monad--matrix-bottom
             (marker-buffer monad--matrix-start)
             (marker-buffer monad--matrix-bottom))
    (save-excursion
      (let ((max-len 0)
            (pos (marker-position monad--matrix-start))
            (bottom (marker-position monad--matrix-bottom)))
        ;; Scan every content line between start and bottom markers
        (goto-char pos)
        (while (< (point) bottom)
          (let ((len (- (line-end-position) (line-beginning-position))))
            (when (> len max-len)
              (setq max-len len)))
          (forward-line 1))
        ;; Rewrite the bottom line
        (goto-char bottom)
        (delete-region (line-beginning-position) (line-end-position))
        (insert (make-string max-len ? ) "─╯")))))

(defun monad--matrix-post-command ()
  "Hook: update matrix bottom delimiter after any command."
  (when (and monad--matrix-start
             monad--matrix-bottom
             (marker-buffer monad--matrix-start)
             (marker-buffer monad--matrix-bottom))
    (let ((pos (point))
          (bottom (marker-position monad--matrix-bottom)))
      (if (< pos bottom)
          (monad--matrix-update-bottom)
        (set-marker monad--matrix-start nil)
        (set-marker monad--matrix-bottom nil)
        (remove-hook 'post-command-hook #'monad--matrix-post-command t)))))

(defun monad-insert-matrix ()
  "Insert a matrix literal and track the bottom delimiter automatically."
  (interactive)
  (when (markerp monad--matrix-start)  (set-marker monad--matrix-start nil))
  (when (markerp monad--matrix-bottom) (set-marker monad--matrix-bottom nil))
  (remove-hook 'post-command-hook #'monad--matrix-post-command t)
  (insert "╭─\n  \n   ─╯")
  (forward-line -1)
  (end-of-line)
  (setq monad--matrix-start (copy-marker (line-beginning-position) nil))
  (save-excursion
    (forward-line 1)
    (setq monad--matrix-bottom (copy-marker (line-beginning-position) nil)))
  (run-with-timer 0 nil
                  (lambda ()
                    (add-hook 'post-command-hook #'monad--matrix-post-command nil t))))

;;; Fraction literal editor

(defconst monad--fraction-rule-char #x2500
  "Character used for Monad fraction rules.")

(defvar-local monad--fraction-rail nil
  "Marker at the start of the active fraction rule line.")

(defvar-local monad--fraction-overlay nil
  "Overlay covering the active fraction editor.")

(defvar-local monad--fraction-field 'top
  "Current active fraction field.  Either `top' or `bottom'.")

(defvar-local monad--fraction-updating nil
  "Non-nil while the active fraction editor is rerendering.")

(defun monad--fraction-active-p ()
  "Return non-nil when there is an active fraction editor."
  (and (markerp monad--fraction-rail)
       (marker-buffer monad--fraction-rail)))

(defun monad--fraction-rule (width)
  "Return a fraction rule string of WIDTH rule characters."
  (make-string (max 1 width) monad--fraction-rule-char))

(defun monad--fraction-rule-line-p ()
  "Return non-nil when the current line is a fraction rule line."
  (save-excursion
    (beginning-of-line)
    (skip-chars-forward " \t")
    (let ((start (point)))
      (while (eq (char-after) monad--fraction-rule-char)
        (forward-char 1))
      (and (> (point) start)
           (progn
             (skip-chars-forward " \t")
             (eolp))))))

(defun monad--fraction-rule-column-at (rail)
  "Return the display column of the fraction rule at RAIL."
  (save-excursion
    (goto-char rail)
    (if (eq (char-after) monad--fraction-rule-char)
        (current-column)
      (current-indentation))))

(defun monad--fraction-context-at-point ()
  "Return fraction context at point, or nil.
The returned plist has :rail, :col, and :field.  :field is nil when point
is on the rule line itself."
  (or
   (when (and (monad--fraction-active-p)
              (overlayp monad--fraction-overlay)
              (overlay-buffer monad--fraction-overlay)
              (>= (point) (overlay-start monad--fraction-overlay))
              (<= (point) (overlay-end monad--fraction-overlay)))
     (let* ((rail (marker-position monad--fraction-rail))
            (rail-line (line-number-at-pos rail))
            (here-line (line-number-at-pos (point)))
            (field (cond
                    ((= here-line (1- rail-line)) 'top)
                    ((= here-line (1+ rail-line)) 'bottom)
                    ((= here-line rail-line) nil))))
       (list :rail rail
             :col (monad--fraction-rule-column-at rail)
             :field field)))
   (let (rail field)
     (save-excursion
       (beginning-of-line)
       (cond
        ((monad--fraction-rule-line-p)
         (setq rail (line-beginning-position)
               field nil))
        ((save-excursion
           (forward-line -1)
           (monad--fraction-rule-line-p))
         (forward-line -1)
         (setq rail (line-beginning-position)
               field 'bottom))
        ((save-excursion
           (forward-line 1)
           (monad--fraction-rule-line-p))
         (forward-line 1)
         (setq rail (line-beginning-position)
               field 'top))))
     (when rail
       (list :rail rail
             :col (monad--fraction-rule-column-at rail)
             :field field)))))

(defun monad--fraction-start-at (rail &optional field)
  "Make the fraction whose rule starts at RAIL active.
FIELD remembers the field point is currently editing."
  (monad-fraction-finish)
  (setq monad--fraction-rail (copy-marker rail nil)
        monad--fraction-field (or field 'top))
  (monad--fraction-update-overlay)
  (add-hook 'post-command-hook #'monad--fraction-post-command nil t)
  t)

(defun monad--fraction-activate-at-point ()
  "Activate the fraction under point, if point is over one."
  (let* ((ctx (monad--fraction-context-at-point))
         (rail (plist-get ctx :rail))
         (field (plist-get ctx :field)))
    (when ctx
      (if (and (monad--fraction-active-p)
               (= (marker-position monad--fraction-rail) rail))
          (progn
            (when field
              (setq monad--fraction-field field))
            (monad--fraction-update-overlay))
        (monad--fraction-start-at rail field))
      t)))

(defun monad--fraction-center (text width)
  "Return TEXT centered inside WIDTH display columns."
  (let* ((text-width (string-width text))
         (pad (max 0 (- width text-width)))
         (left (/ pad 2))
         (right (- pad left)))
    (concat (make-string left ?\s)
            text
            (make-string right ?\s))))

(defun monad--fraction-line-start (offset)
  "Return the start position of fraction line OFFSET from the rule line."
  (save-excursion
    (goto-char (marker-position monad--fraction-rail))
    (forward-line offset)
    (line-beginning-position)))

(defun monad--fraction-read-line (offset col)
  "Read and trim the fraction line OFFSET starting at display column COL."
  (save-excursion
    (goto-char (monad--fraction-line-start offset))
    (move-to-column col t)
    (string-trim
     (buffer-substring-no-properties (point) (line-end-position)))))

(defun monad--fraction-current-field ()
  "Return the fraction field containing point, or the remembered field."
  (let* ((ctx (monad--fraction-context-at-point))
         (field (plist-get ctx :field)))
    (or field monad--fraction-field 'top)))

(defun monad--fraction-point-index (field col text)
  "Return point index inside FIELD content at display column COL in TEXT."
  (if (not (eq field (monad--fraction-current-field)))
      (length text)
    (save-excursion
      (let ((target (point)))
        (goto-char (marker-position monad--fraction-rail))
        (forward-line (if (eq field 'top) -1 1))
        (move-to-column col t)
        (let* ((start (point))
               (raw (buffer-substring-no-properties start (line-end-position)))
               (lead (if (string-match "\\`[ \t]*" raw)
                         (match-end 0)
                       0))
               (idx (- target start lead)))
          (max 0 (min (length text) idx)))))))

(defun monad--fraction-replace-tail (offset col text)
  "Replace fraction line OFFSET from display column COL with TEXT."
  (goto-char (marker-position monad--fraction-rail))
  (forward-line offset)
  (move-to-column col t)
  (delete-region (point) (line-end-position))
  (insert text))

(defun monad--fraction-update-overlay ()
  "Update the active fraction overlay."
  (when (monad--fraction-active-p)
    (let ((start (monad--fraction-line-start -1))
          (end (save-excursion
                 (goto-char (monad--fraction-line-start 1))
                 (line-end-position))))
      (unless (overlayp monad--fraction-overlay)
        (setq monad--fraction-overlay (make-overlay start end nil nil nil)))
      (move-overlay monad--fraction-overlay start end)
      (overlay-put monad--fraction-overlay 'priority 1001))))

(defun monad--fraction-point-in-block-p ()
  "Return non-nil when point is inside the active fraction block."
  (and (overlayp monad--fraction-overlay)
       (overlay-buffer monad--fraction-overlay)
       (>= (point) (overlay-start monad--fraction-overlay))
       (<= (point) (overlay-end monad--fraction-overlay))))

(defun monad--fraction-goto-field (field index top bottom width col)
  "Move point to FIELD at INDEX using TOP, BOTTOM, WIDTH, and COL."
  (let* ((text (if (eq field 'top) top bottom))
         (offset (if (eq field 'top) -1 1))
         (left (/ (max 0 (- width (string-width text))) 2))
         (idx (max 0 (min (length text) index))))
    (goto-char (marker-position monad--fraction-rail))
    (forward-line offset)
    (move-to-column (+ col left idx) t)))

(defun monad--fraction-field-bounds (field col)
  "Return the content bounds of FIELD at display column COL."
  (let ((offset (if (eq field 'top) -1 1)))
    (save-excursion
      (goto-char (marker-position monad--fraction-rail))
      (forward-line offset)
      (move-to-column col t)
      (let ((raw-start (point))
            (raw-end (line-end-position)))
        (skip-chars-forward " \t" raw-end)
        (let ((content-start (point)))
          (if (= content-start raw-end)
              (cons raw-start raw-start)
            (goto-char raw-end)
            (skip-chars-backward " \t" content-start)
            (cons content-start (point))))))))

(defun monad--fraction-select-field (field col)
  "Select FIELD contents at COL, or place point at its start when it is empty."
  (let* ((bounds (monad--fraction-field-bounds field col))
         (beg (car bounds))
         (end (cdr bounds)))
    (goto-char beg)
    (when (< beg end)
      (push-mark end t t))))

(defun monad--fraction-one-line-text (text)
  "Return TEXT as one trimmed line."
  (string-trim
   (replace-regexp-in-string "[\n\r]+" " " text)))

(defun monad--fraction-insert-block-at-point (top col target-field)
  "Insert a fraction block using TOP and COL, then select TARGET-FIELD."
  (let ((width (+ 2 (max 1 (string-width top))))
        rail)
    (insert top
            "\n" (make-string col ?\s)
            (monad--fraction-rule width)
            "\n" (make-string col ?\s))
    (forward-line -1)
    (move-to-column col t)
    (setq rail (line-beginning-position))
    (monad--fraction-start-at rail target-field)
    (monad--fraction-render target-field 0)
    (monad--fraction-select-field target-field col)))

(defun monad--fraction-render (&optional force-field force-index)
  "Render the active fraction, optionally forcing FORCE-FIELD and FORCE-INDEX."
  (when (and (monad--fraction-active-p)
             (not monad--fraction-updating))
    (let* ((col (monad--fraction-rule-column-at
                 (marker-position monad--fraction-rail)))
           (current-field (monad--fraction-current-field))
           (field (or force-field current-field))
           (top (monad--fraction-read-line -1 col))
           (bottom (monad--fraction-read-line 1 col))
           (width (+ 2 (max 1 (string-width top) (string-width bottom))))
           (index (or force-index
                      (monad--fraction-point-index
                       field col (if (eq field 'top) top bottom)))))
      (setq monad--fraction-field field)
      (let ((monad--fraction-updating t)
            (inhibit-modification-hooks t))
        (save-excursion
          (monad--fraction-replace-tail -1 col
                                        (monad--fraction-center top width))
          (goto-char (marker-position monad--fraction-rail))
          (move-to-column col t)
          (delete-region (point) (line-end-position))
          (insert (monad--fraction-rule width))
          (monad--fraction-replace-tail 1 col
                                        (monad--fraction-center bottom width)))
        (monad--fraction-update-overlay)
        (monad--fraction-goto-field field index top bottom width col)))))

(defun monad-fraction-finish ()
  "Finish the active fraction editor."
  (interactive)
  (remove-hook 'post-command-hook #'monad--fraction-post-command t)
  (when (overlayp monad--fraction-overlay)
    (delete-overlay monad--fraction-overlay))
  (when (markerp monad--fraction-rail)
    (set-marker monad--fraction-rail nil))
  (setq monad--fraction-overlay nil
        monad--fraction-field 'top
        monad--fraction-updating nil))

(defun monad--fraction-post-command ()
  "Hook: keep the active fraction centered and resized."
  (when (and (monad--fraction-active-p)
             (not monad--fraction-updating))
    (condition-case nil
        (if (monad--fraction-point-in-block-p)
            (monad--fraction-render)
          (monad-fraction-finish))
      (error
       (monad-fraction-finish)))))

(defun monad-fraction-toggle-field ()
  "Switch between the top and bottom fields of the fraction under point."
  (interactive)
  (if (monad--fraction-activate-at-point)
      (let* ((col (monad--fraction-rule-column-at
                   (marker-position monad--fraction-rail)))
             (from (monad--fraction-current-field))
             (target (if (eq from 'top) 'bottom 'top)))
        (setq monad--fraction-field target)
        (monad--fraction-render target 0)
        (setq col (monad--fraction-rule-column-at
                   (marker-position monad--fraction-rail)))
        (monad--fraction-select-field target col))
    (indent-for-tab-command)))

(defvar-local monad--drawer-overlays nil
  "Overlays currently hiding Monad drawer bodies.")

(defun monad--drawer-marker-at-line ()
  "Return (NAME INDENT BOL) when the current line is a Monad drawer marker.

A drawer marker is a line containing only:

  :name:

with optional indentation and trailing whitespace."
  (save-excursion
    (beginning-of-line)
    (when (looking-at "^[ \t]*:\\([^:\n]+\\):[ \t]*$")
      (let ((name (match-string-no-properties 1))
            (pos  (match-beginning 1)))
        (when (monad--font-lock-code-position-p pos)
          (list name
                (current-indentation)
                (line-beginning-position)))))))

(defun monad--drawer-bounds-at-line ()
  "Return bounds of the Monad drawer whose marker is on the current line.

The result is:

  (OPEN BODY-START CLOSE)

OPEN is the beginning of the opening marker line.
BODY-START is the beginning of the first line inside the drawer.
CLOSE is the beginning of the closing marker line.

Matching markers must have the same name and indentation."
  (when-let* ((marker (monad--drawer-marker-at-line)))
    (let* ((name   (nth 0 marker))
           (indent (nth 1 marker))
           (here   (nth 2 marker))
           (regexp
            (format "^[ \t]*:%s:[ \t]*$"
                    (regexp-quote name)))
           positions)
      (save-excursion
        (goto-char (point-min))
        (while (re-search-forward regexp nil t)
          (goto-char (match-beginning 0))
          (when (and (= (current-indentation) indent)
                     (monad--font-lock-code-position-p
                      (save-excursion
                        (back-to-indentation)
                        (1+ (point)))))
            (push (line-beginning-position) positions))
          (forward-line 1)))

      (setq positions (nreverse positions))

      (when-let* ((index (cl-position here positions :test #'=)))
        (let* ((opening-p (zerop (% index 2)))
               (open
                (if opening-p
                    (nth index positions)
                  (nth (1- index) positions)))
               (close
                (if opening-p
                    (nth (1+ index) positions)
                  (nth index positions))))
          (when (and open close)
            (list
             open
             (save-excursion
               (goto-char open)
               (forward-line 1)
               (point))
             close)))))))

(defun monad--drawer-overlay-for-open (open)
  "Return the active drawer overlay beginning at OPEN, or nil."
  (setq monad--drawer-overlays
        (cl-delete-if-not #'overlay-buffer monad--drawer-overlays))
  (cl-find-if
   (lambda (overlay)
     (equal (overlay-get overlay 'monad-drawer-open) open))
   monad--drawer-overlays))

(defun monad--drawer-toggle-at-point ()
  "Toggle the Monad drawer on the current line.

Return non-nil whenever the current line is a drawer marker, so TAB
never falls through to indentation on drawer delimiters."
  (when (monad--drawer-marker-at-line)
    (if-let* ((bounds (monad--drawer-bounds-at-line)))
        (pcase-let ((`(,open ,body-start ,close) bounds))
          (if-let* ((overlay (monad--drawer-overlay-for-open open)))
              (progn
                (delete-overlay overlay)
                (setq monad--drawer-overlays
                      (delq overlay monad--drawer-overlays))
                (message "DRAWER SHOWN"))
            (add-to-invisibility-spec 'monad-drawer)
            (let ((overlay (make-overlay body-start close)))
              (overlay-put overlay 'invisible 'monad-drawer)
              (overlay-put overlay 'monad-drawer-open open)
              (overlay-put overlay 'isearch-open-invisible
                           #'delete-overlay)
              (push overlay monad--drawer-overlays)
              (message "DRAWER HIDDEN"))))
      ;; It still is a drawer-looking delimiter.  Never indent it merely
      ;; because its mate is temporarily missing.
      (message "Unmatched Monad drawer"))
    t))

(defun monad-tab ()
  "Cycle drawers, switch fraction fields, or indent normally.

On a Monad drawer delimiter such as `:tests:', TAB toggles visibility
of everything between the matching delimiters without changing
indentation."
  (interactive)
  (cond
   ((monad--fraction-activate-at-point)
    (monad-fraction-toggle-field))
   ((monad--drawer-toggle-at-point))
   (t
    (indent-for-tab-command))))

(defun monad--delete-pending-type-arrow-before-newline ()
  "Delete a trailing pending type arrow before inserting a newline."
  (let ((line-beg (line-beginning-position))
        (line-end (line-end-position))
        delete-beg)
    (when (and (save-excursion
                 (beginning-of-line)
                 (looking-at-p
                  (concat "^[ \t]*\\(?:define\\|method\\)\\s-+"
                          monad--identifier-regexp
                          "\\s-+::")))
               (save-excursion
                 (skip-chars-forward " \t" line-end)
                 (= (point) line-end)))
      (save-excursion
        (goto-char line-end)
        (skip-chars-backward " \t" line-beg)
        (when (and (>= (- (point) line-beg) 2)
                   (string= (buffer-substring-no-properties
                             (- (point) 2)
                             (point))
                            "->"))
          (goto-char (- (point) 2))
          (skip-chars-backward " \t" line-beg)
          (setq delete-beg (point))))
      (when delete-beg
        (delete-region delete-beg line-end)
        (delete-horizontal-space)
        t))))

(defun monad-ret ()
  "Insert a Monad newline.
When point is over the top field of a fraction, move to the bottom
field.  When point is on a guard rail line, insert a new guard branch.
When point is in a leading box comment before a Wisp define or method,
continue the box comment with `│  '.
When a Wisp type signature ends with a pending arrow, remove it first."
  (interactive)
  (cond
   ((monad--fraction-activate-at-point)
    (if (eq (monad--fraction-current-field) 'top)
        (let ((col (monad--fraction-rule-column-at
                    (marker-position monad--fraction-rail))))
          (setq monad--fraction-field 'bottom)
          (monad--fraction-render 'bottom 0)
          (monad--fraction-select-field 'bottom col))
      (monad-fraction-finish)
      (monad-newline)))
   ((monad--guard-rail-ret))
   ((and (eolp)
         (save-excursion
           (beginning-of-line)
           (and
            (looking-at-p
             "^[ \t]*\\(?:╭─\\|│\\)\\(?:[ \t].*\\)?$")
            (progn
              (forward-line 1)
              (looking-at-p
               "^[ \t]*\\(?:define\\|method\\)\\s-+")))))
    (let ((column
           (save-excursion
             (back-to-indentation)
             (current-column))))
      (newline)
      (indent-to column)
      (insert "│  ")))
   (t
    (monad--delete-pending-type-arrow-before-newline)
    (monad-newline))))

(defun monad-insert-fraction ()
  "Insert or activate a temporary editable Unicode fraction literal.
With an active region, use the region as the numerator.  Without a
region, use the current line when it has text, otherwise create an empty
fraction.  TAB switches fields and selects the destination field."
  (interactive)
  (cond
   ((monad--fraction-activate-at-point)
    (let ((col (monad--fraction-rule-column-at
                (marker-position monad--fraction-rail)))
          (field (monad--fraction-current-field)))
      (monad--fraction-render field 0)
      (monad--fraction-select-field field col)))
   ((use-region-p)
    (let* ((beg (region-beginning))
           (end (region-end))
           (top (monad--fraction-one-line-text
                 (buffer-substring-no-properties beg end)))
           (col (save-excursion
                  (goto-char beg)
                  (current-column))))
      (delete-region beg end)
      (goto-char beg)
      (monad--fraction-insert-block-at-point top col 'bottom)))
   (t
    (monad-fraction-finish)
    (let* ((line-beg (line-beginning-position))
           (line-end (line-end-position))
           (line-raw (buffer-substring-no-properties line-beg line-end))
           (line-text (monad--fraction-one-line-text line-raw))
           (has-top (not (string-empty-p line-text)))
           (col (if has-top (current-indentation) (current-column))))
      (delete-region line-beg line-end)
      (goto-char line-beg)
      (indent-to col)
      (monad--fraction-insert-block-at-point
       (if has-top line-text "")
       col
       (if has-top 'bottom 'top))))))

(defun monad--guard-bar-code-position-p (pos line-depth)
  "Return non-nil when POS is a real guard bar at LINE-DEPTH."
  (let ((state (monad--syntax-ppss-at pos)))
    (and (= (car state) line-depth)
         (not (nth 3 state))
         (not (nth 4 state)))))

(defun monad--guard-bar-before-point ()
  "Return the nearest real guard bar before point on this line."
  (save-excursion
    (let ((end (point))
          (depth (car (monad--syntax-ppss-at (line-beginning-position))))
          bar)
      (goto-char (line-beginning-position))
      (while (search-forward "|" end t)
        (let ((pos (1- (point))))
          (when (monad--guard-bar-code-position-p pos depth)
            (setq bar pos))))
      bar)))

(defun monad--guard-bar-at-point-p (square-depth)
  "Return non-nil when point is on a real guard bar at SQUARE-DEPTH."
  (and (eq (char-after) ?|)
       (= square-depth 0)
       (let ((prev (char-before))
             (next (char-after (1+ (point)))))
         (and (or (not prev) (memq prev '(?\s ?\t ?\n)))
              (or (not next) (memq next '(?\s ?\t ?\n)))))))

(defun monad--guard-token-end-at-point (square-depth limit)
  "Return the end of a token at point with SQUARE-DEPTH, before LIMIT."
  (let ((pos (point)))
    (cond
     ;; Pipeline operator.
     ((and (= square-depth 0)
           (looking-at-p "|>"))
      (+ pos 2))

     ;; Ordinary guard bar.
     ((monad--guard-bar-at-point-p square-depth)
      (1+ pos))

     ;; Unicode guard rails.
     ((and (= square-depth 0)
           (looking-at-p (regexp-quote monad--guard-rail-entry)))
      (+ pos (length monad--guard-rail-entry)))
     ((and (= square-depth 0)
           (looking-at-p (regexp-quote monad--guard-rail-branch)))
      (+ pos (length monad--guard-rail-branch)))
     ((and (= square-depth 0)
           (looking-at-p (regexp-quote monad--guard-rail-hanging)))
      (+ pos (length monad--guard-rail-hanging)))
     ((and (= square-depth 0)
           (looking-at-p (monad--guard-fallback-regexp)))
      (save-excursion
        (re-search-forward (monad--guard-fallback-regexp) limit t)
        (point))))))

(defun monad--guard-target-left-of-point ()
  "Return the position after the nearest guard token left of point."
  (let ((limit (point))
        (square-depth 0)
        target)
    (save-excursion
      (goto-char (line-beginning-position))
      (while (< (point) limit)
        (let ((ch (char-after))
              token-end)
          (cond
           ((eq ch ?\[)
            (setq square-depth (1+ square-depth)))
           ((eq ch ?\])
            (setq square-depth (max 0 (1- square-depth))))
           ((setq token-end (monad--guard-token-end-at-point square-depth limit))
            (setq target
                  (save-excursion
                    (goto-char token-end)
                    (skip-chars-forward " \t" limit)
                    (point))))))
        (forward-char 1)))
    (and target (< target limit) target)))

(defun monad--guard-target-right-of-point ()
  "Return the position after the first guard token right of point."
  (let ((origin (point))
        (limit (line-end-position))
        (square-depth 0)
        target)
    (save-excursion
      (goto-char (line-beginning-position))
      (while (and (< (point) limit)
                  (not target))
        (let ((ch (char-after))
              token-end)
          (cond
           ((eq ch ?\[)
            (setq square-depth (1+ square-depth)))
           ((eq ch ?\])
            (setq square-depth (max 0 (1- square-depth))))
           ((setq token-end (monad--guard-token-end-at-point square-depth limit))
            (let ((candidate
                   (save-excursion
                     (goto-char token-end)
                     (skip-chars-forward " \t" limit)
                     (point))))
              (when (> candidate origin)
                (setq target candidate))))))
        (forward-char 1)))
    target))

(defun monad-beginning-of-line (&optional arg)
  "Move by ARG lines, stopping after a guard or pipeline token when present."
  (interactive "^p")
  (let ((n (or arg 1)))
    (if (= n 1)
        (let ((target (monad--guard-target-left-of-point)))
          (if target
              (goto-char target)
            (move-beginning-of-line 1)))
      (move-beginning-of-line n))))

(defun monad-end-of-line (&optional arg)
  "Move by ARG lines, stopping after a guard or pipeline token when present."
  (interactive "^p")
  (let ((n (or arg 1)))
    (if (= n 1)
        (let ((target (monad--guard-target-right-of-point)))
          (if target
              (goto-char target)
            (move-end-of-line 1)))
      (move-end-of-line n))))

(defvar-keymap monad-mode-map
  :doc "Keymap for Monad mode."
  :parent lisp-mode-shared-map
  "C-a" #'monad-beginning-of-line
  "C-e" #'monad-end-of-line
  "C-o" #'monad-open-line
  "RET" #'monad-ret
  "S-<return>" #'monad-shift-ret
  "|" #'monad-pipe
  "M-|" #'monad-hanging-pipe
  "M-g k" #'monad-goto-next-keyword
  "h" #'monad-paren-h
  "j" #'monad-guard-j
  "k" #'monad-guard-k
  "l" #'monad-paren-l
  "s" #'monad-paren-s
  "J" #'monad-guard-shift-j
  "K" #'monad-guard-shift-k
  "TAB" #'monad-tab
  "<tab>" #'monad-tab
  "DEL" #'monad-backward-delete-char-untabify
  "<backspace>" #'monad-backward-delete-char-untabify
  ":" #'monad-colon
  "e" (monad-insert-or "e" 'monad-repl-eval-region)
  "\\" #'monad-insert-lambda
  "C-c C-d" #'monad-show-docstring
  "C-c C-\\" #'monad-input-toggle
  "C-c TAB" #'monad-indent-cycle-indent
  "C-c <backtab>" #'monad-indent-cycle-indent-reverse
  "C-c C-f" #'monad-insert-fraction
  "C-c c" #'monad-guardify
  "C-c m" #'monad-insert-matrix
  "C-c C-c" #'monad-compile-and-run
  "C-c t" #'monad-compile-and-run-tests
  "M-g t" #'monad-goto-tests
  "M-g m" #'monad-goto-module
  "M-," #'monad-xref-go-back
  "M-;" #'monad-comment-dwim
  "C-x /" monad-unicode-map)

(define-key monad-mode-map [remap open-line] #'monad-open-line)

;;;###autoload
(define-derived-mode monad-mode prog-mode "Monad"
  "Major mode for editing Monad code.
\\{monad-mode-map}"
  (monad-mode-variables)
  (when (featurep 'monad-repl)
    (monad-repl-setup-keys)))

;; Indentation rules
(put 'lambda 'scheme-indent-function 1)
(put 'match 'scheme-indent-function 1)
(put 'layout 'scheme-indent-function 1)
(put 'let 'scheme-indent-function 1)
(put 'let* 'scheme-indent-function 1)
(put 'letrec 'scheme-indent-function 1)
(put 'begin 'scheme-indent-function 0)
(put 'do 'scheme-indent-function 2)
(put 'when 'scheme-indent-function 1)
(put 'unless 'scheme-indent-function 1)
(put 'asm 'scheme-indent-function 0)

;;;###autoload
(add-to-list 'auto-mode-alist '("\\.mon\\'" . monad-mode))


(provide 'monad-mode)
;;; monad-mode.el ends here
