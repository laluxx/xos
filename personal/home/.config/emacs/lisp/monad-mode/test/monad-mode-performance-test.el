;;; monad-mode-performance-test.el --- Performance guards for monad-mode -*- lexical-binding: t; -*-

;;; Commentary:

;; Stable ERT performance guards.  The default tests protect call topology and
;; edit-path behavior rather than wall-clock timing.  Set MONAD_PERF_STRICT=1
;; to additionally enable conservative timing budgets in CI or on a dev box.

;;; Code:

(require 'ert)
(require 'benchmark)
(require 'cl-lib)
(require 'monad-mode)

(defconst monad-performance-test--unit
  (concat
   ";;; Commentary:\n"
   "TODO: benchmark =code= commentary\n"
   ";;; Code:\n"
   "define [blend :: Color -> Color -> Color] x -> x\n"
   "define path ./src/runtime/module.mon\n"
   "define esc \\x1b[31m\n"
   "define fg 0x7ad3a3ff\n"
   "asm\n"
   "  movq %rax, %rbx\n"
   "  addq $16, %rax\n"
   "  done: ret\n\n")
  "Representative source unit used by ERT performance guards.")

(defun monad-performance-test--fixture (&optional units)
  "Return a representative source fixture with UNITS repetitions."
  (apply #'concat (make-list (or units 100) monad-performance-test--unit)))

(ert-deftest monad-performance-commentary-bounds-do-not-allocate-per-hit ()
  "Repeated Commentary-bound queries should return one cached object."
  (with-temp-buffer
    (insert (monad-performance-test--fixture 10))
    (monad-mode)
    (let ((first (monad--commentary-section-cache-bounds)))
      (dotimes (_ 1000)
        (should (eq first (monad--commentary-section-cache-bounds)))))))

(ert-deftest monad-performance-custom-matchers-respect-forward-progress ()
  "Custom font-lock matchers must finish at or beyond every returned match."
  (let ((text
         (concat
          monad-performance-test--unit
          "-| paragraph comment\nstill comment\n\n"
          "• margin note\n"
          "| top-level prose\n")))
    (dolist (matcher
             '(monad-char-literal-matcher
               monad-commentary-code-matcher
               monad-commentary-section-matcher
               monad-fast-literal-matcher
               monad-color-literal-matcher
               monad-guard-rail-matcher
               monad-box-comment-matcher
               monad-margin-note-matcher
               monad-class-default-method-matcher
               monad-arrow-matcher
               monad-test-string-matcher
               monad-asm-token-matcher
               monad-block-comment-matcher
               monad-define-line-comment-matcher
               monad-wisp-typed-value-docstring-matcher
               monad-refinement-type-docstring-matcher
               monad-layout-docstring-matcher
               monad-metadata-keyword-matcher
               monad-metadata-link-matcher
               monad-alias-value-matcher
               monad-doc-metadata-payload-matcher
               monad-leading-pipe-comment-matcher
               monad-todo-matcher
               monad-bang-matcher
               monad-toplevel-declaration-matcher))
      (with-temp-buffer
        (insert text)
        (monad-mode)
        (syntax-propertize (point-max))
        (goto-char (point-min))
        (catch 'done
          (dotimes (_ 512)
            (let ((before (point)))
              (unless (funcall matcher (point-max))
                (throw 'done nil))
              (should (> (match-end 0) before))
              (should (>= (point) (match-end 0)))))
          (ert-fail (format "%S produced too many matches" matcher)))))))

(ert-deftest monad-performance-keyword-regexp-is-precomputed ()
  "Mode activation must not rebuild the ordinary keyword regexp."
  (should (stringp monad--font-lock-keyword-regexp))
  (let ((calls 0))
    (cl-letf (((symbol-function 'regexp-opt)
               (lambda (&rest _args)
                 (cl-incf calls)
                 (error "regexp-opt should not run during mode setup"))))
      (with-temp-buffer
        (insert "define x :: Int\n")
        (monad-mode)))
    (should (= calls 0))))

(ert-deftest monad-performance-default-edit-hooks-cover-mode-caches ()
  "Install the required buffer-local cache and alignment invalidators."
  (with-temp-buffer
    (insert "define x :: Int\n")
    (monad-mode)
    (should (memq #'monad--commentary-cache-after-change after-change-functions))
    (should (memq #'monad--guard-rail-after-change after-change-functions))))

(ert-deftest monad-performance-declaration-matcher-does-not-copy-source-lines ()
  "Match a declaration head without allocating a line substring."
  (with-temp-buffer
    (insert "constraints-valid? : Int -> Bool\n")
    (monad-mode)
    (cl-letf (((symbol-function 'buffer-substring-no-properties)
               (lambda (&rest _args)
                 (error "Declaration matcher copied a source line"))))
      (goto-char (point-min))
      (should (monad-toplevel-declaration-matcher (point-max))))))


(ert-deftest monad-performance-default-mode-setup-does-not-load-optional-fontifiers ()
  "Default mode activation must not require optional fontification packages."
  (let ((optional-requires 0)
        (real-require (symbol-function 'require)))
    (cl-letf (((symbol-function 'require)
               (lambda (feature &optional filename noerror)
                 (when (memq feature '(org porg rainbow-delimiters))
                   (cl-incf optional-requires))
                 (funcall real-require feature filename noerror))))
      (with-temp-buffer
        (insert "define x :: Int\n")
        (monad-mode)))
    (should (= optional-requires 0))))

(ert-deftest monad-performance-strict-whole-fontify-budget ()
  "Optional coarse timing guard against catastrophic font-lock regressions."
  (skip-unless (equal (getenv "MONAD_PERF_STRICT") "1"))
  (let ((text (monad-performance-test--fixture 250)))
    (with-temp-buffer
      (insert text)
      (fundamental-mode)
      (let ((floor (car (benchmark-run 3
                          (font-lock-flush (point-min) (point-max))
                          (font-lock-ensure (point-min) (point-max))))))
        (erase-buffer)
        (insert text)
        (monad-mode)
        (font-lock-ensure)
        (let ((monad-time
               (car (benchmark-run 3
                      (font-lock-flush (point-min) (point-max))
                      (font-lock-ensure (point-min) (point-max))))))
          ;; Deliberately generous: catches explosions, not machine noise.
          (should (< monad-time (max 0.50 (* 40.0 (max floor 0.001))))))))))


(ert-deftest monad-performance-eldoc-idle-hit-is-one-lookup ()
  "Repeated Eldoc requests at unchanged point must perform one real lookup."
  (with-temp-buffer
    (insert "(define ([x :: Int]) x)\n")
    (monad-mode)
    (goto-char (point-min))
    (search-forward "x ::")
    (backward-char 4)
    (let ((calls 0)
          (real (symbol-function 'monad--eldoc-get-doc-uncached)))
      (cl-letf (((symbol-function 'monad--eldoc-get-doc-uncached)
                 (lambda ()
                   (cl-incf calls)
                   (funcall real))))
        (dotimes (_ 1000)
          (monad--eldoc-get-doc)))
      (should (= calls 1)))))

(ert-deftest monad-performance-param-type-lookup-allocates-no-temp-buffer ()
  "Typed-parameter Eldoc lookup must scan the source buffer directly."
  (with-temp-buffer
    (insert "(define ([x :: Int] [y :: Int]) (+ x y))\n")
    (monad-mode)
    (goto-char (point-min))
    (search-forward "+ x")
    (let ((calls 0))
      (cl-letf (((symbol-function 'generate-new-buffer)
                 (lambda (&rest _args)
                   (cl-incf calls)
                   (error "Temporary buffer allocation on Eldoc hot path"))))
        (should (equal (monad--extract-enclosing-param-type "x")
                       "[x :: Int]")))
      (should (= calls 0)))))

(ert-deftest monad-performance-param-type-miss-terminates-outward-walk ()
  "A missing parameter must terminate instead of revisiting one definition."
  (with-temp-buffer
    (insert "(define ([x :: Int] [y :: Int]) (+ x y))\n")
    (monad-mode)
    (goto-char (point-min))
    (search-forward "+ x")
    ;; This exact miss triggered the Cycle 3 infinite loop: header inspection
    ;; moved the traversal cursor inside the parameter list, causing the next
    ;; outward step to rediscover the same `define' forever.
    (should-not (monad--extract-enclosing-param-type "missing"))))

(ert-deftest monad-performance-eldoc-cache-invalidates-on-point-or-edit ()
  "Eldoc cache must be cheap without returning stale documentation."
  (with-temp-buffer
    (insert "define [x :: Int] 1\ndefine [y :: Int] 2\n")
    (monad-mode)
    (goto-char (point-min))
    (search-forward "x")
    (monad--eldoc-get-doc)
    (let ((point-a monad--eldoc-cache-point)
          (tick-a monad--eldoc-cache-tick))
      (forward-line 1)
      (search-forward "y")
      (monad--eldoc-get-doc)
      (should (/= point-a monad--eldoc-cache-point))
      (goto-char (point-max))
      (insert "\n")
      (monad--eldoc-get-doc)
      (should (/= tick-a monad--eldoc-cache-tick)))))


(defconst monad-performance-test--simple-proof-fixture
  "module Main\n\n; Types are values.  This finite type is the set {1, ..., 23}.\ntype small = {1..23}\n\ntype small :: Nat => {1..23}\n\nshow small\n\n; Lambda binders may carry explicit types.\ninteger-identity = λvalue : Int. value\nshow (integer-identity 23)\n\n; Ordinary definitions bind values.\nseq-id = λ[a]. a\nascii-identity = \\value. value\n\n[increment : (Int -> Int)] = λvalue : Int. value + 1\nproof-of-three = 3 : Int\nproof-of-identity = λ[value]. value : (Int -> Int)\n\ndefine preserve-proof :: Proof -> Proof\n  evidence -> evidence\n\nreturned-proof = preserve-proof proof-of-identity\nproof-vault = [proof-of-three proof-of-identity returned-proof]\n\ncontextual-proof = {x : Int} ⊢ x + 3 : Int\nequality-proof = {x : Int} ⊢ (λy. y + 3) 5 ≡ 8 : Int\n\nhigher-identity = λ[function]. function\nreturned-identity = (higher-identity identity)\nshow (identity [1 2 3])\nshow (identity {1 2 3})\nshow (identity ⌜1 2 3⌝)\nshow (returned-identity {4 5 6})\nshow *context*\nvalid-function-proof = λ[value]. value : (Int -> Int)\nshow valid-function-proof\nshow *context*\n"
  "Regression fixture for the ordinary proof/type syntax JIT path.")

(ert-deftest monad-performance-simple-proof-fixture-needs-no-specialized-scanners ()
  "Ordinary proof/type syntax must stay on the minimal font-lock path."
  (with-temp-buffer
    (insert monad-performance-test--simple-proof-fixture)
    (monad-mode)
    (should (zerop monad--font-lock-feature-mask))
    ;; This is also the concrete regression for the reported non-terminating
    ;; font-lock case: a complete pass must finish with ordinary font-lock.
    (font-lock-ensure (point-min) (point-max))))

(ert-deftest monad-performance-specialized-matchers-zero-search-on-simple-buffer ()
  "Disabled specialized matchers must not enter regexp search at all."
  (with-temp-buffer
    (insert monad-performance-test--simple-proof-fixture)
    (monad-mode)
    (dolist (matcher
             '(monad-class-default-method-matcher
               monad-guard-rail-matcher
               monad-box-comment-matcher
               monad-margin-note-matcher
               monad-test-string-matcher
               monad-asm-token-matcher
               monad-block-comment-matcher
               monad-wisp-typed-value-docstring-matcher
               monad-refinement-type-docstring-matcher
               monad-layout-docstring-matcher
               monad-metadata-keyword-matcher
               monad-metadata-link-matcher
               monad-leading-pipe-comment-matcher
               monad-commentary-code-matcher
               monad-char-literal-matcher
               monad-fast-literal-matcher
               monad-color-literal-matcher))
      (let ((searches 0)
            (real (symbol-function 're-search-forward)))
        (cl-letf (((symbol-function 're-search-forward)
                   (lambda (&rest args)
                     (cl-incf searches)
                     (apply real args))))
          (goto-char (point-min))
          (funcall matcher (point-max)))
        (unless (= searches 0)
          (ert-fail (format "%S performed %d regexp searches"
                            matcher searches)))))))

(ert-deftest monad-performance-feature-mask-grows-from-edited-line-only ()
  "Adding specialized syntax should enable its path without a root rescan."
  (with-temp-buffer
    (insert "define id :: Int -> Int\n  x -> x\n")
    (monad-mode)
    (should-not (monad--font-lock-feature-p monad--font-lock-feature-asm))
    (goto-char (point-max))
    (insert "asm\n  ret\n")
    (should (monad--font-lock-feature-p monad--font-lock-feature-asm))))

(ert-deftest monad-performance-no-asm-syntax-propertize-skips-asm-rules ()
  "Simple buffers must use the no-asm syntax-propertize path."
  (with-temp-buffer
    (insert monad-performance-test--simple-proof-fixture)
    (monad-mode)
    (let ((plain 0) (asm 0))
      (cl-letf (((symbol-function 'monad--syntax-propertize-character-literals)
                 (lambda (&rest _args) (cl-incf plain)))
                ((symbol-function 'monad--syntax-propertize-with-asm)
                 (lambda (&rest _args) (cl-incf asm))))
        (monad-syntax-propertize (point-min) (point-max)))
      (should (= plain 0))
      (should (= asm 0)))))

(provide 'monad-mode-performance-test)
;;; monad-mode-performance-test.el ends here
