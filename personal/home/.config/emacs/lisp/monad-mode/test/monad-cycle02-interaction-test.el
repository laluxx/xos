;;; monad-cycle02-interaction-test.el --- Interaction state tests -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Headless mock-transport tests.  These assert genuine behavior of editor
;; protocol machinery, not support for a Monad compiler protocol that does
;; not yet exist.

;;; Code:

(require 'ert)
(require 'monad-mode)
(require 'monad-interaction)

;;; Request Validation

(ert-deftest monad-cycle02-interaction-backend-required ()
  "Interactive requests fail explicitly when no adapter is installed."
  (with-temp-buffer
    (monad-mode)
    (should-error (monad-interaction-submit 'load '(:file "file.mon")))
    (should-not monad-interaction--pending)))

(ert-deftest monad-cycle02-interaction-invalid-request ()
  "Malformed request kinds and callbacks cannot enter the queue."
  (with-temp-buffer
    (monad-mode)
    (setq monad-interaction-backend (lambda (_request _complete) nil))
    (should-error (monad-interaction-submit "not-a-symbol" nil))
    (should-error (monad-interaction-submit 'load nil 42))
    (should-not monad-interaction--pending)))

;;; FIFO Dispatch

(ert-deftest monad-cycle02-interaction-serializes-and-answers ()
  "A second compiler request cannot overtake an in-flight request."
  (with-temp-buffer
    (monad-mode)
    (let (sent completions results)
      (setq monad-interaction-backend
            (lambda (request done)
              (push (plist-get request :kind) sent)
              (push done completions)))
      (monad-interaction-submit
       'load nil (lambda (status value)
                   (push (list status value) results)))
      (monad-interaction-submit 'infer nil)
      (should (equal sent '(load)))
      (should (= (length monad-interaction--pending) 1))
      (funcall (car completions) 'ok "loaded")
      (should (equal sent '(infer load)))
      (should (equal results '((ok "loaded"))))
      (funcall (car completions) 'ok "inferred")
      (should-not monad-interaction--active)
      (should-not monad-interaction--pending))))

(ert-deftest monad-cycle02-interaction-synchronous-backend ()
  "A callback that responds immediately still completes the request."
  (with-temp-buffer
    (monad-mode)
    (let (result)
      (setq monad-interaction-backend
            (lambda (_request done) (funcall done 'ok "verified")))
      (monad-interaction-submit
       'infer-type nil (lambda (status payload)
                         (setq result (list status payload))))
      (should (equal result '(ok "verified")))
      (should-not monad-interaction--active))))

(ert-deftest monad-cycle02-interaction-stale-reply-is-ignored ()
  "Resetting a session invalidates delayed compiler responses."
  (with-temp-buffer
    (monad-mode)
    (let (done called)
      (setq monad-interaction-backend
            (lambda (_request completion) (setq done completion)))
      (monad-interaction-submit
       'load nil (lambda (_status _payload) (setq called t)))
      (monad-interaction-reset)
      (funcall done 'ok "stale")
      (should-not called)
      (should-not monad-interaction--active))))

(ert-deftest monad-cycle02-interaction-duplicate-callback-ignored ()
  "A backend calling COMPLETE twice cannot deliver duplicate results."
  (with-temp-buffer
    (monad-mode)
    (let (done (calls 0))
      (setq monad-interaction-backend
            (lambda (_request completion) (setq done completion)))
      (monad-interaction-submit
       'load nil (lambda (_status _payload) (cl-incf calls)))
      (funcall done 'ok "first")
      (funcall done 'error "duplicate")
      (should (= calls 1)))))

(ert-deftest monad-cycle02-interaction-backend-error-is-delivered ()
  "A failed backend reports error status and leaves no active request."
  (with-temp-buffer
    (monad-mode)
    (let (result)
      (setq monad-interaction-backend
            (lambda (_request _complete) (error "Backend crashed")))
      (monad-interaction-submit
       'load nil (lambda (status payload)
                   (setq result (list status payload))))
      (should (eq (car result) 'error))
      (should (string-match-p "Backend crashed" (cadr result)))
      (should-not monad-interaction--active))))

(ert-deftest monad-cycle02-interaction-buffer-local-backends ()
  "Queued compiler state is not shared between Monad source buffers."
  (let ((left (generate-new-buffer " *Monad left*"))
        (right (generate-new-buffer " *Monad right*")))
    (unwind-protect
        (progn
          (with-current-buffer left
            (monad-mode)
            (setq monad-interaction-backend (lambda (_request _done) nil))
            (monad-interaction-submit 'load nil)
            (should monad-interaction--active))
          (with-current-buffer right
            (monad-mode)
            (should-not monad-interaction--active)
            (should-not monad-interaction--pending)))
      (kill-buffer left)
      (kill-buffer right))))

;;; Commands and Integration

(ert-deftest monad-cycle02-interaction-infer-extracts-symbol ()
  "The type query submits the source symbol without inventing syntax."
  (with-temp-buffer
    (insert "my-function")
    (monad-mode)
    (goto-char 2)
    (let (seen)
      (setq monad-interaction-backend
            (lambda (request _done) (setq seen request)))
      (monad-interaction-infer-type)
      (should (eq (plist-get seen :kind) 'infer-type))
      (should (equal (plist-get (plist-get seen :payload) :expression)
                     "my-function")))))

(ert-deftest monad-cycle02-interaction-case-split-requires-goal ()
  "Case split never sends a request for an unknown source goal."
  (with-temp-buffer
    (insert "f = ?")
    (monad-mode)
    (setq monad-interaction-backend (lambda (_request _done) nil))
    (should-error (monad-interaction-case-split))
    (let (seen)
      (setq monad-interaction-backend
            (lambda (request _done) (setq seen request)))
      (monad-goals-add 11 5 6)
      (goto-char 5)
      (monad-interaction-case-split)
      (should (eq (plist-get seen :kind) 'case-split))
      (should (= (plist-get (plist-get seen :payload) :id) 11)))))

(ert-deftest monad-cycle02-interaction-minor-mode-is-opt-in ()
  "Mode activation preserves existing editor motion and indentation keys."
  (with-temp-buffer
    (monad-mode)
    (let ((j (key-binding (kbd "j")))
          (tab (key-binding (kbd "TAB"))))
      (should-not monad-interaction-mode)
      (monad-interaction-mode 1)
      (should (eq (key-binding (kbd "j")) j))
      (should (eq (key-binding (kbd "TAB")) tab))
      (should (eq (key-binding (kbd "C-c C-i i"))
                  #'monad-interaction-infer-type))
      (monad-interaction-mode -1))))

(ert-deftest monad-cycle02-interaction-information-window ()
  "Compiler information is displayed in a read-only, reusable buffer."
  (let ((monad-interaction-info-buffer "*Monad ERT Information*"))
    (unwind-protect
        (let ((buffer (monad-interaction-show-info "Type" "Nat → Nat")))
          (with-current-buffer buffer
            (should (derived-mode-p 'special-mode))
            (should buffer-read-only)
            (should (string-match-p "Nat → Nat" (buffer-string)))))
      (when (get-buffer monad-interaction-info-buffer)
        (kill-buffer monad-interaction-info-buffer)))))

(ert-deftest monad-cycle02-interaction-after-reset-new-request ()
  "After a reset, a new generation accepts replies but the old one does not."
  (with-temp-buffer
    (monad-mode)
    (let (callbacks events)
      (setq monad-interaction-backend
            (lambda (_request done) (push done callbacks)))
      (monad-interaction-submit
       'old nil (lambda (_status _reply) (push 'old events)))
      (let ((old-callback (car callbacks)))
        (monad-interaction-reset)
        (monad-interaction-submit
         'new nil (lambda (_status _reply) (push 'new events)))
        (funcall old-callback 'ok "stale")
        (funcall (car callbacks) 'ok "fresh")
        (should (equal events '(new)))))))

;;; Package Registration

(provide 'monad-cycle02-interaction-test)
;;; monad-cycle02-interaction-test.el ends here
