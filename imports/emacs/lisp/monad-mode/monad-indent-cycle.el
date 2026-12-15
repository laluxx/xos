;;; monad-indent-cycle.el --- Relative indentation cycling -*- lexical-binding: t; -*-

;; SPDX-License-Identifier: MIT
;; Adapted from eri.el (Agda 2.8.0.2), copyright Agda contributors.
;; Original source: https://github.com/agda/agda
;; URL: https://github.com/agda/agda
;; Version: 1.0

;;; Commentary:

;; Optional indentation cycling adapted from Agda's relative-indentation
;; algorithm.  Monad's normal TAB and layout indentation remain unchanged.

;; Cycle between indentation points with enhanced relative indentation.

;;; Code:

;;; Indentation Point Discovery

(require 'cl-lib)

(defun monad-indent-cycle-current-line-length ()
  "Calculate length of current line."
  (- (line-end-position) (line-beginning-position)))

(defun monad-indent-cycle-current-line-empty ()
  "Return non-nil if the current line is empty (not counting white space)."
  (= (current-indentation)
     (monad-indent-cycle-current-line-length)))

(defun monad-indent-cycle-maximum (xs)
  "Calculate maximum element in XS, or nil for an empty list."
  (when xs (apply #'max xs)))

(defun monad-indent-cycle-take (n xs)
  "Return the first N elements of XS."
  (cl-subseq xs 0 (min n (length xs))))

(defun monad-indent-cycle-split (x xs)
  "Return a pair of lists (XS1 . XS2).
If XS is sorted, then XS = (append XS1 XS2), and all elements in
XS1 are <= X, whereas all elements in XS2 are > X."
  (let* ((pos (or (cl-position-if (lambda (y) (> y x)) xs) (length xs)))
         (xs1 (monad-indent-cycle-take pos xs))
         (xs2 (nthcdr pos xs)))
    (cons xs1 xs2)))

(defun monad-indent-cycle-calculate-indentation-points-on-line (max)
  "Calculate indentation points on the current line.
Only points left of column MAX are included.  If MAX is
nil, then all points are included.  Points are returned in
ascending order.

Example (positions marked with ^ are returned):

  f x y = g 3 (Just y) 5 4
  ^ ^ ^ ^ ^ ^ ^     ^  |
                       |
                       MAX"
  (let ((result nil))
    (save-excursion
      (save-restriction
        (beginning-of-line)
        ; To make \\` work in the regexp below:
        (narrow-to-region (line-beginning-position) (line-end-position))
        (while
            (progn
              (let ((pos (and (re-search-forward
                               "\\(?:\\s-\\|\\`\\)\\(\\S-\\)" nil t)
                              (match-beginning 1))))
                (when (not (null pos))
                  (let ((pos1 (- pos (line-beginning-position))))
                    (when (or (null max) (< pos1 max))
                      (cl-pushnew pos1 result))))
                (and pos
                     (< (point) (line-end-position))
                     (or (null max) (< (current-column) max))))))
        (nreverse result) ; Destructive operation.
        ))))

(defun monad-indent-cycle-new-indentation-points ()
  "Calculate new indentation points.
Returns one column two steps in from the indentation of the first
non-empty line above the current line.  If there is no such line,
then the empty list is returned."
  (let ((start (line-beginning-position)))
    (save-excursion
      ; Find a non-empty line above the current one, if any.
      (while
          (progn
            (forward-line -1)
            (not (or (bobp)
                     (not (monad-indent-cycle-current-line-empty))))))
      (if (or (equal (point) start)
              (monad-indent-cycle-current-line-empty))
          nil
        (list (+ 2 (current-indentation)))))))

(defun monad-indent-cycle-calculate-indentation-points (reverse)
  "Calculate points used to indent the current line.
The points are given in reverse order if REVERSE is non-nil.  See
`monad-indent-cycle-indent' for a description of how the indentation points are
calculated; note that the current indentation is not included in
the returned list."
  ;; First find a bunch of indentations used above the current line.
  (let ((points)
        (max)
        (start (line-beginning-position)))
    (save-excursion
      (while
          (progn
            (forward-line -1)
            ;; Skip the line we started from and lines with nothing but
            ; white space.
            (unless (or (equal (point) start)
                        (monad-indent-cycle-current-line-empty))
              (setq points
                    (append
                     (monad-indent-cycle-calculate-indentation-points-on-line max)
                     points))
              (setq max (car points)))
            ;; Stop after hitting the beginning of the buffer or a
            ;; non-empty, non-indented line.
            (not (or (bobp)
                     (and (equal (current-indentation) 0)
                          (> (monad-indent-cycle-current-line-length) 0)))))))
    ;; Add new indentation points, but remove the current indentation.
    ;; Sort the indentations. Rearrange the points so that the next
    ;; point is the one after the current one. Reverse if necessary.
    ;;
    ;; Note: sort and nreverse are destructive.
    (let* ((ps0 (remove (current-indentation)
                        (append (monad-indent-cycle-new-indentation-points) points)))
           (ps1 (monad-indent-cycle-split (current-indentation) (sort ps0 #'<)))
           (ps2 (append (cdr ps1) (car ps1))))
      (if reverse
          (nreverse ps2)
        ps2))))

;;; Interactive Indentation Commands

(defun monad-indent-cycle-indent (&optional reverse)
  "Cycle between possible indentation points.
With prefix argument REVERSE, cycle in reverse order.

Assume that a file contains the following lines of code, with
point on the line with three dots:

frob = loooooooooooooooooooooooooong identifier
foo = f a b
  where
    f (Foo x) y = let bar = x
                      baz = 3 + 5

...

^ ^ ^ ^    ^  ^ ^ ^   ^ * ^ ^ ^ ^

Then the ^'s and the * mark the indentation points that this
function cycles through.  The indentation points are selected as
follows:

  * All lines before the current one, up to and including the
    first non-indented line (or the beginning of the buffer) are
    considered.

      foo = f a b
        where
          f (Foo x) y = let bar = x
                            baz = 3 + 5

  * On these lines, erase all characters that stand to the right
    of some non-white space character on a lower line.

      foo
        whe
          f (Foo x) y = let b
                            baz = 3 + 5

  * Also erase all characters not immediately preceded by white
    space.

      f
        w
          f (    x  y = l   b
                            b   = 3 + 5

  * The columns of all remaining characters are indentation
    points.

      f w f (    x  y = l   b   = 3 + 5
      ^ ^ ^ ^    ^  ^ ^ ^   ^   ^ ^ ^ ^

  * A new indentation point is also added, two steps in from the
    indentation of the first non-empty line (white space
    excluded) above the current line (if there is such a line).

      f w f (    x  y = l   b   = 3 + 5
      ^ ^ ^ ^    ^  ^ ^ ^   ^ * ^ ^ ^ ^"
  (interactive "P")
  (let* ((points (monad-indent-cycle-calculate-indentation-points reverse))
         (remaining-points (cdr (member (current-indentation) points)))
         (indentation (if remaining-points
                          (car remaining-points)
                        (car points))))
    (when indentation
      (save-excursion (indent-line-to indentation))
      (if (< (current-column) indentation)
          (indent-line-to indentation)))))

(defun monad-indent-cycle-indent-reverse ()
  "Cycle between some possible indentation points (in reverse order).
See `monad-indent-cycle-indent' for a description of how the indentation points
are calculated."
  (interactive)
  (monad-indent-cycle-indent t))

;;; Package Registration

(provide 'monad-indent-cycle)
;;; monad-indent-cycle.el ends here
