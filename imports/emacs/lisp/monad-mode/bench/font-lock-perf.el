;;; font-lock-perf.el --- Monad font-lock benchmark harness -*- lexical-binding: t; -*-

;;; Commentary:

;; Measure whole-buffer, local-edit and declaration-matcher font-lock work.
;; Run from the repository root; MONAD_BENCH_UNITS controls fixture size.

;;; Code:

;; Run from the monad-mode repository root:
;;   emacs -Q --batch -L . -l bench/font-lock-perf.el
;;
;; Optional:
;;   MONAD_BENCH_UNITS=2000 emacs -Q --batch -L . -l bench/font-lock-perf.el

(require 'benchmark)
(require 'cl-lib)
(require 'profiler)

;; Keep the harness usable under -Q even when the package manager load-path is
;; not initialized.  The benchmark is about Monad's font-lock path, not the
;; rainbow-delimiters minor mode itself.
(unless (require 'rainbow-delimiters nil t)
  (defun rainbow-delimiters-mode (&optional _arg) nil)
  (provide 'rainbow-delimiters))

(load (expand-file-name "monad-mode.el" default-directory) nil 'nomessage)

(defconst monad-bench--unit
  (concat
   ";;; Commentary:\n"
   "| TODO: benchmark =code= commentary\n"
   ";;; Code:\n"
   "define [blend :: Color -> Color -> Color] x -> x\n"
   "define [path :: Path] ./src/runtime/module.mon\n"
   "define [esc :: String] \\x1b[31m\n"
   "define bg :: Color -> (Color 18 20 26 255)\n"
   "define fg :: U32 -> 0x7ad3a3ff\n"
   "layout Pair :doc pair layout\n"
   "  [left :: Int] left value\n"
   "  [right :: Int] right value\n"
   "class Ordered a\n"
   "  compare x y -> x\n"
   "define choose :: Int -> Int\n"
   "  x\n"
   "  ├─ x > 0 -> 1\n"
   "  ╰─▶ 0\n"
   "asm\n"
   "  movq %rax, %rbx\n"
   "  addq $16, %rax\n"
   "  .align 16\n"
   "  done: ret\n"
   "-| paragraph documentation\n"
   "still documentation\n\n")
  "Representative source fragment used by the benchmark.")

(defun monad-bench--units ()
  "Return the configured fixture size, with a minimum of one unit."
  (max 1 (string-to-number (or (getenv "MONAD_BENCH_UNITS") "750"))))

(defconst monad-bench--clause-unit
  (concat
   "constraints-valid? : Int -> [EqualityObligation] -> Bool\n"
   "constraints-valid? _ [] = True\n"
   "constraints-valid? next [entry|rest] =\n"
   "    constraints-valid? next rest\n"
   "valid-session? : (tel : PremiseTel) -> (gamma : Scope) -> Bool\n"
   "valid-session? SessionValue revision entries =\n"
   "    constraints-valid? revision entries and\n"
   "      unique-entries? entries\n"
   "session-goals : PremiseTel -> [GoalEntry]\n"
   "session-goals (SessionValue _ goals) = goals\n"
   "goal-path-of : GoalKey -> [GoalEntry] -> GoalPath?\n"
   "goal-path-of _ [] = nil\n"
   "goal-path-of key [Registered candidate path|rest]\n"
   "    | same-key? key candidate = path\n"
   "    _ = goal-path-of key rest\n\n")
  "Clause-heavy source unit for declaration-head matcher profiling.")

(defun monad-bench--clause-fixture ()
  "Build the configured clause-heavy source fixture."
  (let ((units
         (max 1 (string-to-number
                 (or (getenv "MONAD_BENCH_CLAUSE_UNITS") "250")))))
    (with-temp-buffer
      (dotimes (_ units)
        (insert monad-bench--clause-unit))
      (buffer-string))))

(defun monad-bench--fixture ()
  "Build the configured representative Monad source fixture."
  (with-temp-buffer
    (dotimes (_ (monad-bench--units))
      (insert monad-bench--unit))
    (buffer-string)))

(defun monad-bench--seconds (result)
  "Return elapsed seconds from a RESULT produced by `benchmark-run'."
  (car result))

(defun monad-bench--print-result (name result iterations)
  "Print NAME and timing data from RESULT over ITERATIONS."
  (let ((seconds (monad-bench--seconds result)))
    (princ (format "%-30s %9.6fs  %8.3fms/pass  gc=%d  gc-time=%0.6fs"
                   name seconds (* 1000.0 (/ seconds iterations))
                   (nth 1 result) (nth 2 result)))
    (princ "\n")))

(defun monad-bench--whole-fontify (text iterations)
  "Benchmark whole-buffer fontification of TEXT for ITERATIONS."
  (with-temp-buffer
    (insert text)
    (monad-mode)
    (font-lock-ensure)
    (benchmark-run iterations
      (font-lock-flush (point-min) (point-max))
      (font-lock-ensure (point-min) (point-max)))))

(defun monad-bench--declaration-scan (text iterations)
  "Benchmark declaration-matcher scans over TEXT for ITERATIONS."
  (with-temp-buffer
    (insert text)
    (monad-mode)
    (font-lock-ensure)
    (benchmark-run iterations
      (goto-char (point-min))
      (while (monad-toplevel-declaration-matcher (point-max))))))

(defun monad-bench--legacy-declaration-line-p ()
  "Return non-nil when the current declaration match has a supported body."
  (let ((rest (buffer-substring-no-properties
               (match-end 1) (line-end-position))))
    (or (string-match-p "\\`[ \t]*:[ \t]" rest)
        (string-match-p "[ \t]=\\(?:[ \t]\\|\\'\\)" rest)
        (save-excursion
          (forward-line 1)
          (looking-at-p "[ \t]+[^ \t\n]")))))

(defun monad-bench--legacy-declaration-matcher (limit)
  "Run the pre-index declaration matcher up to LIMIT."
  (catch 'found
    (while (re-search-forward monad--toplevel-declaration-regexp limit t)
      (let* ((beg (match-beginning 1))
             (end (match-end 1))
             (name (match-string-no-properties 1)))
        (when (and (not (monad--keyword-p name))
                   (monad-bench--legacy-declaration-line-p)
                   (monad--font-lock-code-position-p beg))
          (set-match-data (list beg end beg end))
          (goto-char end)
          (throw 'found t))))
    nil))

(defun monad-bench--legacy-declaration-scan (text iterations)
  "Benchmark the legacy declaration matcher over TEXT for ITERATIONS."
  (with-temp-buffer
    (insert text)
    (monad-mode)
    (font-lock-ensure)
    (benchmark-run iterations
      (goto-char (point-min))
      (while (monad-bench--legacy-declaration-matcher (point-max))))))

(defun monad-bench--fundamental-floor (text iterations)
  "Benchmark `fundamental-mode' fontification of TEXT for ITERATIONS."
  (with-temp-buffer
    (insert text)
    (fundamental-mode)
    (benchmark-run iterations
      ;; Mirror the same region traversal request.  Fundamental mode has no
      ;; keyword pipeline, making this an intentionally hard lower bound.
      (font-lock-flush (point-min) (point-max))
      (font-lock-ensure (point-min) (point-max)))))

(defun monad-bench--edit-cycle (text iterations)
  "Benchmark ITERATIONS of local edits and JIT fontification in TEXT."
  (with-temp-buffer
    (insert text)
    (monad-mode)
    (font-lock-ensure)
    (goto-char (/ (+ (point-min) (point-max)) 2))
    (beginning-of-line)
    (benchmark-run iterations
      (let ((p (point)))
        (insert "x")
        (delete-region p (1+ p))
        ;; Measure the JIT work the next redisplay would require around the
        ;; edited line, not an artificial whole-buffer refontification.
        (font-lock-ensure (line-beginning-position)
                          (min (point-max) (1+ (line-end-position))))))))

(defconst monad-bench--trace-functions
  '(monad-char-literal-matcher
    monad-commentary-code-matcher
    monad-commentary-section-matcher
    monad-class-default-method-matcher
    monad-arrow-matcher
    monad-guard-rail-matcher
    monad-box-comment-matcher
    monad-margin-note-matcher
    monad-leading-pipe-comment-matcher
    monad-block-comment-matcher
    monad-define-line-comment-matcher
    monad-test-string-matcher
    monad-wisp-typed-value-docstring-matcher
    monad-refinement-type-docstring-matcher
    monad-layout-docstring-matcher
    monad-fast-literal-matcher
    monad-color-literal-matcher
    monad-asm-token-matcher
    monad-metadata-keyword-matcher
    monad-metadata-link-matcher
    monad-alias-value-matcher
    monad-doc-metadata-payload-matcher
    monad-toplevel-declaration-matcher
    monad-bang-matcher
    monad-todo-matcher
    monad--font-lock-code-position-p
    monad--toplevel-declaration-line-p
    monad--type-arrow-position-p
    monad--commentary-section-cache-bounds
    monad--font-lock-match-regexp
    monad--syntax-ppss-at
    monad--guard-rail-after-change)
  "Hot-path functions counted by the non-timing trace pass.")

(defvar monad-bench--trace-counts nil
  "Per-function invocation counts from the most recent trace.")

(defvar monad-bench--trace-times nil
  "Per-function elapsed seconds from the most recent trace.")

(defun monad-bench--trace (text)
  "Count and time hot-path function calls while fontifying TEXT once."
  (setq monad-bench--trace-counts (make-hash-table :test #'eq))
  (setq monad-bench--trace-times (make-hash-table :test #'eq))
  (let (installed)
    (unwind-protect
        (progn
          (dolist (sym monad-bench--trace-functions)
            (when (fboundp sym)
              (let* ((target sym)
                     (wrapper
                      (lambda (old &rest args)
                        (let ((started (float-time)))
                          (unwind-protect
                              (apply old args)
                            (puthash target
                                     (1+ (gethash target
                                                  monad-bench--trace-counts 0))
                                     monad-bench--trace-counts)
                            (puthash target
                                     (+ (gethash target
                                                 monad-bench--trace-times 0.0)
                                        (- (float-time) started))
                                     monad-bench--trace-times))))))
                (advice-add target :around wrapper)
                (push (cons target wrapper) installed))))
          (with-temp-buffer
            (insert text)
            (monad-mode)
            (font-lock-ensure)))
      (dolist (entry installed)
        (advice-remove (car entry) (cdr entry)))))
  (princ "\nInstrumented hot-path trace (one full fontify; times include advice overhead):\n")
  (dolist (sym monad-bench--trace-functions)
    (let ((calls (gethash sym monad-bench--trace-counts 0))
          (seconds (gethash sym monad-bench--trace-times 0.0)))
      (princ (format "  %-42s calls=%-6d total=%8.3fms avg=%7.3fus\n"
                     sym calls (* 1000.0 seconds)
                     (if (> calls 0)
                         (* 1000000.0 (/ seconds calls))
                       0.0))))))

(defun monad-bench--profile (text)
  "Print the optional CPU profile for repeated fontification of TEXT."
  (when (getenv "MONAD_BENCH_CPU_PROFILE")
    (profiler-start 'cpu)
    (unwind-protect
        (dotimes (_ 3)
          (with-temp-buffer
            (insert text)
            (monad-mode)
            (font-lock-ensure)
            (font-lock-flush (point-min) (point-max))
            (font-lock-ensure (point-min) (point-max))))
      (profiler-stop))
    (profiler-report)
    (let ((buf (current-buffer)))
      (when (string-prefix-p "*CPU-Profiler-Report" (buffer-name buf))
        (with-current-buffer buf
          (goto-char (point-min))
          (profiler-report-expand-entry t)
          (princ "\nCPU profiler report:\n")
          (princ (buffer-substring-no-properties (point-min) (point-max))))))))

(let* ((text (monad-bench--fixture))
       (bytes (string-bytes text))
       (lines (1+ (cl-count ?\n text)))
       (clause-text (monad-bench--clause-fixture))
       (whole-iters 5)
       (edit-iters 200)
       (clause-scan-iters 5)
       (clause-fontify-iters 3)
       (clause-legacy-scan
        (monad-bench--legacy-declaration-scan clause-text clause-scan-iters))
       (floor (monad-bench--fundamental-floor text whole-iters))
       (whole (monad-bench--whole-fontify text whole-iters))
       (edit (monad-bench--edit-cycle text edit-iters))
       (clause-scan
        (monad-bench--declaration-scan clause-text clause-scan-iters))
       (clause-fontify
        (monad-bench--whole-fontify clause-text clause-fontify-iters)))
  (princ (format "Emacs %s; fixture: %d bytes, %d lines, %d units\n\n"
                 emacs-version
                 bytes lines (monad-bench--units)))
  (monad-bench--print-result "fundamental whole baseline" floor whole-iters)
  (monad-bench--print-result "monad whole refontify" whole whole-iters)
  (monad-bench--print-result "monad local edit cycle" edit edit-iters)
  (princ (format "\nClause fixture: %d bytes, %d lines, %d units\n"
                 (string-bytes clause-text)
                 (1+ (cl-count ?\n clause-text))
                 (max 1 (string-to-number
                         (or (getenv "MONAD_BENCH_CLAUSE_UNITS") "250")))))
  (monad-bench--print-result
   "declaration matcher only" clause-scan clause-scan-iters)
  (monad-bench--print-result
   "legacy declaration matcher" clause-legacy-scan clause-scan-iters)
  (princ
   (format "declaration matcher speedup: %.2fx\n"
           (/ (monad-bench--seconds clause-legacy-scan)
              (monad-bench--seconds clause-scan))))
  (monad-bench--print-result
   "clause fixture full fontify" clause-fontify clause-fontify-iters)
  (monad-bench--trace text)
  (monad-bench--profile text))

;;; font-lock-perf.el ends here
