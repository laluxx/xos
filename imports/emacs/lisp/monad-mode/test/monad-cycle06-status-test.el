;;; monad-cycle06-status-test.el --- Status lifecycle ERT tests -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Check the source-buffer mode-line contract, request event ordering,
;; transport notifications and complete opt-in cleanup.  Fake backends are
;; used deliberately: none of this implies a real Monad server is available.

;;; Code:

(require 'ert)
(require 'monad-mode)
(require 'monad-status)

;;; Initial State and Presentation

(ert-deftest monad-cycle06-status-requires-monad-source ()
  "The optional status mode cannot be enabled in an unrelated buffer."
  (with-temp-buffer
    (should-error (monad-status-mode 1) :type 'user-error)
    (should-not monad-status-mode)))

(ert-deftest monad-cycle06-status-unconnected-is-truthful ()
  "A buffer with no backend displays offline, not an invented success."
  (with-temp-buffer
    (monad-mode)
    (monad-status-mode 1)
    (should (eq monad-status--phase 'disconnected))
    (should (equal (monad-status--label) " Monad[offline]"))
    (monad-status-mode -1)))

(ert-deftest monad-cycle06-status-connected-idle ()
  "A configured backend starts idle without running compiler commands."
  (with-temp-buffer
    (monad-mode)
    (let ((calls 0))
      (setq monad-interaction-backend
            (lambda (_request _reply) (cl-incf calls)))
      (monad-status-mode 1)
      (should (eq monad-status--phase 'idle))
      (should (= calls 0))
      (should (string-match-p "ready" (monad-status--label)))
      (monad-status-mode -1))))

;;; Serialized Request Lifecycle

(ert-deftest monad-cycle06-status-observes-queue-in-order ()
  "Pending requests retain busy state until the final completion."
  (with-temp-buffer
    (monad-mode)
    (let (replies)
      (setq monad-interaction-backend
            (lambda (_request reply) (push reply replies)))
      (monad-status-mode 1)
      (monad-interaction-submit 'load nil)
      (should (eq monad-status--phase 'busy))
      (monad-interaction-submit 'infer-type nil)
      (should (= (length monad-interaction--pending) 1))
      (should (= monad-status--inflight 1))
      (funcall (car replies) 'ok "loaded")
      (should (eq monad-status--phase 'busy))
      (should (= monad-status--inflight 2))
      (funcall (car replies) 'ok "inferred")
      (should (eq monad-status--phase 'idle))
      (should-not monad-status--inflight)
      (monad-status-mode -1))))

(ert-deftest monad-cycle06-status-reports-real-backend-errors ()
  "A failed request produces an error phase and retains its explanation."
  (with-temp-buffer
    (monad-mode)
    (setq monad-interaction-backend
          (lambda (_request reply) (funcall reply 'error "type mismatch")))
    (monad-status-mode 1)
    (monad-interaction-submit 'load nil)
    (should (eq monad-status--phase 'error))
    (should (equal monad-status--last-error "type mismatch"))
    (should (string-match-p "error" (monad-status--label)))
    (monad-status-mode -1)))

(ert-deftest monad-cycle06-status-reset-invalidates-stale-reply ()
  "A reset clears busy state; an old response cannot change the phase."
  (with-temp-buffer
    (monad-mode)
    (let (complete)
      (setq monad-interaction-backend
            (lambda (_request reply) (setq complete reply)))
      (monad-status-mode 1)
      (monad-interaction-submit 'load nil)
      (should (eq monad-status--phase 'busy))
      (monad-interaction-reset)
      (should (eq monad-status--phase 'idle))
      (funcall complete 'error "obsolete")
      (should (eq monad-status--phase 'idle))
      (should-not monad-status--last-error)
      (monad-status-mode -1))))

(ert-deftest monad-cycle06-status-hooks-exactly-once ()
  "Submitted and completed hooks fire once even if backend calls twice."
  (with-temp-buffer
    (monad-mode)
    (let (events)
      (setq monad-interaction-backend
            (lambda (_request complete)
              (funcall complete 'ok t)
              (funcall complete 'error "duplicate")))
      (add-hook 'monad-interaction-state-change-functions
                (lambda (event _request _status _payload)
                  (push event events)) nil t)
      (monad-interaction-submit 'load nil)
      (should (equal (reverse events) '(submitted started completed))))))

(ert-deftest monad-cycle06-status-failing-observer-cannot-stall-requests ()
  "An observer exception does not prevent backend dispatch or completion."
  (with-temp-buffer
    (monad-mode)
    (let ((completed 0)
          (warnings 0))
      (setq monad-interaction-backend
            (lambda (_request done) (funcall done 'ok "done")))
      (add-hook 'monad-interaction-state-change-functions
                (lambda (&rest _args) (error "Failed status plugin")) nil t)
      (cl-letf (((symbol-function 'display-warning)
                 (lambda (&rest _args) (cl-incf warnings))))
        (monad-interaction-submit
         'load nil (lambda (_status _value) (cl-incf completed)))
        (should (= completed 1))
        (should (>= warnings 1))
        (should-not monad-interaction--active)
        (should-not monad-interaction--pending)))))

;;; External Status Notifications

(ert-deftest monad-cycle06-status-sanitizes-external-notifications ()
  "Status text is sanitized and size-limited before mode-line display."
  (with-temp-buffer
    (monad-mode)
    (let ((monad-status-max-message-length 8))
      (monad-status-mode 1)
      (monad-status--notification "status" '(:text "  loading\nModuleName "))
      (should (equal monad-status--external "loading "))
      (should (string-match-p "loading" (monad-status--label)))
      (monad-status-mode -1))))

(ert-deftest monad-cycle06-status-ignores-unrecognized-notifications ()
  "Malformed and unrelated server events never update status."
  (with-temp-buffer
    (monad-mode)
    (monad-status-mode 1)
    (monad-status--notification "diagnostics" "ignored")
    (monad-status--notification "status" '(:text 123))
    (should (equal monad-status--external ""))
    (monad-status-mode -1)))

(ert-deftest monad-cycle06-status-notification-hook-is-local ()
  "Installing the status mode cannot change other buffers' hook lists."
  (let ((source (generate-new-buffer " *Monad status source*"))
        (other (generate-new-buffer " *Monad status other*")))
    (unwind-protect
        (progn
          (with-current-buffer source
            (monad-mode)
            (monad-status-mode 1)
            (should (memq #'monad-status--notification
                          monad-process-notification-functions)))
          (with-current-buffer other
            (monad-mode)
            (should-not (memq #'monad-status--notification
                              monad-process-notification-functions)))
          (with-current-buffer source
            (monad-status-mode -1)
            (should-not (memq #'monad-status--notification
                              monad-process-notification-functions))))
      (kill-buffer source)
      (kill-buffer other))))

(ert-deftest monad-cycle06-status-cleans-hooks-and-presentation ()
  "Disabling the status mode restores its zero-hook idle footprint."
  (with-temp-buffer
    (monad-mode)
    (monad-status-mode 1)
    (should (memq #'monad-status--interaction-event
                  monad-interaction-state-change-functions))
    (monad-status-mode -1)
    (should-not (memq #'monad-status--interaction-event
                      monad-interaction-state-change-functions))
    (should (equal monad-status--external ""))
    (should-not monad-status--last-error)))

;;; Package Registration

(provide 'monad-cycle06-status-test)
;;; monad-cycle06-status-test.el ends here
