;;; monad-declarations.el --- Cached Monad declaration index -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Incremental-on-demand source discovery for both Monad's historical Lisp
;; definitions and layout/Agda-style signatures, equations, datatypes,
;; constructors, records and fields.  The index is cached against the buffer
;; modification tick, computed only when requested, and uses full-buffer
;; coordinates even in a narrowed buffer.  It is a conservative *editor*
;; index, not a replacement for the compiler's parser or type checker.
;;
;; Enable `monad-declarations-mode' to opt in to indexed Imenu, completion,
;; Eldoc and Xref.  Default monad-mode behavior is deliberately unchanged.
;; This file owns no font-lock advice and performs no work in the JIT path.

;;; Code:

(require 'cl-lib)
(require 'imenu)
(require 'subr-x)
(require 'xref)

(declare-function monad--commentary-section-boundaries "monad-mode" (&optional pos))

;;; Entries and Cache

(cl-defstruct (monad-declarations-entry
               (:constructor monad-declarations--entry-create))
  "A source declaration or equation, with an absolute buffer POSITION."
  name kind position indent signature line)

(defvar-local monad-declarations--index nil
  "Declarations cached for the current buffer.")

(defvar-local monad-declarations--tick nil
  "Modification tick corresponding to `monad-declarations--index'.")

(defvar-local monad-declarations--build-count 0
  "Number of index rebuilds; useful to performance tests and profiling.")

(defvar-local monad-declarations--old-imenu nil
  "Imenu builder installed before enabling the optional index.")

(defvar-local monad-declarations--old-imenu-local nil
  "Whether Imenu was buffer-local before enabling the index.")

;;; Lexical Discovery

(defconst monad-declarations--binder-regexp
  "\\`\\(?:([ \t]*\\)?\\(define\\|method\\|defun\\|macro\\)\\s-+\\(?:([ \t]*\\|\\[\\)?\\([^][ \t(){}]+\\)"
  "Match Lisp or bare typed Monad definitions.")

(defconst monad-declarations--named-regexp
  "\\`\\(module\\|data\\|record\\|class\\|layout\\|type\\|instance\\)\\s-+\\([^ \t:(){}=]+\\)"
  "Match named declarations in indentation-sensitive Monad.")

(defconst monad-declarations--signature-regexp
  "\\`\\([^ \t:(){}=]+\\)[ \t]*\\(::?\\)[ \t]*\\(.*\\)\\'"
  "Match a name and its colon or double-colon type signature.")

(defconst monad-declarations--head-regexp
  "\\`\\([^ \t:(){}=]+\\)\\(?:[ \t]\\|=\\)"
  "Match the declaration name at the beginning of an equation.")

(defun monad-declarations--ignored-line-p (text block-comment)
  "Return non-nil when TEXT is not source code, given BLOCK-COMMENT state."
  (or block-comment
      (string-empty-p text)
      (string-match-p "\\`\\(?:;\\||\\|--\\|•\\)" text)))

(defun monad-declarations--code-line-p (position)
  "Return non-nil when POSITION starts source outside strings and comments.

Only inspect the first non-whitespace character of a declaration.  Emacs
caches its syntax parsing, so this check remains linear in practice and
avoids false definitions inside multiline string literals or the
special Monad Commentary prose section.  Explicit paragraph and margin
comments are handled separately by the scan."
  (not (save-excursion
         (let ((state (syntax-ppss position)))
           (or (nth 3 state)
               (nth 4 state)
               (and (fboundp 'monad--commentary-section-boundaries)
                    (monad--commentary-section-boundaries position)))))))

(defun monad-declarations--classify (text indent context-kind context-indent
                                         in-fields)
  "Parse one TEXT line at INDENT, given CONTEXT-KIND and CONTEXT-INDENT.
IN-FIELDS indicates a record's field subsection.  Return (KIND NAME TYPE)
when a declaration is recognized, or nil otherwise."
  (cond
   ((string-match monad-declarations--binder-regexp text)
    (let ((form (match-string 1 text))
          (name (match-string 2 text))
          (tail (substring text (match-end 2))))
      (list (if (string= form "macro") 'macro 'function)
            name
            (when (string-match "::[ \t]*\\([^]\\n]+\\)" tail)
              (string-trim (match-string 1 tail))))))
   ((string-match monad-declarations--named-regexp text)
    (list (intern (match-string 1 text)) (match-string 2 text) nil))
   ((string-match monad-declarations--signature-regexp text)
    (list (cond
           ((and context-kind (> indent context-indent)
                 (eq context-kind 'data)) 'constructor)
           ((and (eq context-kind 'record) in-fields
                 (> indent context-indent)) 'field)
           (t 'signature))
          (match-string 1 text) (string-trim (match-string 3 text))))
   ((and (not (memq context-kind '(data record)))
         (string-match monad-declarations--head-regexp text)
         (string-match-p "[ \t]=\\(?:[ \t]\\|$\\)" text))
    (list 'clause (match-string 1 text) nil))))

(defun monad-declarations--scan ()
  "Return the full-buffer source index, preserving point and narrowing."
  (let ((entries nil)
        (types (make-hash-table :test #'equal))
        context-kind context-indent in-fields block-comment
        module-indent module-body-indent top-level-indent
        (line-number 0))
    (save-excursion
      (save-restriction
        (widen)
        (goto-char (point-min))
        (while (not (eobp))
          (cl-incf line-number)
          (let* ((start (line-beginning-position))
                 (indent (current-indentation))
                 (text (string-trim-left
                        (buffer-substring-no-properties
                         start (line-end-position)))))
            (cond
             ;; Monad also has -| ... |- paragraph comments.
             ((string-prefix-p "-|" text)
              (setq block-comment
                    (not (string-match-p "|-" (substring text 2)))))
             (block-comment
              (when (string-match-p "|-" text)
                (setq block-comment nil)))
             ((monad-declarations--ignored-line-p text nil) nil)
             ((not (monad-declarations--code-line-p
                    (save-excursion
                      (goto-char start)
                      (back-to-indentation)
                      (point)))) nil)
             (t
              (when (and context-kind (<= indent context-indent))
                (if (and (not (eq context-kind 'module))
                         module-indent
                         (> indent module-indent))
                    (setq context-kind 'module
                          context-indent module-indent
                          in-fields nil)
                  (setq context-kind nil
                        context-indent nil
                        in-fields nil)
                  (when (or (not module-indent)
                            (<= indent module-indent))
                    (setq module-indent nil
                          module-body-indent nil))))
              (unless (or module-indent top-level-indent)
                (setq top-level-indent indent))
              (when (and (eq context-kind 'module)
                         (> indent context-indent)
                         (not module-body-indent))
                (setq module-body-indent indent))
              (when (and (eq context-kind 'record)
                         (string-match-p "\\`field\\(?:[ \t]*\\)\\'" text))
                (setq in-fields t))
              (let* ((module-body-p
                      (and (eq context-kind 'module)
                           module-body-indent
                           (= indent module-body-indent)))
                     (top-level-p
                      (and (null context-kind)
                           (= indent top-level-indent)))
                     (nested-type-p
                      (and (memq context-kind '(data record))
                           (> indent context-indent)))
                     (parsed
                      (and (or module-body-p top-level-p nested-type-p)
                           (monad-declarations--classify
                            text indent context-kind
                            (or context-indent 0) in-fields))))
                (when parsed
                  (let* ((kind (nth 0 parsed))
                         (name (nth 1 parsed))
                         (signature (nth 2 parsed))
                         (offset (or (string-match (regexp-quote name) text) 0))
                         (text-start (save-excursion
                                       (goto-char start)
                                       (skip-chars-forward " \t")
                                       (point)))
                         (position (+ text-start offset)))
                    (push (monad-declarations--entry-create
                           :name name :kind kind :position position
                           :indent indent :signature signature
                           :line line-number) entries)
                    (when signature (puthash name signature types))
                    (when (eq kind 'module)
                      (setq context-kind 'module
                            context-indent indent
                            module-indent indent
                            module-body-indent nil
                            in-fields nil))
                    (when (memq kind '(data record))
                      (setq context-kind kind
                            context-indent indent in-fields nil)))))))
            (forward-line 1)))))
    (setq entries (nreverse entries))
    (dolist (entry entries)
      (unless (monad-declarations-entry-signature entry)
        (setf (monad-declarations-entry-signature entry)
              (gethash (monad-declarations-entry-name entry) types))))
    entries))

(defun monad-declarations-index ()
  "Return cached, source-ordered declarations, rebuilding after text edits.

All entry positions refer to the full buffer, independent of narrowing.
The list is owned by the cache and must be treated as read-only."
  (unless (equal monad-declarations--tick (buffer-chars-modified-tick))
    (setq monad-declarations--index (monad-declarations--scan)
          monad-declarations--tick (buffer-chars-modified-tick))
    (cl-incf monad-declarations--build-count))
  monad-declarations--index)

(defun monad-declarations-entries (name)
  "Return declarations and equations whose name equals NAME."
  (cl-remove-if-not (lambda (entry)
                      (equal (monad-declarations-entry-name entry) name))
                    (monad-declarations-index)))

;;; Source Navigation

(defun monad-declarations--preferred (entries)
  "Return the best definition location among ENTRIES."
  (or (cl-find-if (lambda (entry)
                    (not (eq (monad-declarations-entry-kind entry)
                             'signature))) entries)
      (car entries)))

(defun monad-declarations-jump (name)
  "Visit the local declaration of NAME, preserving its source position."
  (interactive
   (list (completing-read
          "Monad declaration: "
          (delete-dups (mapcar #'monad-declarations-entry-name
                               (monad-declarations-index))) nil t
          (thing-at-point 'symbol t))))
  (let ((target (monad-declarations--preferred
                 (monad-declarations-entries name))))
    (unless target (user-error "Unknown Monad declaration: %s" name))
    (widen)
    (goto-char (monad-declarations-entry-position target))
    target))

;;; Indexed Imenu

(defun monad-declarations-imenu-index ()
  "Construct grouped Imenu entries for the current Monad source buffer."
  (let ((groups (make-hash-table :test #'equal))
        (order '("Functions" "Data" "Records" "Constructors"
                 "Fields" "Modules" "Other")))
    (dolist (entry (monad-declarations-index))
      (let* ((kind (monad-declarations-entry-kind entry))
             (group (pcase kind
                      ((or 'clause 'function 'signature 'macro) "Functions")
                      ('data "Data") ('record "Records")
                      ('constructor "Constructors") ('field "Fields")
                      ('module "Modules") (_ "Other")))
             (name (monad-declarations-entry-name entry)))
        (unless (assoc name (gethash group groups))
          (push (cons name (monad-declarations-entry-position entry))
                (gethash group groups)))))
    (delq nil (mapcar (lambda (group)
                        (when (gethash group groups)
                          (cons group (nreverse (gethash group groups)))))
                      order))))

;;; Completion, Eldoc and Xref

(defun monad-declarations-completion-at-point ()
  "Complete indexed Monad symbols without blocking other CAPF backends."
  (when-let* ((bounds (bounds-of-thing-at-point 'symbol))
              (start (car bounds))
              (end (cdr bounds)))
    (list start end
          (delete-dups (mapcar #'monad-declarations-entry-name
                               (monad-declarations-index)))
          :exclusive 'no
          :annotation-function
          (lambda (name)
            (when-let* ((entry (monad-declarations--preferred
                                 (monad-declarations-entries name)))
                        (type (monad-declarations-entry-signature entry)))
              (concat " : " type))))))

(defun monad-declarations-eldoc (callback &rest _ignored)
  "Send a local type signature to Eldoc CALLBACK when one is indexed."
  (when-let* ((name (thing-at-point 'symbol t))
              (entry (monad-declarations--preferred
                      (monad-declarations-entries name)))
              (type (monad-declarations-entry-signature entry)))
    (funcall callback (format "%s : %s" name type))
    t))

(defvar monad-declarations-mode nil
  "Non-nil when optional indexed declaration services are enabled.")

(defun monad-declarations-xref-backend ()
  "Return the optional indexed Xref backend for this source buffer."
  (when monad-declarations-mode 'monad-declarations))

(cl-defmethod xref-backend-identifier-at-point ((_backend (eql monad-declarations)))
  "Return the current Monad identifier for indexed Xref."
  (thing-at-point 'symbol t))

(cl-defmethod xref-backend-definitions ((_backend (eql monad-declarations)) name)
  "Return indexed locations of NAME, or delegate to legacy Monad Xref."
  (let ((entries (monad-declarations-entries name)))
    (if (not entries)
        ;; Retain cross-module lookup from the existing major-mode backend.
        (when (fboundp 'monad-xref-backend)
          (condition-case nil
              (xref-backend-definitions 'monad name)
            (error nil)))
      (mapcar (lambda (entry)
                (xref-make
                 (format "%s (%s)" name (monad-declarations-entry-kind entry))
                 (xref-make-buffer-location
                  (current-buffer) (monad-declarations-entry-position entry))))
              (or (cl-remove-if (lambda (entry)
                                  (eq 'signature
                                      (monad-declarations-entry-kind entry)))
                                entries)
                  entries)))))

(cl-defmethod xref-backend-apropos ((_backend (eql monad-declarations)) pattern)
  "Return declaration locations whose name matches PATTERN."
  (cl-loop for entry in (monad-declarations-index)
           when (string-match-p pattern (monad-declarations-entry-name entry))
           collect (xref-make
                    (monad-declarations-entry-name entry)
                    (xref-make-buffer-location
                     (current-buffer) (monad-declarations-entry-position entry)))))

;;; Opt-in Integration and Cleanup

(defvar monad-declarations-mode-map
  (let ((map (make-sparse-keymap)))
    (define-key map (kbd "C-c C-n d") #'monad-declarations-jump)
    map)
  "Additional navigation keys for the optional declaration index.")

;;;###autoload
(define-minor-mode monad-declarations-mode
  "Enable indexed Agda-style Monad navigation, completion and Eldoc."
  :lighter " Decl"
  :keymap monad-declarations-mode-map
  (if monad-declarations-mode
      (progn
        (unless (derived-mode-p 'monad-mode)
          (setq monad-declarations-mode nil)
          (user-error "Declaration indexing requires monad-mode"))
        (setq monad-declarations--old-imenu-local
              (local-variable-p 'imenu-create-index-function)
              monad-declarations--old-imenu imenu-create-index-function)
        (setq-local imenu-create-index-function
                    #'monad-declarations-imenu-index)
        (add-hook 'completion-at-point-functions
                  #'monad-declarations-completion-at-point nil t)
        (add-hook 'eldoc-documentation-functions
                  #'monad-declarations-eldoc nil t)
        (add-hook 'xref-backend-functions
                  #'monad-declarations-xref-backend nil t))
    (when (eq imenu-create-index-function
              #'monad-declarations-imenu-index)
      (if monad-declarations--old-imenu-local
          (setq-local imenu-create-index-function
                      monad-declarations--old-imenu)
        (kill-local-variable 'imenu-create-index-function)))
    (remove-hook 'completion-at-point-functions
                 #'monad-declarations-completion-at-point t)
    (remove-hook 'eldoc-documentation-functions
                 #'monad-declarations-eldoc t)
    (remove-hook 'xref-backend-functions
                 #'monad-declarations-xref-backend t)))

(provide 'monad-declarations)
;;; monad-declarations.el ends here
