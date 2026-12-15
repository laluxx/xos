;;; font-lock-simple-perf.el --- Minimal Monad JIT benchmark -*- lexical-binding: t; -*-

;;; Commentary:

;; Measure full-buffer and local-line JIT work on a small proof fixture.

;;; Code:

(require 'benchmark)
(require 'monad-mode)
(require 'monad-mode-performance-test)

(defun monad-simple-bench--run (iterations)
  "Benchmark ITERATIONS complete and local font-lock passes."
  (with-temp-buffer
    (dotimes (_ 200)
      (insert monad-performance-test--simple-proof-fixture))
    (monad-mode)
    (font-lock-ensure)
    (princ (format "simple fixture: %d chars, %d lines, feature-mask=%x\n"
                   (buffer-size) (line-number-at-pos (point-max))
                   monad--font-lock-feature-mask))
    (princ (format "whole: %S\n"
                   (benchmark-run iterations
                     (font-lock-flush (point-min) (point-max))
                     (font-lock-ensure (point-min) (point-max)))))
    (goto-char (/ (+ (point-min) (point-max)) 2))
    (princ (format "jit-line: %S\n"
                   (benchmark-run (* 20 iterations)
                     (font-lock-flush (line-beginning-position) (line-end-position))
                     (font-lock-ensure (line-beginning-position) (line-end-position)))))))

(monad-simple-bench--run
 (max 1 (string-to-number (or (getenv "MONAD_SIMPLE_BENCH_ITERS") "5"))))

;;; font-lock-simple-perf.el ends here
