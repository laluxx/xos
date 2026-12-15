;;; monad-cycle03-diagnostics-test.el --- Compiler diagnostic ERT -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Check source-preserving overlays, atomic validation, next-error navigation
;; and opt-in JSON server notifications without an external compiler.

;;; Code:

(require 'ert)
(require 'monad-mode)
(require 'monad-diagnostics)

;;; Storage

(ert-deftest monad-cycle03-diagnostics-apply-and-clear ()
  "Compiler reports add help text and correct severity faces."
  (with-temp-buffer
    (insert "alpha\nbeta\n")
    (monad-mode)
    (let ((tick (buffer-chars-modified-tick)))
      (monad-diagnostics-replace
       '((:severity error :start 1 :end 6 :message "bad alpha")
         (:severity warning :start 7 :end 11 :message "check beta")))
      (should (= 2 (length (monad-diagnostics--live))))
      (goto-char 1)
      (should (equal (overlay-get (monad-diagnostics-at-point) 'help-echo)
                     "bad alpha"))
      (should (eq (overlay-get (monad-diagnostics-at-point) 'face)
                  'monad-diagnostics-error-face))
      (should (= tick (buffer-chars-modified-tick)))
      (monad-diagnostics-clear)
      (should-not (monad-diagnostics--live)))))

(ert-deftest monad-cycle03-diagnostics-reject-invalid-atomically ()
  "Malformed compiler ranges leave previous diagnostic markers intact."
  (with-temp-buffer
    (insert "abcde")
    (monad-mode)
    (let ((old (car (monad-diagnostics-replace
                     '((:severity info :start 1 :end 3 :message "fine"))))))
      (should-error (monad-diagnostics-replace
                     '((:severity warning :start 2 :end 4 :message "ok")
                       (:severity error :start 0 :end 2 :message "invalid")))
                    :type 'user-error)
      (should (overlay-buffer old))
      (should (= 1 (length (monad-diagnostics--live)))))))

(ert-deftest monad-cycle03-diagnostics-reject-unknown-severity ()
  "Unknown severity categories are rejected, never silently colorized."
  (with-temp-buffer
    (insert "abc")
    (should-error (monad-diagnostics-replace
                   '((:severity fatalish :start 1 :end 2 :message "bad")))
                  :type 'user-error)))

(ert-deftest monad-cycle03-diagnostics-empty-update-clears ()
  "An empty report is an explicit request to remove old diagnostics."
  (with-temp-buffer
    (insert "abc")
    (monad-diagnostics-replace
     '((:severity info :start 1 :end 2 :message "note")))
    (should-not (monad-diagnostics-replace nil))
    (should-not monad-diagnostics--overlays)))

;;; Navigation

(ert-deftest monad-cycle03-diagnostics-next-previous-and-wrap ()
  "Navigation traverses report ranges and wraps when configured."
  (with-temp-buffer
    (insert "abcdefghi")
    (monad-mode)
    (monad-diagnostics-replace
     '((:severity error :start 2 :end 3 :message "one")
       (:severity warning :start 7 :end 8 :message "two")))
    (goto-char 1)
    (monad-diagnostics-next)
    (should (= (point) 2))
    (monad-diagnostics-next)
    (should (= (point) 7))
    (monad-diagnostics-next)
    (should (= (point) 2))
    (monad-diagnostics-previous)
    (should (= (point) 7))))

(ert-deftest monad-cycle03-diagnostics-no-next-when-wrap-disabled ()
  "Navigation reports exhaustion when wrapping is disabled."
  (with-temp-buffer
    (insert "abc")
    (monad-diagnostics-replace
     '((:severity error :start 2 :end 3 :message "one")))
    (let ((monad-diagnostics-wrap-navigation nil))
      (goto-char 3)
      (should-error (monad-diagnostics-next) :type 'user-error))))

(ert-deftest monad-cycle03-diagnostics-tabulated-entries ()
  "Diagnostics list entries show severity, source line and message."
  (with-temp-buffer
    (insert "first\nsecond\n")
    (monad-diagnostics-replace
     '((:severity warning :start 7 :end 13 :message "review")))
    (let* ((entries (monad-diagnostics--entries (current-buffer)))
           (columns (cadar entries)))
      (should (= 1 (length entries)))
      (should (equal (aref columns 0) "WARNING"))
      (should (equal (aref columns 1) "2"))
      (should (equal (aref columns 2) "review")))))

;;; Optional Mode Lifecycle

(ert-deftest monad-cycle03-diagnostics-mode-preserves-next-error ()
  "The minor mode restores an existing local `next-error' handler."
  (with-temp-buffer
    (monad-mode)
    (let ((original (lambda (&rest _args) nil)))
      (setq-local next-error-function original)
      (monad-diagnostics-mode 1)
      (should (eq next-error-function #'monad-diagnostics-next))
      (monad-diagnostics-mode -1)
      (should (eq next-error-function original)))))

(ert-deftest monad-cycle03-diagnostics-notification ()
  "JSON diagnostics update a source only while the minor mode is enabled."
  (with-temp-buffer
    (insert "ab")
    (monad-mode)
    (monad-diagnostics-mode 1)
    (run-hook-with-args 'monad-process-notification-functions
                        "diagnostics"
                        '((:severity "error" :start 1 :end 2
                           :message "failure")))
    (should (= 1 (length (monad-diagnostics--live))))
    (monad-diagnostics-mode -1)
    (should-not (monad-diagnostics--live))
    (should-not (memq #'monad-diagnostics-handle-notification
                      monad-process-notification-functions))))

;;; Package Registration

(provide 'monad-cycle03-diagnostics-test)
;;; monad-cycle03-diagnostics-test.el ends here
