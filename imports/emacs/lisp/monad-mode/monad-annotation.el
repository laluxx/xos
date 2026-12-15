;;; monad-annotation.el --- Semantic annotations and source hyperlinks -*- lexical-binding: t; -*-

;; SPDX-License-Identifier: MIT
;; Adapted from Agda 2.8.0.2 annotation.el (MIT).
;; URL: https://github.com/agda/agda
;;; Commentary:

;; Note that this library enumerates buffer positions starting from 1,
;; just like Emacs.


;;; Code:

(require 'cl-lib)

;;; Annotation State

(defvar-local monad-annotation-bindings nil
  "An association list mapping symbols to faces.")


(defvar monad-annotation-goto-stack nil
  "Positions from which `monad-annotation-goto' was invoked.")

(defvar-keymap monad-annotation-link-map
  :doc "Mouse map for compiler-supplied Monad source hyperlinks."
  "<mouse-2>" #'monad-annotation-follow-link)

;;; Hyperlink Navigation

(defun monad-annotation-follow-link (event)
  "Follow a compiler-supplied source link at mouse EVENT."
  (interactive "e")
  (monad-annotation-goto-indirect event))

(defun monad-annotation-goto-indirect (link &optional other-window)
  "Follow the `monad-annotation-goto' hyperlink pointed to by LINK, if any.

LINK should be a buffer position, or an event object (in which
case the ending position is used).

If the hyperlink exists and the jump is performed successfully,
then a non-nil value is returned.  Otherwise nil is returned unless
an error is raised.

If OTHER-WINDOW is non-nil, then another window is used to
display the target position."
  (let (source-pos
        source-window
        source-buffer
        target)
    (cond ((integerp link)
           (setq source-pos link)
           (setq source-window (selected-window))
           (setq source-buffer (current-buffer)))
          ((eventp link)
           (let ((pn (event-end link)))
             (when (not (posn-area pn))
               (setq source-pos (posn-point pn))
               (setq source-window (posn-window pn))
               (setq source-buffer (window-buffer source-window)))))
          (t (error "Not an integer or event object: %S" link)))
    (when (and source-pos source-buffer)
      (with-current-buffer source-buffer
        (setq target (get-text-property source-pos 'monad-annotation-goto)))
      (when target
        (unless (equal source-window (selected-window))
          (select-window source-window))
        (monad-annotation-goto-and-push source-buffer source-pos target
                                  other-window)))))

(defun monad-annotation-go-back nil
  "Go back to the previous position.
The previous position in which `monad-annotation-goto-and-push' was
successfully invoked."
  (when monad-annotation-goto-stack
    (let ((pos (pop monad-annotation-goto-stack)))
      (monad-annotation-goto pos))))

(defun monad-annotation-goto-and-push (source-buffer source-pos filepos &optional other-window)
  "Like `monad-annotation-goto', but pushes a position when successful.
The position consists of the file visited by SOURCE-BUFFER, and
the position given by SOURCE-POS.  FILEPOS is the destination passed to
`monad-annotation-goto'.  OTHER-WINDOW controls the destination window."
  (let (source-file-name)
    (with-current-buffer source-buffer
      (setq source-file-name buffer-file-name))
    (when (monad-annotation-goto filepos other-window)
      (unless (and (equal source-buffer (current-buffer))
                   (eq source-pos (point)))
        (when source-file-name
          (push (cons source-file-name source-pos)
                monad-annotation-goto-stack)))
      t)))

(defun monad-annotation-goto (filepos &optional other-window)
  "Go to file position FILEPOS if the file is readable.
FILEPOS should have the form (FILE . POS).  Return t if successful.

If OTHER-WINDOW is non-nil, use another window to display the
given position."
  (when (consp filepos)
    (let ((file (car filepos)))
      (if (and (stringp file) (file-readable-p file))
          (progn
            (if other-window
                (find-file-other-window file)
              (find-file file))
            (goto-char (cdr filepos))
            t)
        (error "File does not exist or is unreadable: %s" file)))))

;;; Applying Attributes

(defun monad-annotation-merge-faces (start end faces)
  "Helper procedure used by `monad-annotation-annotate'.
For each position in the range the FACES are merged
with the current value of the monad-annotation-faces text property, and
both the face and the monad-annotation-faces text properties are set to
the resulting list of faces.

Precondition: START and END must be numbers, and START must be
less than END."
  (cl-assert (condition-case nil (< start end) (error nil)))
  (let ((pos start)
        mid)
    (while (< pos end)
      (setq mid (next-single-property-change pos 'monad-annotation-faces
                                             nil end))
      (let* ((old-faces (get-text-property pos 'monad-annotation-faces))
             (all-faces (cl-union old-faces faces)))
        (mapc (lambda (prop) (put-text-property pos mid prop all-faces))
              '(monad-annotation-faces face))
        (setq pos mid)))))

(defun monad-annotation-annotate
    (start end anns &optional token-based info goto)
  "Annotate text between START and END in the current buffer.

Nothing happens if either START or END are out of bounds for the
current (possibly narrowed) buffer, or END <= START.

If ANNS is nil, then those text properties between START and END
that have been set by this function are deleted.  Otherwise the
following happens.

All the symbols in ANNS are looked up in `monad-annotation-bindings',
and the resulting list of faces is used to set the face text
property.  For each position in the range the faces are merged
with the current value of the monad-annotation-faces text property, and
both the face and the monad-annotation-faces text properties are set to
the resulting list of faces.

If TOKEN-BASED is non-nil, then the monad-annotation-token-based
property is set to t.  This means that all text properties set by
`monad-annotation-annotate' in this range are interpreted as being
token-based, including those set by previous calls to this
procedure.

If INFO is non-nil, the mouse-face property is set to highlight, and
INFO is used as the help-echo
string.  If GOTO has the form (FILENAME . POSITION), then the
mouse-face property is set to highlight, and the given
filename/position will be used by `monad-annotation-goto-indirect' when
it is invoked with a position in the given range.

Note that if a given attribute is defined by several faces, then
the first face's setting takes precedence.

All characters whose text properties get set also have the
monad-annotation-annotated property set to t, and
monad-annotation-annotations is set to a list with all the properties
that have been set; this ensures that the text properties can
later be removed (if the monad-annotation-* properties are not tampered
with)."
  (with-silent-modifications
    (when (and (<= (point-min) start)
               (< start end)
               (<= end (point-max)))
      (if (null anns)
        (monad-annotation-remove-annotations nil start end)
      (let ((faces (delq nil
                         (mapcar (lambda (ann)
                                   (cdr (assoc ann monad-annotation-bindings)))
                                 anns)))
            (props nil))
        (when faces
          (monad-annotation-merge-faces start end faces)
          (cl-pushnew 'face props)
          (cl-pushnew 'monad-annotation-faces props))
        (when token-based
          (add-text-properties start end
                               `(monad-annotation-token-based t))
          (cl-pushnew 'monad-annotation-token-based props))
        (when (consp goto)
          (add-text-properties start end
                               `(monad-annotation-goto ,goto
                                 mouse-face highlight
                                 keymap ,monad-annotation-link-map
                                 follow-link t))
          (dolist (property '(monad-annotation-goto mouse-face keymap follow-link))
            (cl-pushnew property props)))
        (when info
          (add-text-properties start end
                               `(mouse-face highlight help-echo ,info))
          (cl-pushnew 'mouse-face props)
          (cl-pushnew 'help-echo props))
        (when props
          (cl-pushnew 'monad-annotation-annotated props)
          (let ((pos start)
                mid)
            (while (< pos end)
              (setq mid (next-single-property-change pos
                           'monad-annotation-annotations nil end))
              (let* ((old-props (get-text-property pos 'monad-annotation-annotations))
                     (all-props (cl-union old-props props)))
                (add-text-properties pos mid
                   `(monad-annotation-annotated t monad-annotation-annotations ,all-props))
                (setq pos mid))))))))))

;;; Buffer Modification Safety

(defmacro monad-annotation-preserve-mod-p-and-undo (&rest code)
  "Run CODE preserving both the undo data and the modification bit.
Modification hooks are also disabled."
  (declare (debug (&rest form)))
  (let ((modp (make-symbol "modp")))
  `(let ((,modp (buffer-modified-p))
         ;; Don't check if the file is being modified by some other process.
         (buffer-file-name nil)
         ;; Don't record those changes on the undo-log.
         (buffer-undo-list t)
         ;; Don't run modification hooks.
         (inhibit-modification-hooks t))
     (unwind-protect
         (progn ,@code)
       (restore-buffer-modified-p ,modp)))))

(defun monad-annotation-remove-annotations (&optional token-based start end)
  "Remove text properties set by `monad-annotation-annotate' in the current buffer.

If START and END are given, then
properties are only removed between these positions.  If
TOKEN-BASED is non-nil, then only token-based properties are
removed.

This function preserves the file modification stamp of the
current buffer, does not modify the undo list, and temporarily
disables all modification hooks.

Note: This function may fail if there is read-only text in the
buffer."

  ;; remove-text-properties fails for read-only text.

  (monad-annotation-preserve-mod-p-and-undo
   (let ((tag (if token-based
                  'monad-annotation-token-based
                'monad-annotation-annotated))
         (pos (or start (point-min)))
         (end (or end (point-max)))
         pos2)
     (while pos
       (let ((props (get-text-property pos 'monad-annotation-annotations)))
         (setq pos2 (next-single-property-change pos tag nil end))
         (when (and props
                    (or (not token-based)
                        (member 'monad-annotation-token-based props)))
           (remove-text-properties pos (or pos2 (point-max))
              (cl-mapcan (lambda (prop) (list prop nil))
                      (cons 'monad-annotation-annotations props)))))
       (setq pos (unless (or (not pos2) (>= pos2 end)) pos2))))))

;;; Batched Annotation Updates

(defun monad-annotation-load (goto-help remove &rest cmds)
  "Apply highlighting annotations in CMDS in the current buffer.

The argument CMDS should be a list of lists (start end anns
&optional info goto).  Text between start and end will be
annotated with the annotations in the list anns (using
`monad-annotation-annotate').  If info and/or goto are present they will
be used as the corresponding arguments to `monad-annotation-annotate'.

If INFO is nil in a call to `monad-annotation-annotate', and the GOTO
argument is a cons-cell, then the INFO argument is set to
GOTO-HELP.  The intention is that the default help text should
inform the user about the \"goto\" facility.

If REMOVE is nil, then old syntax highlighting information is not
removed.  Otherwise all token-based syntax highlighting is
removed.  In order to reduce the risk of flicker this highlighting
is removed step by step, in conjunction with the addition of new
highlighting.  (This process assumes that CMDS is ordered by the
positions of the annotations.  If it isn't, then the highlighting
is still applied correctly, but perhaps with more flicker.)

This function preserves the file modification stamp of the
current buffer, does not modify the undo list, and temporarily
disables all modification hooks.

Note: This function may fail if there is read-only text in the
buffer."
  (monad-annotation-preserve-mod-p-and-undo
    (when (listp cmds)
      (let ((pos (point-min)))
        (dolist (cmd cmds)
          (cl-destructuring-bind
              (start end anns &optional token-based info goto) cmd
            (let ((info (if (and (not info) (consp goto))
                            goto-help
                          info)))
              (when remove
                (monad-annotation-remove-annotations
                 'token-based pos end)
                (setq pos end))
              (monad-annotation-annotate
               start end anns token-based info goto))))
        (when remove
          (monad-annotation-remove-annotations
           'token-based pos (point-max)))))))

(provide 'monad-annotation)
;;; monad-annotation.el ends here
