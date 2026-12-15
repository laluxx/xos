;;; monad-cycle03-process-test.el --- Headless process protocol ERT -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Exercise JSON-line encoding, streaming decoder and optional subprocess
;; lifecycle using a tiny fake server, never an assumed Monad CLI protocol.

;;; Code:

(require 'ert)
(require 'json)
(require 'monad-mode)
(require 'monad-process)

;;; Encoding

(ert-deftest monad-cycle03-process-json-request ()
  "Requests preserve Unicode and turn source ranges into JSON arrays."
  (let* ((raw (monad-process--encode
               '(:id 7 :kind give
                 :payload (:id 17 :range (13 . 14)
                           :expression "λ → Π" :file nil))))
         (parsed (json-parse-string raw :object-type 'plist
                                    :array-type 'list)))
    (should (eq (aref raw (1- (length raw))) ?\n))
    (should (= 7 (plist-get parsed :id)))
    (should (equal "give" (plist-get parsed :method)))
    (should (equal '(13 14)
                   (plist-get (plist-get parsed :params) :range)))
    (should (equal "λ → Π"
                   (plist-get (plist-get parsed :params) :expression)))))

(ert-deftest monad-cycle03-process-rejects-malformed-command ()
  "A missing or shell-shaped server command never launches a process."
  (should-error (monad-process--command nil) :type 'user-error)
  (should-error (monad-process--command '("")) :type 'user-error)
  (should-error (monad-process--command "monad --server") :type 'user-error))

;;; Stream Decoder

(defmacro monad-cycle03-with-pipe (&rest body)
  "Run BODY with a temporary process supporting process properties."
  (declare (indent 0) (debug t))
  `(let ((pipe (make-pipe-process
                :name "monad-cycle03-mock-pipe" :buffer nil :noquery t)))
     (unwind-protect
         (progn
           (process-put pipe 'monad-process-pending
                        (make-hash-table :test #'eql))
           (process-put pipe 'monad-process-incoming "")
           ,@body)
       (when (process-live-p pipe)
         (delete-process pipe)))))

(ert-deftest monad-cycle03-process-fragmented-lines ()
  "One JSON response may arrive in several arbitrary process chunks."
  (monad-cycle03-with-pipe
    (let (reply)
      (puthash 1 (lambda (status data) (setq reply (list status data)))
               (process-get pipe 'monad-process-pending))
      (monad-process--filter pipe "{\"id\":1,\"res")
      (should-not reply)
      (monad-process--filter pipe "ult\":\"∀\"}\n")
      (should (equal '(ok "∀") reply))
      (should (equal "" (process-get pipe 'monad-process-incoming))))))

(ert-deftest monad-cycle03-process-multiple-replies-and-duplicates ()
  "One chunk may contain several replies; duplicates are discarded."
  (monad-cycle03-with-pipe
    (let (seen)
      (dolist (id '(1 2))
        (puthash id (lambda (status data) (push (list status data) seen))
                 (process-get pipe 'monad-process-pending)))
      (monad-process--filter pipe
                             "{\"id\":1,\"result\":42}\n{\"id\":1,\"result\":0}\n{\"id\":2,\"error\":\"Failure\"}\n")
      (should (equal '((error "Failure") (ok 42)) seen))
      (should (= 0 (hash-table-count
                    (process-get pipe 'monad-process-pending)))))))

(ert-deftest monad-cycle03-process-notification-in-source-buffer ()
  "Server notifications execute on the source-buffer-local hook."
  (with-temp-buffer
    (monad-mode)
    (monad-cycle03-with-pipe
      (let ((source (current-buffer)) seen)
        (process-put pipe 'monad-process-source source)
        (add-hook 'monad-process-notification-functions
                  (lambda (method params)
                    (setq seen (list (current-buffer) method params)))
                  nil t)
        (monad-process--filter pipe
                               "{\"method\":\"status\",\"params\":{\"ok\":true}}\n")
        (should (eq (car seen) source))
        (should (equal (cadr seen) "status"))))))

(ert-deftest monad-cycle03-process-frame-limit ()
  "A server cannot grow the retained line buffer without bounds."
  (monad-cycle03-with-pipe
    (let ((monad-process-max-frame-bytes 3))
      (monad-process--filter pipe "abcdef")
      (should (equal "" (process-get pipe 'monad-process-incoming))))))

;;; Request Dispatcher Reentrancy

(ert-deftest monad-cycle03-interaction-long-synchronous-chain ()
  "Thousands of immediate replies do not recurse through dispatch."
  (with-temp-buffer
    (monad-mode)
    (let ((count 0))
      (setq monad-interaction-backend
            (lambda (_request done) (funcall done 'ok t)))
      (cl-labels ((again (_status _payload)
                    (cl-incf count)
                    (when (< count 2000)
                      (monad-interaction-submit 'next nil #'again))))
        (monad-interaction-submit 'first nil #'again))
      (should (= 2000 count))
      (should-not monad-interaction--active)
      (should-not monad-interaction--pending))))

;;; Integration with Explicit Fake Server

(ert-deftest monad-cycle03-process-fake-server-roundtrip ()
  "An explicit mock JSON server can answer a real process request."
  (skip-unless (executable-find "python3"))
  (with-temp-buffer
    (monad-mode)
    (let ((server (expand-file-name "test/fixtures/monad-json-server.py"
                                    default-directory))
          reply)
      (unwind-protect
          (progn
            (monad-process-connect (list "python3" "-u" server))
            (monad-interaction-submit
             'infer-type '(:expression "λ")
             (lambda (status data) (setq reply (list status data))))
            (let ((limit (+ (float-time) 3.0)))
              (while (and (not reply) (< (float-time) limit))
                (accept-process-output monad-process--process 0.1)))
            (should (equal (car reply) 'ok))
            (should (equal
                     "infer-type" (plist-get (cadr reply) :method))))
        (monad-process-stop)
        (should-not monad-process--process)))))

;;; Package Registration

(provide 'monad-cycle03-process-test)
;;; monad-cycle03-process-test.el ends here
