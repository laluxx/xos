;;; matcher-profile.el --- Per-matcher font-lock timing for Monad -*- lexical-binding: t; -*-

;; Copyright (C) 2026 Monad contributors
;; SPDX-License-Identifier: GPL-3.0-or-later

;;; Commentary:

;; Headless companion to M-x monad-font-lock-profile-buffer.  Measures actual
;; matcher calls, successful matches, and accumulated time in a deterministic
;; synthetic source buffer.  No advice remains installed after each run.
;;
;; Usage: MONAD_BENCH_UNITS=400 make benchmark-matchers

;;; Code:

(require 'monad-mode)
(require 'monad-font-lock-profile)

;;; Fixture Generation

(defun monad-benchmark-matcher-source (units)
  "Return a representative Monad program containing UNITS declarations."
  (with-temp-buffer
    (dotimes (n units)
      (insert (format "define [identity-%d :: Int -> Int] x -> x\n" n))
      (insert (format "value-%d : Int → Int\n" n))
      (insert (format "value-%d x = identity-%d x\n" n n))
      (insert (format "asm\n  movq %%rax, %%rbx\n  label-%d: ret\n" n))
      (insert "-- TODO: sample #ff22aa\n\n"))
    (buffer-string)))

;;; Benchmark Execution

(defun monad-benchmark-matchers-run ()
  "Profile a synthetic Monad source buffer and print per-matcher results."
  (let* ((raw (getenv "MONAD_BENCH_UNITS"))
         (units (if raw (max 1 (string-to-number raw)) 200)))
    (with-temp-buffer
      (insert (monad-benchmark-matcher-source units))
      (monad-mode)
      (font-lock-mode 1)
      (princ (format "\nMonad matcher benchmark | %d units | %d bytes\n\n"
                     units (buffer-size)))
      (princ (monad-font-lock-profile-format
              (monad-font-lock-profile-measure 3))))))

(monad-benchmark-matchers-run)

;;; matcher-profile.el ends here
