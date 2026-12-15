;;; eldoc-perf.el --- Eldoc benchmark for monad-mode -*- lexical-binding: t; -*-

;;; Commentary:

;; Batch benchmark for the interactive Eldoc hot path.  It measures cold
;; lookup, repeated idle-cache hits, point movement, and edits.  Run with:
;;
;;   make benchmark-eldoc

;;; Code:

(require 'benchmark)
(require 'monad-mode)

(defconst monad-eldoc-bench--source
  (concat
   ";;; Code:\n"
   "(define ([blend :: Int -> Int -> Int] [x :: Int] [y :: Int])\n"
   "  (+ x y))\n"
   "define inc :: Int -> Int\n"
   "  x -> x + 1\n")
  "Small source fixture exercising local Eldoc lookups.")

(defun monad-eldoc-bench--seconds (iterations thunk)
  "Return elapsed seconds for ITERATIONS invocations of THUNK."
  (car (benchmark-run iterations (funcall thunk))))

(defun monad-eldoc-bench-run ()
  "Run Monad Eldoc microbenchmarks and print machine-readable results."
  (with-temp-buffer
    (insert monad-eldoc-bench--source)
    (monad-mode)
    (goto-char (point-min))
    (search-forward "+ x")
    (backward-char 1)
    ;; Prime syntax state and the cache independently from measured loops.
    (syntax-ppss)
    (setq monad--eldoc-cache-valid-p nil)
    (let* ((cold (monad-eldoc-bench--seconds
                  100
                  (lambda ()
                    (setq monad--eldoc-cache-valid-p nil)
                    (monad--eldoc-get-doc))))
           (warm (progn
                   (monad--eldoc-get-doc)
                   (monad-eldoc-bench--seconds
                    10000 #'monad--eldoc-get-doc)))
           (move (monad-eldoc-bench--seconds
                  1000
                  (lambda ()
                    (forward-char 1)
                    (monad--eldoc-get-doc)
                    (backward-char 1)
                    (monad--eldoc-get-doc)))))
      (princ (format "eldoc cold-100: %.6fs\n" cold))
      (princ (format "eldoc cached-10000: %.6fs\n" warm))
      (princ (format "eldoc move-1000x2: %.6fs\n" move))
      (princ (format "eldoc cache-speedup-per-call: %.2fx\n"
                     (/ (/ cold 100.0)
                        (max (/ warm 10000.0) 1e-9)))))))

(monad-eldoc-bench-run)

(provide 'eldoc-perf)
;;; eldoc-perf.el ends here
