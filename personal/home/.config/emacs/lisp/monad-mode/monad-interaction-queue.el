;;; monad-interaction-queue.el --- Unicode-safe FIFO protocol buffers -*- lexical-binding: t; -*-
;; SPDX-License-Identifier: MIT
;; Adapted from Agda 2.8.0.2 agda2-queue.el (MIT).

;;; Commentary:

;; Port of Agda's complete character-queue behavior for incremental replies.
;; Queue values are mutable cons pairs: (HEAD . LAST-CONS).  Append does not
;; require copying the existing data.  All functions work on Unicode chars.

;;; Code:

;;; Queue Representation

(defun monad-interaction-queue-empty ()
  "Create an empty FIFO character queue.
Queues are represented as pairs.  The car contains the queue.  If
the queue is empty, then the cdr contains the symbol nil, and
otherwise it points to the queue's last cons-cell."
  (cons nil nil))

;;; Prefix Matching

(defun monad-interaction-queue-is-prefix-of (prefix queue)
  "Returns a non-nil result iff the string PREFIX is a prefix of QUEUE.
Linear in the length of PREFIX."
  (let ((queue  (car queue))
        (prefix (append prefix nil)))
    (while (and (consp queue) (consp prefix)
                (equal (car queue) (car prefix)))
      (pop queue)
      (pop prefix))
    (null prefix)))

;;; Enqueue and Conversion

(defun monad-interaction-queue-enqueue (queue string)
  "Adds the characters in STRING to the end of QUEUE.
This function updates QUEUE destructively, and is linear in the
length of STRING."
  (let ((chars (append string nil)))
    (when (consp chars)
      (if (null (cdr queue))
          (setcar queue chars)
        (setcdr (cdr queue) chars))
      (setcdr queue (last chars))))
  queue)

(defun monad-interaction-queue-from-string (string)
  "Creates a new FIFO containing the characters in STRING.
Linear in the length of STRING."
  (monad-interaction-queue-enqueue (monad-interaction-queue-empty) string))

(defun monad-interaction-queue-to-string (queue)
  "Constructs a string containing all the characters in QUEUE.
Linear in the length of QUEUE."
  (concat "" (car queue)))

(provide 'monad-interaction-queue)
;;; monad-interaction-queue.el ends here
