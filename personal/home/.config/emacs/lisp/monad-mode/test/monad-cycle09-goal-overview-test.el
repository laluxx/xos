;;; monad-cycle09-goal-overview-test.el --- Goal table ERT -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Characterize locally known overlays and preserve compiler/editor separation.

;;; Code:

(require 'ert)
(require 'cl-lib)
(require 'monad-mode)
(require 'monad-goals)
(require 'monad-goal-overview)

(ert-deftest monad-cycle09-goal-overview-sorted-after-edits ()
  "Rows follow live overlays and source edits without rewriting source."
  (with-temp-buffer
    (insert "module Example where\nalpha = {! first !}\nbeta = {! second !}\n")
    (monad-mode)
    (let ((a (progn (goto-char (point-min)) (search-forward "first")
                    (monad-goals-add 7 (- (point) 5) (point))))
          (b (progn (search-forward "second")
                    (monad-goals-add 8 (- (point) 6) (point)))))
      (unwind-protect
          (let ((before (buffer-string)))
            (should (equal (mapcar (lambda (x) (aref (cadr x) 0))
                                   (monad-goal-overview--entries (current-buffer)))
                           '("7" "8")))
            (should (equal before (buffer-string)))
            (goto-char (point-min))
            (insert "-- introduction\n")
            (should (= (string-to-number
                        (aref (cadar (monad-goal-overview--entries
                                     (current-buffer))) 1)) 3)))
        (delete-overlay a)
        (delete-overlay b)
        (monad-goals-clear)))))

(ert-deftest monad-cycle09-goal-overview-reuses-view ()
  "Reopening a source reuses its view and refreshes goal counts."
  (with-temp-buffer
    (insert "first {! hole !}\n")
    (monad-mode)
    (let ((source (current-buffer)) (view nil))
      (unwind-protect
          (cl-letf (((symbol-function 'display-buffer)
                     (lambda (&rest _args) nil)))
            (monad-goals-add 1 8 12)
            (setq view (monad-goal-overview-show))
            (with-current-buffer view
              (should (eq monad-goal-overview--source source))
              (should (= (length tabulated-list-entries) 1)))
            (monad-goals-clear)
            (should (eq view (monad-goal-overview-show)))
            (with-current-buffer view
              (should-not tabulated-list-entries)))
        (when (buffer-live-p view) (kill-buffer view))
        (monad-goals-clear)))))

(ert-deftest monad-cycle09-goal-overview-jumps-to-live-goal ()
  "Jump operates on live overlay identity and rejects stale rows."
  (with-temp-buffer
    (insert "aaa {!target!} zzz\n")
    (monad-mode)
    (let ((source (current-buffer)) (view nil) (overlay nil))
      (unwind-protect
          (cl-letf (((symbol-function 'display-buffer)
                     (lambda (&rest _args) nil))
                    ((symbol-function 'pop-to-buffer)
                     (lambda (buffer &rest _args) (set-buffer buffer))))
            (setq overlay (monad-goals-add 'g 7 13))
            (setq view (monad-goal-overview-show))
            (with-current-buffer view
              (goto-char (point-min))
              (should (eq (tabulated-list-get-id) overlay))
              (monad-goal-overview-visit))
            (with-current-buffer source (should (= (point) 7)))
            (delete-overlay overlay)
            (with-current-buffer view
              (should-error (monad-goal-overview-visit) :type 'user-error)))
        (when (buffer-live-p view) (kill-buffer view))
        (monad-goals-clear)))))

(ert-deftest monad-cycle09-goal-overview-is-opt-in ()
  "No project-wide keymap is changed by loading the overview module."
  (with-temp-buffer
    (insert "a : Set\n")
    (monad-mode)
    (should-not (eq (key-binding (kbd "C-c C-g l"))
                    #'monad-goals-overview))
    (monad-goals-mode 1)
    (should (eq (key-binding (kbd "C-c C-g l"))
                #'monad-goals-overview))
    (monad-goals-mode -1)))

(ert-deftest monad-cycle09-goal-overview-does-not-claim-compiler-parity ()
  "An empty source is represented as an empty table, never fake goals."
  (with-temp-buffer
    (monad-mode)
    (should-not (monad-goal-overview--entries (current-buffer)))
    (should-not (monad-goal-overview--entries nil))))

(provide 'monad-cycle09-goal-overview-test)
;;; monad-cycle09-goal-overview-test.el ends here
