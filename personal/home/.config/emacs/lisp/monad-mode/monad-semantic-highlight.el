;;; monad-semantic-highlight.el --- Compiler-driven Monad semantic faces -*- lexical-binding: t; -*-
;; SPDX-License-Identifier: MIT
;; Adapted from Agda 2.8.0.2 agda2-highlight.el (MIT).

;;; Commentary:

;; Compiler-driven semantic highlighting for Monad.  The compiler will
;; provide source ranges with semantic categories; this package applies
;; precisely those ranges and never claims that font-lock parsed them.

;;; Code:

;;; Customization

(require 'monad-annotation)
(require 'font-lock)

(defgroup monad-semantic-highlight nil
  "Semantic highlighting for Monad."
  :group 'monad)

(defcustom monad-semantic-highlight-level 'non-interactive
  "How much syntax highlighting should be produced?
Interactive highlighting includes highlighting of the expression
that is currently being type-checked."
  :type '(choice
          (const :tag "None"            none)
          (const :tag "Non-interactive" non-interactive)
          (const :tag "Interactive"     interactive))
  :group 'monad-semantic-highlight)

(defun monad-semantic-highlight-level nil
  "Return the active semantic highlight level as a compiler-style string."
  (cond ((equal monad-semantic-highlight-level 'none)            "None")
        ((equal monad-semantic-highlight-level 'non-interactive) "NonInteractive")
        ((equal monad-semantic-highlight-level 'interactive)     "Interactive")
        (t                                              "None")))

;;; Configurable Face Schemes

(defun monad-semantic-highlight-set-face-attribute (face attrs)
  "Reset (globally) all attributes of the face FACE according to ATTRS.
If the face does not exist, then it is created first."
  (make-face face)
  (set-face-attribute face nil
                      :family         'unspecified
                      :width          'unspecified
                      :height         'unspecified
                      :weight         'unspecified
                      :slant          'unspecified
                      :foreground     'unspecified
                      :background     'unspecified
                      :inverse-video  'unspecified
                      :stipple        'unspecified
                      :underline      'unspecified
                      :overline       'unspecified
                      :strike-through 'unspecified
                      :inherit        'unspecified
                      :box            'unspecified
                      :font           'unspecified)
  (apply #'set-face-attribute face nil attrs))

(defun monad-semantic-highlight-set-faces (variable group)
  "Set all Monad semantic faces according to GROUP.
Also sets the default value of VARIABLE to GROUP."
  (set-default variable group)
  (mapc (lambda (face-and-attrs)
          (monad-semantic-highlight-set-face-attribute
           (car face-and-attrs) (cdr face-and-attrs)))
        (cond
         ((equal group 'conor)
          '((monad-semantic-highlight-keyword-face
             :bold t)
            (monad-semantic-highlight-string-face
             :foreground "firebrick3")
            (monad-semantic-highlight-number-face
             :foreground "firebrick3")
            (monad-semantic-highlight-symbol-face
             :foreground "grey25")
            (monad-semantic-highlight-primitive-type-face
             :foreground "medium blue")
            (monad-semantic-highlight-bound-variable-face
             :foreground "purple")
            (monad-semantic-highlight-generalizable-variable-face
             :foreground "purple")
            (monad-semantic-highlight-inductive-constructor-face
             :foreground "firebrick3")
            (monad-semantic-highlight-coinductive-constructor-face
             :foreground "firebrick3")
            (monad-semantic-highlight-datatype-face
             :foreground "medium blue")
            (monad-semantic-highlight-field-face
             :foreground "deeppink")
            (monad-semantic-highlight-function-face
             :foreground "darkgreen")
            (monad-semantic-highlight-module-face
             :foreground "medium blue")
            (monad-semantic-highlight-postulate-face
             :foreground "darkgreen")
            (monad-semantic-highlight-primitive-face
             :foreground "darkgreen")
            (monad-semantic-highlight-macro-face
             :foreground "aquamarine4")
            (monad-semantic-highlight-record-face
             :foreground "medium blue")
            (monad-semantic-highlight-dotted-face)
            (monad-semantic-highlight-error-face
             :foreground "red"
             :underline t)
            (monad-semantic-highlight-error-warning-face
             :background "light coral"
             :underline t)
            (monad-semantic-highlight-unsolved-meta-face
             :foreground "black"
             :background "yellow")
            (monad-semantic-highlight-unsolved-constraint-face
             :foreground "black"
             :background "yellow")
            (monad-semantic-highlight-termination-problem-face
             :foreground "black"
             :background "light salmon")
            (monad-semantic-highlight-positivity-problem-face
             :foreground "black"
             :background "peru")
            (monad-semantic-highlight-incomplete-pattern-face
             :foreground "black"
             :background "purple")
            (monad-semantic-highlight-typechecks-face
             :foreground "black"
             :background "light blue")))
         ((equal group 'default-faces)
          (list (cons 'monad-semantic-highlight-keyword-face
                      (list :inherit 'font-lock-keyword-face))
                (cons 'monad-semantic-highlight-string-face
                      (list :inherit 'font-lock-string-face))
                (cons 'monad-semantic-highlight-number-face
                      (list :inherit 'font-lock-constant-face))
                (cons 'monad-semantic-highlight-symbol-face
                      (list :inherit 'font-lock-keyword-face))
                (cons 'monad-semantic-highlight-primitive-type-face
                      (list :inherit 'font-lock-keyword-face))
                (cons 'monad-semantic-highlight-bound-variable-face
                      (list :inherit 'font-lock-variable-name-face))
                (cons 'monad-semantic-highlight-generalizable-variable-face
                      (list :inherit 'font-lock-variable-name-face))
                (cons 'monad-semantic-highlight-inductive-constructor-face
                      (list :inherit 'font-lock-type-face))
                (cons 'monad-semantic-highlight-coinductive-constructor-face
                      (list :inherit 'font-lock-type-face))
                (cons 'monad-semantic-highlight-datatype-face
                      (list :inherit 'font-lock-type-face))
                (cons 'monad-semantic-highlight-field-face
                      (list :inherit 'font-lock-variable-name-face))
                (cons 'monad-semantic-highlight-function-face
                      (list :inherit 'font-lock-function-name-face))
                (cons 'monad-semantic-highlight-module-face
                      (list :inherit 'font-lock-type-face))
                (cons 'monad-semantic-highlight-postulate-face
                      (list :inherit 'font-lock-type-face))
                (cons 'monad-semantic-highlight-primitive-face
                      (list :inherit 'font-lock-constant-face))
                (cons 'monad-semantic-highlight-macro-face
                      (list :inherit 'font-lock-function-name-face))
                (cons 'monad-semantic-highlight-record-face
                      (list :inherit 'font-lock-variable-name-face))
                (cons 'monad-semantic-highlight-dotted-face
                      (list :inherit 'font-lock-variable-name-face))
                (cons 'monad-semantic-highlight-operator-face
                      (list :inherit 'font-lock-function-name-face))
                (cons 'monad-semantic-highlight-error-face
                      (list :inherit 'font-lock-warning-face))
                (cons 'monad-semantic-highlight-typechecks-face
                      (list :inherit 'font-lock-type-face))
                (cons 'monad-semantic-highlight-typechecking-face
                      (list :inherit 'font-lock-preprocessor-face)))))))

;;; Semantic Faces

(defcustom monad-semantic-highlight-face-groups nil
  "Colour scheme used in Monad buffers.
Changes to this variable may not take full effect until you have
restarted Emacs.  Note also that if you are using the
default-faces option and change your colour theme, then the
changes may not take effect in Monad buffers until you have
restarted Emacs."
  :type '(choice
          (const :tag "Use the settings in the \"Monad Semantic Faces\" subgroup." nil)
          (const :tag "Use an approximation of Conor McBride's colour scheme."
                 conor)
          (const :tag "Use simplified highlighting and default font-lock faces."
                 default-faces))
  :group 'monad-semantic-highlight
  :set 'monad-semantic-highlight-set-faces)

(defgroup monad-semantic-highlight-faces nil
  "Faces used to highlight Monad code.
If `monad-semantic-highlight-face-groups' is nil."
  :group 'monad-semantic-highlight)

(defface monad-semantic-highlight-keyword-face
  '((((background light))
     (:foreground "DarkOrange3"))
    (((background dark))
     (:foreground "#FF9932")))
  "The face used for keywords."
  :group 'monad-semantic-highlight-faces)

(defface monad-semantic-highlight-string-face
  '((((background light))
     (:foreground "firebrick"))
    (((background dark))
     (:foreground "#DD4D4D")))
  "The face used for strings."
  :group 'monad-semantic-highlight-faces)

(defface monad-semantic-highlight-number-face
  '((((background light))
     (:foreground "purple"))
    (((background dark))
     (:foreground "#9010E0")))
  "The face used for numbers."
  :group 'monad-semantic-highlight-faces)

(defface monad-semantic-highlight-symbol-face
  '((((background light))
     (:foreground "gray25"))
    (((background dark))
     (:foreground "gray75")))
  "The face used for symbols like forall, =, ->, etc."
  :group 'monad-semantic-highlight-faces)

(defface monad-semantic-highlight-primitive-type-face
  '((((background light))
     (:foreground "medium blue"))
    (((background dark))
     (:foreground "#8080FF")))
  "The face used for primitive types (like Set and Prop)."
  :group 'monad-semantic-highlight-faces)

(defface monad-semantic-highlight-bound-variable-face
  '((t nil))
  "The face used for bound variables."
  :group 'monad-semantic-highlight-faces)

(defface monad-semantic-highlight-generalizable-variable-face
  '((t nil))
  "The face used for generalizable variables."
  :group 'monad-semantic-highlight-faces)

(defface monad-semantic-highlight-inductive-constructor-face
  '((((background light))
     :foreground "green4")
    (((background dark))
     :foreground "#29CC29"))
  "The face used for inductive constructors."
  :group 'monad-semantic-highlight-faces)

(defface monad-semantic-highlight-coinductive-constructor-face
  '((((background light))
     :foreground "gold4")
    (((background dark))
     :foreground "#FFEA75"))
  "The face used for coinductive constructors."
  :group 'monad-semantic-highlight-faces)

(defface monad-semantic-highlight-datatype-face
  '((((background light))
     (:foreground "medium blue"))
    (((background dark))
     (:foreground "#8080FF")))
  "The face used for datatypes."
  :group 'monad-semantic-highlight-faces)

(defface monad-semantic-highlight-field-face
  '((((background light))
     (:foreground "DeepPink2"))
    (((background dark))
     (:foreground "#F570B7")))
  "The face used for record fields."
  :group 'monad-semantic-highlight-faces)

(defface monad-semantic-highlight-function-face
  '((((background light))
     (:foreground "medium blue"))
    (((background dark))
     (:foreground "#8080FF")))
  "The face used for functions."
  :group 'monad-semantic-highlight-faces)

(defface monad-semantic-highlight-module-face
  '((((background light))
     (:foreground "purple"))
    (((background dark))
     (:foreground "#CD80FF")))
  "The face used for module names."
  :group 'monad-semantic-highlight-faces)

(defface monad-semantic-highlight-postulate-face
  '((((background light))
     (:foreground "medium blue"))
    (((background dark))
     (:foreground "#8080FF")))
  "The face used for postulates."
  :group 'monad-semantic-highlight-faces)

(defface monad-semantic-highlight-pragma-face
  '((t nil))
  "The face used for (some text in) pragmas."
  :group 'monad-semantic-highlight-faces)

(defface monad-semantic-highlight-primitive-face
  '((((background light))
     (:foreground "medium blue"))
    (((background dark))
     (:foreground "#8080FF")))
  "The face used for primitive functions."
  :group 'monad-semantic-highlight-faces)

(defface monad-semantic-highlight-macro-face
  '((((background light))
     (:foreground "aquamarine4"))
    (((background dark))
     (:foreground "#73BAA2")))
  "The face used for macros."
  :group 'monad-semantic-highlight-faces)

(defface monad-semantic-highlight-record-face
  '((((background light))
     (:foreground "medium blue"))
    (((background dark))
     (:foreground "#8080FF")))
  "The face used for record types."
  :group 'monad-semantic-highlight-faces)

(defface monad-semantic-highlight-dotted-face
  '((t nil))
  "The face used for dotted patterns."
  :group 'monad-semantic-highlight-faces)

(defface monad-semantic-highlight-operator-face
  '((t nil))
  "The face used for operators."
  :group 'monad-semantic-highlight-faces)

(defface monad-semantic-highlight-error-face
  '((((background light))
     (:foreground "red" :underline t))
    (((background dark))
     (:foreground "#FF0000" :underline t)))
  "The face used for errors."
  :group 'monad-semantic-highlight-faces)

(defface monad-semantic-highlight-error-warning-face
  '((((background light))
     (:background "light coral" :underline t))
    (((background dark))
     (:background "#802400" :underline t)))
  "The face used for fatal warnings."
  :group 'monad-semantic-highlight-faces)

(defface monad-semantic-highlight-unsolved-meta-face
  '((((background light))
     (:background "yellow"))
    (((background dark))
     (:background "#806B00")))
  "The face used for unsolved meta variables."
  :group 'monad-semantic-highlight-faces)

(defface monad-semantic-highlight-unsolved-constraint-face
  '((((background light))
     (:background "yellow"))
    (((background dark))
     (:background "#806B00")))
  "The face used for unsolved constraints which are not connected to metas."
  :group 'monad-semantic-highlight-faces)

(defface monad-semantic-highlight-termination-problem-face
  '((((background light))
     (:background "light salmon"))
    (((background dark))
     (:background "#802400")))
  "The face used for termination problems."
  :group 'monad-semantic-highlight-faces)

(defface monad-semantic-highlight-positivity-problem-face
  '((((background light))
     (:background "peru"))
    (((background dark))
     (:background "#803F00")))
  "The face used for positivity problems."
  :group 'monad-semantic-highlight-faces)

(defface monad-semantic-highlight-deadcode-face
  '((((background light))
     (:background "dark gray"))
    (((background dark))
     (:background "#808080")))
  "The face used for dead code (unreachable clauses, etc.)."
  :group 'monad-semantic-highlight-faces)

(defface monad-semantic-highlight-shadowing-in-telescope-face
  '((((background light))
     (:background "dark gray"))
    (((background dark))
     (:background "#808080")))
  "The face used for shadowed repeated variable names in telescopes."
  :group 'monad-semantic-highlight-faces)

(defface monad-semantic-highlight-coverage-problem-face
  '((((background light))
     (:background "wheat"))
    (((background dark))
     (:background "#805300")))
  "The face used for coverage problems."
  :group 'monad-semantic-highlight-faces)

(defface monad-semantic-highlight-catchall-clause-face
  '((((background light))
     (:background "white smoke"))
    (((background dark))
     (:background "#404040")))
  "The face used for catchall clauses."
  :group 'monad-semantic-highlight-faces)

(defface monad-semantic-highlight-cosmetic-problem-face
  '((((background light))
     (:background "white smoke"))
    (((background dark))
     (:background "#404040")))
  "The face used for cosmetic problems."
  :group 'monad-semantic-highlight-faces)

(defface monad-semantic-highlight-confluence-problem-face
  '((((background light))
     (:background "pink"))
    (((background dark))
     (:background "#800080")))
  "The face used for confluence problems."
  :group 'monad-semantic-highlight-faces)

(defface monad-semantic-highlight-instance-problem-face
  '((((background light))
     (:background "wheat"))
    (((background dark))
     (:background "#805300")))
  "The face used for instance problems."
  :group 'monad-semantic-highlight-faces)

(defface monad-semantic-highlight-missing-definition-face
  '((((background light))
     (:background "orange"))
    (((background dark))
     (:background "#804040")))
  "The face used for type declarations with missing definitions."
  :group 'monad-semantic-highlight-faces)

(defface monad-semantic-highlight-typechecks-face
  '((((background light))
     (:background "light blue" :foreground "black"))
    (((background dark))
     (:background "#006080" :foreground "white")))
  "The face used for code which is being type-checked."
  :group 'monad-semantic-highlight-faces)

(defface monad-semantic-highlight-incomplete-pattern-face
  '((t :inherit font-lock-warning-face))
  "Face for compiler-detected incomplete Monad patterns."
  :group 'monad-semantic-highlight-faces)

(defface monad-semantic-highlight-typechecking-face
  '((t :inherit font-lock-preprocessor-face))
  "Face for the declaration currently being checked."
  :group 'monad-semantic-highlight-faces)

(defvar monad-semantic-highlight-faces
  '((keyword                . monad-semantic-highlight-keyword-face)
    (comment                . font-lock-comment-face)
    (background             . default)
    (markup                 . font-lock-comment-delimiter-face)
    (string                 . monad-semantic-highlight-string-face)
    (number                 . monad-semantic-highlight-number-face)
    (symbol                 . monad-semantic-highlight-symbol-face)
    (primitivetype          . monad-semantic-highlight-primitive-type-face)
    (bound                  . monad-semantic-highlight-bound-variable-face)
    (generalizable          . monad-semantic-highlight-generalizable-variable-face)
    (inductiveconstructor   . monad-semantic-highlight-inductive-constructor-face)
    (coinductiveconstructor . monad-semantic-highlight-coinductive-constructor-face)
    (datatype               . monad-semantic-highlight-datatype-face)
    (field                  . monad-semantic-highlight-field-face)
    (function               . monad-semantic-highlight-function-face)
    (module                 . monad-semantic-highlight-module-face)
    (postulate              . monad-semantic-highlight-postulate-face)
    (pragma                 . monad-semantic-highlight-pragma-face)
    (primitive              . monad-semantic-highlight-primitive-face)
    (macro                  . monad-semantic-highlight-macro-face)
    (record                 . monad-semantic-highlight-record-face)
    (dotted                 . monad-semantic-highlight-dotted-face)
    (operator               . monad-semantic-highlight-operator-face)
    (error                  . monad-semantic-highlight-error-face)
    (errorwarning           . monad-semantic-highlight-error-warning-face)
    (unsolvedmeta           . monad-semantic-highlight-unsolved-meta-face)
    (unsolvedconstraint     . monad-semantic-highlight-unsolved-constraint-face)
    (terminationproblem     . monad-semantic-highlight-termination-problem-face)
    (deadcode               . monad-semantic-highlight-deadcode-face)
    (shadowingintelescope   . monad-semantic-highlight-shadowing-in-telescope-face)
    (coverageproblem        . monad-semantic-highlight-coverage-problem-face)
    (positivityproblem      . monad-semantic-highlight-positivity-problem-face)
    (incompletepattern      . monad-semantic-highlight-incomplete-pattern-face)
    (catchallclause         . monad-semantic-highlight-catchall-clause-face)
    (confluenceproblem      . monad-semantic-highlight-confluence-problem-face)
    (cosmeticproblem        . monad-semantic-highlight-cosmetic-problem-face)
    (instanceproblem        . monad-semantic-highlight-instance-problem-face)
    (missingdefinition      . monad-semantic-highlight-missing-definition-face)
    (typechecks             . monad-semantic-highlight-typechecks-face))
  "Alist mapping code aspects to the face used when displaying them.

The aspects currently recognised are the following:

`background'             Non-Monad code contents in literate mode.
`bound'                  Bound variables.
`catchallclause'         Clause not holding definitionally.
`coinductiveconstructor' Coinductive constructors.
`comment'                Comments.
`cosmeticproblem'        Code that could be prettier.
`coverageproblem'        Coverage problems.
`datatype'               Data types.
`deadcode'               Deadcode (like unreachable clauses or RHS).
`dotted'                 Dotted patterns.
`error'                  Errors.
`errorwarning'           Fatal warnings.
`field'                  Record fields.
`function'               Functions.
`generalizable'          Generalizable variables.
`incompletepattern'      Incomplete patterns.
`inductiveconstructor'   Inductive constructors.
`instanceproblem'        Unusable instance(argument)s.
`keyword'                Keywords.
`macro'                  Macros.
`markup'                 Delimiters to separate the Monad code blocks
                           from other contents.
`module'                 Module names.
`number'                 Numbers.
`operator'               Operators.
`positivityproblem'      Positivity problems.
`postulate'              Postulates.
`pragma'                 Text occurring in pragmas that does not have
                           a more specific (syntactic) aspect.
`primitive'              Primitive functions.
`primitivetype'          Primitive types (like Set and Prop).
`record'                 Record types.
`shadowingintelescope'   Shadowed repeated variable names in telescopes.
`string'                 Strings.
`symbol'                 Symbols like forall, =, ->, etc.
`terminationproblem'     Termination problems.
`typechecks'             Code which is being type-checked.
`unsolvedconstraint'     Unsolved constraints, not connected to meta
                           variables.
`unsolvedmeta'           Unsolved meta variables.")

;;; Semantic State

(defvar-local monad-semantic-highlight-in-progress nil
  "If nil, then highlighting annotations are not applied.")


;;; Applying Semantic Ranges

(defun monad-semantic-highlight-setup nil
  "Associate the complete compiler category table with this Monad buffer."
  (monad-semantic-highlight-set-faces 'monad-semantic-highlight-face-groups monad-semantic-highlight-face-groups)
  (setq-local monad-annotation-bindings monad-semantic-highlight-faces))

(defun monad-semantic-highlight-apply (remove &rest cmds)
  "Apply syntax highlighting from annotation list CMDS.

If REMOVE is nil, then old syntax highlighting information is not
removed.  Otherwise all token-based syntax highlighting is removed."
  (let (;; Ignore read-only status, otherwise this function may fail.
        (inhibit-read-only t))
    (apply 'monad-annotation-load
           "Jump to Monad definition"
           remove
           cmds)))

(defun monad-semantic-highlight-add-annotations (remove &rest cmds)
  "Apply CMDS with REMOVE only when highlighting is in progress."
  (when monad-semantic-highlight-in-progress
    (apply 'monad-semantic-highlight-apply remove cmds)))

(defun monad-semantic-highlight-load (file)
  "Load syntax highlighting information from FILE.

Old syntax highlighting information is not removed."
  (let* ((coding-system-for-read 'utf-8)
         (cmds (with-temp-buffer
                 (insert-file-contents file)
                 (goto-char (point-min))
                 (read (current-buffer)))))
      (apply 'monad-semantic-highlight-apply cmds)))

(defun monad-semantic-highlight-load-and-delete-action (file)
  "Like `monad-semantic-highlight-load', but deletes FILE when done.
And highlighting is only updated if `monad-semantic-highlight-in-progress'
is non-nil."
  (unwind-protect
      (if monad-semantic-highlight-in-progress
          (monad-semantic-highlight-load file))
    (when (file-exists-p file)
      (delete-file file))))

(defun monad-semantic-highlight-clear (&optional token-based)
  "Remove all syntax highlighting.

If TOKEN-BASED is non-nil, then only token-based highlighting is
removed."
  (interactive)
  (let ((inhibit-read-only t))
       ; Ignore read-only status, otherwise this function may fail.
    (monad-annotation-remove-annotations token-based)))

;;; Opt-in Minor Mode

;;;###autoload
(define-minor-mode monad-semantic-highlight-mode
  "Toggle compiler-driven semantic highlighting for the current buffer.

Semantic annotations are only installed from explicit compiler ranges;
this does not duplicate or change Monad's ordinary font-lock matchers."
  :lighter " Semantic"
  (if monad-semantic-highlight-mode
      (progn
        (unless (derived-mode-p 'monad-mode)
          (setq monad-semantic-highlight-mode nil)
          (user-error "Semantic highlights require monad-mode"))
        (monad-semantic-highlight-setup)
        (setq monad-semantic-highlight-in-progress t))
    (setq monad-semantic-highlight-in-progress nil)
    (monad-semantic-highlight-clear)
    (font-lock-flush)))

;;; Package Registration

(provide 'monad-semantic-highlight)
;;; monad-semantic-highlight.el ends here
