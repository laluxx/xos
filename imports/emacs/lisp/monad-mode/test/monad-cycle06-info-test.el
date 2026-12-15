;;; monad-cycle06-info-test.el --- Information lifecycle ERT tests -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Assert optional information rendering, source isolation, history bounds,
;; copy/append, links and restoration of the original renderer.  The display
;; function is stubbed only for headless window independence; real Elisp
;; insertion, buttons, buffer-local variables and cleanup are exercised.

;;; Code:

(require 'ert)
(require 'cl-lib)
(require 'button)
(require 'monad-mode)
(require 'monad-info)

;;; Fixture

(defmacro monad-cycle06-info-with-source (&rest body)
  "Execute BODY in a source buffer without opening new display windows."
  (declare (indent 0) (debug t))
  `(with-temp-buffer
     (monad-mode)
     (cl-letf (((symbol-function 'display-buffer)
                (lambda (&rest _args) nil)))
       (unwind-protect
           (progn ,@body)
         (when monad-info-mode (monad-info-mode -1))))))

;;; Default Compatibility and Opt-In

(ert-deftest monad-cycle06-info-original-renderer-remains-default ()
  "The old `special-mode' renderer is intact when the new mode is disabled."
  (monad-cycle06-info-with-source
    (let ((monad-interaction-info-buffer " *Cycle06 legacy info*"))
      (unwind-protect
          (let ((view (monad-interaction-show-info "Type" "Nat")))
            (with-current-buffer view
              (should (derived-mode-p 'special-mode))
              (should (string-match-p "Nat" (buffer-string)))))
        (when (get-buffer monad-interaction-info-buffer)
          (kill-buffer monad-interaction-info-buffer))))))

(ert-deftest monad-cycle06-info-requires-source-mode ()
  "The optional renderer is not installed outside a Monad source buffer."
  (with-temp-buffer
    (should-error (monad-info-mode 1) :type 'user-error)
    (should-not monad-info-mode)))

(ert-deftest monad-cycle06-info-dispatches-through-existing-api ()
  "With opt-in enabled, the existing information function uses the new view."
  (monad-cycle06-info-with-source
    (monad-info-mode 1)
    (let ((view (monad-interaction-show-info "Type" "Vec A")))
      (should (eq view monad-info--buffer))
      (should (eq monad-interaction-info-render-function #'monad-info-show))
      (with-current-buffer view
        (should (derived-mode-p 'monad-info-view-mode))
        (should buffer-read-only)
        (should (string-match-p "Vec A" (buffer-string)))))))

(ert-deftest monad-cycle06-info-restores-renderer-local-state ()
  "Disabling restores a previously local custom presenter exactly."
  (monad-cycle06-info-with-source
    (let ((prior (lambda (_title _content) 'prior)))
      (setq-local monad-interaction-info-render-function prior)
      (monad-info-mode 1)
      (monad-info-mode -1)
      (should (eq monad-interaction-info-render-function prior))
      (should (local-variable-p 'monad-interaction-info-render-function)))))

(ert-deftest monad-cycle06-info-idempotent-enable-restores-prior ()
  "Repeated enabling cannot replace the saved original presenter."
  (monad-cycle06-info-with-source
    (let ((prior (lambda (_title _contents) 'original)))
      (setq-local monad-interaction-info-render-function prior)
      (monad-info-mode 1)
      (monad-info-mode 1)
      (should (eq monad-info--prior-presenter prior))
      (monad-info-mode -1)
      (should (eq monad-interaction-info-render-function prior))
      (should-not monad-info--installed))))

(ert-deftest monad-cycle06-info-removes-its-introduced-local-value ()
  "The opt-in renderer leaves no local override when none existed before."
  (monad-cycle06-info-with-source
    (should-not (local-variable-p 'monad-interaction-info-render-function))
    (monad-info-mode 1)
    (monad-info-mode -1)
    (should-not (local-variable-p 'monad-interaction-info-render-function))))

;;; History and User Operations

(ert-deftest monad-cycle06-info-history-chronological ()
  "The view keeps ordered source-local compiler information history."
  (monad-cycle06-info-with-source
    (monad-info-mode 1)
    (monad-info-show "Type" "Nat")
    (monad-info-show "Goals" "?0")
    (should (= (length monad-info--entries) 2))
    (should (= monad-info--index 1))
    (let ((view monad-info--buffer))
      (with-current-buffer view (monad-info-previous))
      (should (= monad-info--index 0))
      (with-current-buffer view
        (should (string-match-p "Nat" (buffer-string)))
        (monad-info-next))
      (should (= monad-info--index 1)))))

(ert-deftest monad-cycle06-info-history-limit ()
  "Old entries are evicted without losing the latest information."
  (monad-cycle06-info-with-source
    (let ((monad-info-history-limit 2))
      (monad-info-mode 1)
      (monad-info-show "A" "one")
      (monad-info-show "B" "two")
      (monad-info-show "C" "three")
      (should (equal (mapcar #'car monad-info--entries) '("B" "C")))
      (should (= monad-info--index 1)))))

(ert-deftest monad-cycle06-info-history-truncates-forward ()
  "A new entry from an older selection discards forward navigation history."
  (monad-cycle06-info-with-source
    (monad-info-mode 1)
    (monad-info-show "A" "first")
    (monad-info-show "B" "second")
    (with-current-buffer monad-info--buffer (monad-info-previous))
    (monad-info-show "C" "third")
    (should (equal (mapcar #'car monad-info--entries) '("A" "C")))))

(ert-deftest monad-cycle06-info-append-preserves-entry ()
  "Appending follows Agda's information-output contract."
  (monad-cycle06-info-with-source
    (monad-info-mode 1)
    (monad-info-show "Details" "first")
    (monad-info-show "Ignored heading" " second" t)
    (should (= (length monad-info--entries) 1))
    (should (equal (car monad-info--entries)
                   '("Details" . "first second")))))

(ert-deftest monad-cycle06-info-navigation-failure-preserves-selection ()
  "Out-of-range p/n navigation never corrupts the current entry index."
  (monad-cycle06-info-with-source
    (monad-info-mode 1)
    (monad-info-show "A" "one")
    (let ((view monad-info--buffer))
      (with-current-buffer view
        (should-error (monad-info-previous) :type 'user-error)
        (should-error (monad-info-next) :type 'user-error))
      (should (= monad-info--index 0)))))

(ert-deftest monad-cycle06-info-copy-only-content ()
  "Copy does not include decorative headings or history counters."
  (monad-cycle06-info-with-source
    (let ((kill-ring nil))
      (monad-info-mode 1)
      (monad-info-show "Proof" "λ x → x")
      (with-current-buffer monad-info--buffer
        (monad-info-copy))
      (should (equal (car kill-ring) "λ x → x")))))

;;; Source Links and Cleanup

(ert-deftest monad-cycle06-info-location-links-are-buttons ()
  "Compiler source references become user-activated buttons, not side effects."
  (monad-cycle06-info-with-source
    (let ((file (make-temp-file "monad-cycle06-source-" nil ".mon")))
      (unwind-protect
          (progn
            (monad-info-mode 1)
            (monad-info-show "Error" (format "%s:12:5: mismatch" file))
            (with-current-buffer monad-info--buffer
              (goto-char (point-min))
              (search-forward file)
              (let ((button (button-at (1- (point)))))
                (should button)
                (should (equal (button-get button 'monad-info-file) file))
                (should (= (button-get button 'monad-info-line) 12))
                (should (= (button-get button 'monad-info-column) 5)))))
        (delete-file file)))))

(ert-deftest monad-cycle06-info-link-does-not-open-missing-file ()
  "Activating a stale location cannot create a spurious source buffer."
  (let ((button (make-hash-table :test #'eq)))
    (puthash 'monad-info-file "/nonexistent-cycle06-monad-file.mon" button)
    (puthash 'monad-info-line 1 button)
    (puthash 'monad-info-column 1 button)
    (cl-letf (((symbol-function 'button-get)
               (lambda (key property) (gethash property key))))
      (should-error (monad-info--visit-button button) :type 'user-error))))

(ert-deftest monad-cycle06-info-clearing-kills-only-owned-view ()
  "Disabling releases the information view and all local history."
  (monad-cycle06-info-with-source
    (monad-info-mode 1)
    (monad-info-show "A" "one")
    (let ((view monad-info--buffer))
      (should (buffer-live-p view))
      (monad-info-mode -1)
      (should-not (buffer-live-p view))
      (should-not monad-info--entries)
      (should (= monad-info--index -1)))))

(ert-deftest monad-cycle06-info-major-mode-change-releases-view ()
  "Changing away from Monad mode cleans the source-owned information view."
  (monad-cycle06-info-with-source
    (monad-info-mode 1)
    (monad-info-show "A" "one")
    (let ((view monad-info--buffer))
      (fundamental-mode)
      (should-not (buffer-live-p view)))))

(ert-deftest monad-cycle06-info-two-source-buffers-are-isolated ()
  "Independent Monad sources cannot overwrite each other's information."
  (let ((left (generate-new-buffer " *Monad info left*"))
        (right (generate-new-buffer " *Monad info right*")))
    (unwind-protect
        (cl-letf (((symbol-function 'display-buffer)
                   (lambda (&rest _args) nil)))
          (with-current-buffer left
            (monad-mode)
            (monad-info-mode 1)
            (monad-info-show "Left" "one"))
          (with-current-buffer right
            (monad-mode)
            (monad-info-mode 1)
            (monad-info-show "Right" "two"))
          (should-not (eq (buffer-local-value 'monad-info--buffer left)
                          (buffer-local-value 'monad-info--buffer right)))
          (with-current-buffer left
            (should (equal (caar monad-info--entries) "Left")))
          (with-current-buffer right
            (should (equal (caar monad-info--entries) "Right"))))
      (kill-buffer left)
      (kill-buffer right))))

;;; Package Registration

(provide 'monad-cycle06-info-test)
;;; monad-cycle06-info-test.el ends here
