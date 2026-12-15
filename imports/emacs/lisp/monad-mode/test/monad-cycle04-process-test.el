;;; monad-cycle04-process-test.el --- Transport regression ERT -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Regression tests for bounded JSON-lines framing.  An oversized response
;; must be discarded until its terminating newline, not merely truncated:
;; interpreting a suffix as a new response could dispatch the wrong reply.

;;; Code:

(require 'ert)
(require 'monad-process)

(defmacro monad-cycle04-with-process-fixture (&rest body)
  "Evaluate BODY with an isolated process carrying a response decoder."
  (declare (indent 0) (debug t))
  `(let ((pipe (make-pipe-process
                :name "monad-cycle04-frame-test" :buffer nil :noquery t)))
     (unwind-protect
         (progn
           (process-put pipe 'monad-process-incoming "")
           (process-put pipe 'monad-process-pending
                        (make-hash-table :test #'eql))
           ,@body)
       (when (process-live-p pipe)
         (delete-process pipe)))))

;;; Framing Regression

(ert-deftest monad-cycle04-process-drops-until-newline-after-overflow ()
  "Discard all fragments of a large line, not just the first fragment."
  (monad-cycle04-with-process-fixture
    (let ((monad-process-max-frame-bytes 20)
          (responses nil))
      (puthash 1 (lambda (_status payload) (push payload responses))
               (process-get pipe 'monad-process-pending))
      (monad-process--filter pipe (make-string 21 ?x))
      (should (process-get pipe 'monad-process-discarding))
      (monad-process--filter pipe "{\"id\":1,\"result\":0}\n")
      (should-not responses)
      (should-not (process-get pipe 'monad-process-discarding))
      (monad-process--filter pipe "{\"id\":1,\"result\":2}\n")
      (should (equal '(2) responses)))))

(ert-deftest monad-cycle04-process-oversize-followed-by-valid-line ()
  "One chunk may have both an oversized line and a valid later reply."
  (monad-cycle04-with-process-fixture
    (let ((monad-process-max-frame-bytes 24)
          (result nil))
      (puthash 4 (lambda (_status payload) (setq result payload))
               (process-get pipe 'monad-process-pending))
      (monad-process--filter pipe
                             (concat (make-string 30 ?q)
                                     "\n{\"id\":4,\"result\":7}\n"))
      (should (= 7 result)))))

(ert-deftest monad-cycle04-process-overflow-state-independent-per-process ()
  "Oversized frames are tracked by individual server processes."
  (monad-cycle04-with-process-fixture
    (let ((monad-process-max-frame-bytes 4))
      (monad-process--filter pipe "12345")
      (should (process-get pipe 'monad-process-discarding))
      (should (equal "" (process-get pipe 'monad-process-incoming))))))

(provide 'monad-cycle04-process-test)
;;; monad-cycle04-process-test.el ends here
