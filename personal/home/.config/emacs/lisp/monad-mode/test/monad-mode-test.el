;;; monad-mode-test.el --- Regression tests for monad-mode -*- lexical-binding: t; -*-

;;; Commentary:

;; Correctness and latency-architecture tests for `monad-mode'.  These tests
;; intentionally exercise the same matcher and edit paths used by JIT font-lock.

;;; Code:

(require 'ert)
(require 'cl-lib)
(require 'font-lock)
(require 'monad-mode)

(defmacro monad-test-with-buffer (text &rest body)
  "Create a temporary Monad buffer containing TEXT and evaluate BODY."
  (declare (indent 1) (debug t))
  `(with-temp-buffer
     (insert ,text)
     (goto-char (point-min))
     (monad-mode)
     ,@body))

(defun monad-test--face-at-string (needle)
  "Return the effective face on the first character of NEEDLE."
  (goto-char (point-min))
  (search-forward needle)
  (get-char-property (- (point) (length needle)) 'face))

(defun monad-test--face-has-p (face expected)
  "Return non-nil when FACE contains or equals EXPECTED."
  (or (eq face expected)
      (and (listp face) (memq expected face))))

(ert-deftest monad-mode-fast-defaults-stay-fast ()
  "Optional secondary fontifiers must stay disabled by default."
  (monad-test-with-buffer "define x :: Int -> Int\n  x -> x\n"
    (should-not monad-enable-rainbow-delimiters)
    (should-not monad-enable-porg)
    (should-not monad-highlight-org-source-blocks)
    (should-not monad-hide-leading-ascii-alias)))

(ert-deftest monad-mode-commentary-cache-reuses-marker-pair ()
  "Hot code-position checks must not cons fresh Commentary bounds."
  (monad-test-with-buffer
      ";;; Commentary:\ntext\n;;; Code:\ndefine x :: Int\n"
    (let ((first (monad--commentary-section-cache-bounds)))
      (should (consp first))
      (should (markerp (car first)))
      (should (eq first (monad--commentary-section-cache-bounds))))))

(ert-deftest monad-mode-commentary-cache-survives-unrelated-edit ()
  "Ordinary source edits should preserve cached Commentary markers."
  (monad-test-with-buffer
      ";;; Commentary:\ntext\n;;; Code:\ndefine x :: Int\n"
    (let ((cache (monad--commentary-section-cache-bounds)))
      (goto-char (point-max))
      (insert "define y :: Int\n")
      (should (eq cache monad--commentary-section-cache)))))

(ert-deftest monad-mode-commentary-cache-invalidates-heading-edit ()
  "Editing a Commentary heading must invalidate cached boundaries."
  (monad-test-with-buffer
      ";;; Commentary:\ntext\n;;; Code:\ndefine x :: Int\n"
    (monad--commentary-section-cache-bounds)
    (goto-char (point-min))
    (search-forward "Commentary")
    (insert "X")
    (should-not monad--commentary-section-cache)))

(ert-deftest monad-mode-arrow-matcher-classifies-type-and-result-arrows ()
  "The one-pass arrow matcher should preserve both arrow faces."
  (monad-test-with-buffer
      "define [f :: Int -> Int] x -> x\n"
    (let (faces)
      (goto-char (point-min))
      (while (monad-arrow-matcher (point-max))
        (push monad--arrow-match-face faces))
      (setq faces (nreverse faces))
      (should (equal faces '(monad-type-arrow-face monad-arrow-face))))))

(ert-deftest monad-mode-fast-literal-matcher-keeps-literal-kinds ()
  "The combined literal scanner should find path, escape, and hex color."
  (monad-test-with-buffer
      "define p ./src/main.mon\ndefine e \\x1b[31m\ndefine c 0x7ad3a3ff\n"
    (let (faces)
      (goto-char (point-min))
      (while (monad-fast-literal-matcher (point-max))
        (push monad--fast-literal-match-face faces))
      (setq faces (nreverse faces))
      (should (eq (nth 0 faces) 'monad-path-literal-face))
      (should (eq (nth 1 faces) 'monad-escape-literal-face))
      (should (listp (nth 2 faces))))))

(ert-deftest monad-mode-asm-single-scanner-preserves-token-faces ()
  "One-pass asm scanning must still color instructions and registers."
  (monad-test-with-buffer
      "asm\n  movq %rax, %rbx\n  done: ret\n  ; comment\n"
    (syntax-propertize (point-max))
    (font-lock-ensure)
    (should (monad-test--face-has-p
             (monad-test--face-at-string "movq")
             'font-lock-keyword-face))
    (should (monad-test--face-has-p
             (monad-test--face-at-string "%rax")
             'font-lock-variable-name-face))
    (should (monad-test--face-has-p
             (monad-test--face-at-string "done")
             'font-lock-function-name-face))
    (should (monad-test--face-has-p
             (monad-test--face-at-string "; comment")
             'font-lock-comment-face))))

(ert-deftest monad-mode-normal-edit-never-forces-font-lock-ensure ()
  "Typing on the normal edit path must leave refontification to JIT lock."
  (monad-test-with-buffer "define x :: Int\n"
    (let ((calls 0))
      (cl-letf (((symbol-function 'font-lock-ensure)
                 (lambda (&rest _args) (cl-incf calls))))
        (goto-char (point-max))
        (insert "x")
        (run-hook-with-args 'post-self-insert-hook))
      (should (= calls 0)))))

(ert-deftest monad-mode-non-guard-edit-skips-guard-realignment ()
  "An unrelated edit must not enter the expensive guard alignment path."
  (monad-test-with-buffer
      "define alpha :: Int\n  1\n\ndefine beta :: Int\n  2\n"
    (let ((calls 0))
      (cl-letf (((symbol-function 'monad--guard-rail-align-block-near)
                 (lambda (&rest _args) (cl-incf calls))))
        (goto-char (point-max))
        (insert "x"))
      (should (= calls 0)))))

(ert-deftest monad-mode-fontification-is-idempotent ()
  "Repeated whole-buffer fontification must preserve visible faces."
  (monad-test-with-buffer
      ";;; Commentary:\nTODO: =code=\n;;; Code:\ndefine [f :: Int -> Int] x -> x\nasm\n  movq %rax, %rbx\n"
    (font-lock-ensure)
    (let ((first (buffer-substring (point-min) (point-max))))
      (font-lock-flush (point-min) (point-max))
      (font-lock-ensure)
      (should (equal-including-properties
               first (buffer-substring (point-min) (point-max)))))))

(ert-deftest monad-mode-fontifies-top-level-clause-heads ()
  "Signatures and equations with punctuation in names all get definition faces."
  (monad-test-with-buffer
      (concat
       "constraints-valid? : Int → [EqualityObligation] → Bool\n"
       "constraints-valid? _ [] = True\n"
       "constraints-valid? next [entry|rest] =\n"
       "    def id (obligation-id entry)\n"
       "    id >= 0 and id < next and not (constraint-id? id rest) and\n"
       "      constraints-valid? next rest\n\n"
       "valid-session? : (tel : PremiseTel) → (gamma : Scope) →\n"
       "                         (expression : JudgedExpr gamma) → (ty : Ty) →\n"
       "                         Session tel gamma expression ty → Bool\n"
       "valid-session? SessionValue revision next next-constraint entries obligations state =\n"
       "    revision >= 0 and next >= 0 and next-constraint >= 0 and\n"
       "      constraints-valid? next-constraint obligations and\n"
       "      unique-entries? entries and\n"
       "      valid-entries? state next entries and\n"
       "      paths-covered? (goal-paths state) entries and\n"
       "      length entries = length (goal-paths state)\n\n"
       "session-goals : (tel : PremiseTel) → (gamma : Scope) →\n"
       "                        (expression : JudgedExpr gamma) → (ty : Ty) →\n"
       "                        Session tel gamma expression ty → [GoalEntry]\n"
       "session-goals (SessionValue _ _ _ goals _ _) = goals\n\n"
       "goal-path-of : GoalKey → [GoalEntry] → GoalPath?\n"
       "goal-path-of _ [] = nil\n"
       "goal-path-of key [Registered candidate path|rest]\n"
       "    | same-key? key candidate = path\n"
       "    _ = goal-path-of key rest\n")
    (font-lock-ensure (point-min) (point-max))
    (dolist (entry '(("constraints-valid?" . 3)
                     ("valid-session?" . 2)
                     ("session-goals" . 2)
                     ("goal-path-of" . 3)))
      (goto-char (point-min))
      (let ((count 0))
        (while (re-search-forward
                (concat "^" (regexp-quote (car entry))) nil t)
          (should (monad-test--face-has-p
                   (get-char-property (match-beginning 0) 'face)
                   'monad-toplevel-declaration-face))
          (cl-incf count))
        (should (= count (cdr entry)))))
    (goto-char (point-min))
    (search-forward ": Int")
    (should (monad-test--face-has-p
             (get-char-property (- (point) (length ": Int")) 'face)
             'shadow))))

(provide 'monad-mode-test)
;;; monad-mode-test.el ends here
