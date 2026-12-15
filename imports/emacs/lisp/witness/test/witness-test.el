;;; witness-test.el --- Tests for Witness -*- lexical-binding: t; -*-

(require 'ert)
(require 'witness)
(require 'witness-org)


(defmacro witness-test--without-diagnostics (&rest body)
  "Evaluate BODY while suppressing diagnostics expected by negative tests."
  (declare (indent 0) (debug t))
  `(cl-letf (((symbol-function 'display-warning)
              (lambda (&rest _arguments) nil)))
     ,@body))

(defun witness-test--dispose-buffer (buffer)
  "Dispose BUFFER without exercising persistence policy during fixture teardown.

Negative tests deliberately create sidecar conflicts which are supposed to make
normal protected buffer killing fail.  Test cleanup is not a user lifecycle
boundary, so it must detach Witness first and then kill the fixture.  This
keeps one test's intentionally conflicted live buffer from contaminating the
global candidate universe of later tests."
  (when (buffer-live-p buffer)
    (with-current-buffer buffer
      (let ((witness-persist-on-mode-disable nil)
            (witness-protect-kill-checkpoint nil))
        (when witness-mode
          (witness-mode -1))
        (set-buffer-modified-p nil)))
    (kill-buffer buffer)))

(defmacro witness-test--with-temp-file (contents &rest body)
  "Visit a temporary file containing CONTENTS, then evaluate BODY."
  (declare (indent 1) (debug t))
  `(let* ((directory (make-temp-file "witness-test-" t))
          ;; Mode setup installs/removes shutdown hooks.  Keep those mutations
          ;; local so running ERT inside a real Emacs cannot perturb the user's
          ;; existing Witness shutdown protection.
          (kill-emacs-hook (copy-sequence kill-emacs-hook))
          (file (expand-file-name "sample.c" directory))
          (witness-persist-policy 'kill)
          (witness-protect-kill-checkpoint t)
          (witness-sidecar-file-function
           #'witness-default-sidecar-file)
          (witness-index-file
           (expand-file-name "central-index.el" directory))
          (witness-index-roots (list directory))
          (witness-index-auto-refresh nil)
          (witness-index-prune-on-refresh nil)
          ;; Global live buffers are part of the search universe.  Isolate them
          ;; just like the on-disk central index so tests cannot influence one
          ;; another through intentionally retained/conflicted fixtures.
          (witness--live-buffers nil)
          (witness-index--files (make-hash-table :test #'equal))
          (witness-index--loaded nil)
          (witness-index--scan-queue nil)
          (witness-index--scan-seen nil)
          (witness-index--scan-timer nil)
          (witness-index--scan-running nil)
          (witness-index--scan-processed 0)
          (witness-index--scan-checkpoint 0))
     (unwind-protect
         (progn
           (with-temp-file file (insert ,contents))
           (find-file file)
           ,@body)
       (when-let* ((buffer (find-buffer-visiting file)))
         (witness-test--dispose-buffer buffer))
       (ignore-errors (delete-directory directory t)))))

(ert-deftest witness-live-marker-follows-edits ()
  (witness-test--with-temp-file "alpha\nbeta\ngamma\n"
    (witness-mode 1)
    (goto-char (point-min))
    (search-forward "beta")
    (goto-char (match-beginning 0))
    (let ((original (point)))
      (witness-set "beta")
      (goto-char (point-min))
      (insert "prefix\n")
      (should (= (marker-position (witness-marker "beta"))
                 (+ original (length "prefix\n")))))))

(ert-deftest witness-set-accumulates-distinct-witnesses ()
  "Creating a new witness must preserve every existing witness in the file."
  (witness-test--with-temp-file "alpha
beta
gamma
"
    (witness-mode 1)
    (goto-char (point-min))
    (witness-set "alpha")
    (search-forward "beta")
    (goto-char (match-beginning 0))
    (witness-set "beta")
    (search-forward "gamma")
    (goto-char (match-beginning 0))
    (witness-set "gamma")
    (should (equal (witness-names) '("alpha" "beta" "gamma")))
    (should (= (hash-table-count witness--entries) 3))
    (should (= (length (witness-index-records)) 3))
    (should (= (length (witness-consult--global-candidates)) 3))))

(ert-deftest witness-set-refuses-silent-replacement ()
  "Reusing a name must never silently move or replace a witness."
  (witness-test--with-temp-file "alpha
beta
"
    (witness-mode 1)
    (goto-char (point-min))
    (let ((original (point)))
      (witness-set "stable")
      (search-forward "beta")
      (goto-char (match-beginning 0))
      (should-error (witness-set "stable") :type 'user-error)
      (should (= (marker-position (witness-marker "stable")) original))
      (should (equal (witness-names) '("stable"))))))

(ert-deftest witness-multiple-witnesses-survive-kill-and-reload ()
  "Several witnesses in one file must survive sidecar and central-cache reload."
  (witness-test--with-temp-file "alpha
beta
gamma
"
    (witness-mode 1)
    (goto-char (point-min))
    (witness-set "alpha")
    (search-forward "beta")
    (goto-char (match-beginning 0))
    (witness-set "beta")
    (search-forward "gamma")
    (goto-char (match-beginning 0))
    (witness-set "gamma")
    (let ((file buffer-file-name))
      (kill-buffer (current-buffer))
      (setq witness-index--files (make-hash-table :test #'equal)
            witness-index--loaded nil)
      (witness-index-load)
      (should (= (length (witness-index-records)) 3))
      (find-file file)
      (witness-mode 1)
      (should (equal (witness-names) '("alpha" "beta" "gamma")))
      (dolist (name '("alpha" "beta" "gamma"))
        (should (= (length (witness-index-find name file)) 1))))))

(ert-deftest witness-kill-policy-does-not-write-on-save ()
  (witness-test--with-temp-file "alpha\nbeta\n"
    (witness-mode 1)
    (goto-char (point-min))
    (witness-set "start")
    (save-buffer)
    (let ((sidecar (witness-sidecar-file)))
      (should-not (file-exists-p sidecar))
      (kill-buffer (current-buffer))
      (should (file-exists-p sidecar)))))

(ert-deftest witness-roundtrip-reconstructs-marker ()
  (witness-test--with-temp-file "alpha\nbeta\ngamma\n"
    (witness-mode 1)
    (search-forward "beta")
    (goto-char (match-beginning 0))
    (let ((expected (point))
          (file buffer-file-name))
      (witness-set "beta")
      (kill-buffer (current-buffer))
      (find-file file)
      (witness-mode 1)
      (should (= (marker-position (witness-marker "beta")) expected))
      (should (eq (witness-status "beta") 'exact)))))

(ert-deftest witness-relocates-after-external-edit ()
  (witness-test--with-temp-file "alpha\nbeta\ngamma\n"
    (witness-mode 1)
    (search-forward "beta")
    (goto-char (match-beginning 0))
    (witness-set "beta")
    (let ((file buffer-file-name))
      (kill-buffer (current-buffer))
      (with-temp-buffer
        (insert "new-one\nnew-two\n")
        (insert-file-contents file)
        (write-region (point-min) (point-max) file nil 'silent))
      (find-file file)
      (witness-mode 1)
      (goto-char (witness-marker "beta"))
      (should (looking-at-p "beta"))
      (should (eq (witness-status "beta") 'relocated)))))

(ert-deftest witness-refuses-sidecar-clobber ()
  (witness-test--without-diagnostics
    (witness-test--with-temp-file "alpha\nbeta\n"
      (witness-mode 1)
      (witness-set "start")
      (witness-save)
      (let ((sidecar (witness-sidecar-file)))
        (with-temp-buffer
          (insert ";; external writer\n(:witness-format 1 :witnesses ())\n")
          (write-region (point-min) (point-max) sidecar nil 'silent))
        (goto-char (point-max))
        (witness-set "end")
        (should-error (witness-save) :type 'witness-conflict)))))

(ert-deftest witness-does-not-evaluate-sidecar-data ()
  (witness-test--without-diagnostics
    (witness-test--with-temp-file "alpha\n"
      (let ((sidecar (witness-sidecar-file))
            (witness-test--executed nil))
        (with-temp-file sidecar
          (insert "#.(setq witness-test--executed t)"))
        (witness-mode 1)
        (should-not witness-test--executed)))))

(ert-deftest witness-org-follow-resolves-relative-file ()
  (let* ((directory (make-temp-file "witness-org-test-" t))
         (kill-emacs-hook (copy-sequence kill-emacs-hook))
         (source (expand-file-name "source.c" directory))
         (org-file (expand-file-name "notes.org" directory))
         (witness-persist-policy 'kill)
         (witness-index-file
          (expand-file-name "central-index.el" directory))
         (witness-index-roots (list directory))
         (witness-index-auto-refresh nil)
         (witness--live-buffers nil)
         (witness-index--files (make-hash-table :test #'equal))
         (witness-index--loaded nil)
         (witness-index--scan-queue nil)
         (witness-index--scan-seen nil)
         (witness-index--scan-timer nil)
         (witness-index--scan-running nil)
         (witness-index--scan-processed 0)
         (witness-index--scan-checkpoint 0))
    (unwind-protect
        (progn
          (with-temp-file source (insert "alpha\nbeta\ngamma\n"))
          (find-file source)
          (witness-mode 1)
          (search-forward "beta")
          (goto-char (match-beginning 0))
          (witness-set "beta")
          (kill-buffer (current-buffer))
          (with-temp-file org-file
            (insert "[[witness:source.c::beta][beta]]\n"))
          (find-file org-file)
          (witness-org-follow "source.c::beta" nil)
          (should (equal (expand-file-name buffer-file-name) source))
          (should (looking-at-p "beta")))
      (dolist (file (list source org-file))
        (when-let* ((buffer (find-buffer-visiting file)))
          (witness-test--dispose-buffer buffer)))
      (ignore-errors (delete-directory directory t)))))

(ert-deftest witness-refreshes-sidecar-after-verified-external-edit ()
  (witness-test--with-temp-file "alpha\nbeta\ngamma\n"
    (witness-mode 1)
    (search-forward "beta")
    (goto-char (match-beginning 0))
    (witness-set "beta")
    (let ((file buffer-file-name))
      (kill-buffer (current-buffer))
      (with-temp-buffer
        (insert-file-contents file)
        (goto-char (point-max))
        (insert "delta\n")
        (write-region (point-min) (point-max) file nil 'silent))
      (find-file file)
      (witness-mode 1)
      (should (eq (witness-status "beta") 'verified))
      (should (witness--needs-write-p))
      (kill-buffer (current-buffer))
      (find-file file)
      (witness-mode 1)
      (should (eq (witness-status "beta") 'exact)))))

(ert-deftest witness-rejects-ambiguous-relocation ()
  (witness-test--with-temp-file "aaaa\nTARGET\nzzzz\n"
    (witness-mode 1)
    (search-forward "TARGET")
    (goto-char (match-beginning 0))
    (witness-set "target")
    (let ((file buffer-file-name))
      (kill-buffer (current-buffer))
      (with-temp-buffer
        (insert "xxxx\naaaa\nTARGET\nzzzz\n\naaaa\nTARGET\nzzzz\n")
        (write-region (point-min) (point-max) file nil 'silent))
      (find-file file)
      (witness-mode 1)
      (should (eq (witness-status "target") 'stale))
      (should-error (witness-jump "target") :type 'user-error)
      (witness-set-insertion-type "target" nil)
      (should-error (witness-save)
                    :type 'witness-state-error)
      (goto-char (point-min))
      (search-forward "TARGET")
      (goto-char (match-beginning 0))
      (witness-reanchor "target")
      (should (eq (witness-status "target") 'live))
      (should (witness-save)))))

(ert-deftest witness-invalid-sidecar-cannot-be-clobbered ()
  (witness-test--without-diagnostics
    (witness-test--with-temp-file "alpha\n"
      (let ((sidecar (witness-sidecar-file)))
        (with-temp-file sidecar
          (insert "#.(message \"must not run\")"))
        (witness-mode 1)
        (witness-set "start")
        (should-error (witness-save) :type 'witness-conflict)))))

(ert-deftest witness-org-store-new-populates-stored-links ()
  (witness-test--with-temp-file "alpha\n"
    (witness-mode 1)
    (let ((org-stored-links nil))
      (witness-org-store-new "start")
      (let ((link (caar org-stored-links)))
        (should (string-prefix-p "witness:" link))
        (should (string-suffix-p "::start" link))))))



(defun witness-test--face-at-p (position face)
  "Return non-nil when FACE is present at POSITION."
  (let ((value (get-text-property position 'face)))
    (if (listp value)
        (memq face value)
      (eq value face))))

(ert-deftest witness-development-output-colors-pass-and-fail ()
  "Only ERT status words receive success/error faces."
  (with-temp-buffer
    (insert "   passed [ 1/2]  one  (0.001 sec)
")
    (let ((passed (save-excursion
                    (goto-char (point-min))
                    (search-forward "passed")
                    (match-beginning 0)))
          (passed-progress (save-excursion
                             (goto-char (point-min))
                             (search-forward "[")
                             (match-beginning 0))))
      (insert "   FAILED [ 2/2]  two  (0.001 sec)
")
      (let ((failed (save-excursion
                      (goto-char (point-min))
                      (search-forward "FAILED")
                      (match-beginning 0)))
            (failed-progress (save-excursion
                               (goto-char (point-min))
                               (search-forward "[" nil nil 2)
                               (match-beginning 0))))
        (insert "Ran 2 tests, 2 results as expected, 0 unexpected
")
        (let ((summary (line-beginning-position 0))
              (compilation-filter-start (point-min))
              (witness-colorize-test-compilation t))
          (witness--colorize-test-compilation-chunk)
          (should (witness-test--face-at-p passed 'success))
          (should-not (witness-test--face-at-p passed-progress 'success))
          (should (witness-test--face-at-p failed 'error))
          (should-not (witness-test--face-at-p failed-progress 'error))
          (should-not (witness-test--face-at-p summary 'success))
          (should-not (witness-test--face-at-p summary 'error)))))))

(ert-deftest witness-completion-reader-sees-current-witnesses ()
  (witness-test--with-temp-file "alpha\nbeta\n"
    (witness-mode 1)
    (witness-set "target")
    (let (seen)
      (cl-letf (((symbol-function 'completing-read)
                 (lambda (_prompt collection &rest _)
                   (setq seen (all-completions "" collection))
                   "target")))
        (should (equal (witness--read-name-basic) "target"))
        (should (equal seen '("target")))))))

(ert-deftest witness-consult-cell-formatting-has-stable-width ()
  "Display cells keep exact widths and preserve the useful end of paths."
  (should (= (string-width (witness-consult--fit-cell "abc" 8)) 8))
  (should (= (string-width (witness-consult--fit-cell "abcdefghijk" 8)) 8))
  (let ((path (witness-consult--truncate-left
               "~/very/long/project/src/compiler.c" 18)))
    (should (<= (string-width path) 18))
    (should (string-suffix-p "compiler.c" path))))

(ert-deftest witness-consult-candidates-retain-entry-identity ()
  (witness-test--with-temp-file "alpha\nbeta\n"
    (witness-mode 1)
    (search-forward "beta")
    (goto-char (match-beginning 0))
    (witness-set "target")
    (let* ((candidates (witness-consult--candidates))
           (candidate (car candidates))
           (entry (witness-consult--lookup "target" candidates))
           (annotation
            (witness-consult--annotation candidates candidate)))
      (should (equal (substring-no-properties candidate) "target"))
      (should entry)
      (should (equal (witness--entry-name entry) "target"))
      (should (stringp annotation))
      (should (string-match-p "live" annotation)))))

(ert-deftest witness-consult-global-layout-aligns-every-column ()
  "Global candidate rows share one set of Vertico table column stops."
  (let* ((records
          (list
           (witness-index-record-create
            :name "a"
            :file "/tmp/short.c"
            :line 2 :column 1 :context "short" :status 'cached)
           (witness-index-record-create
            :name "compiler.pattern.unification"
            :file "/tmp/a/much/longer/source/path/compiler.c"
            :line 12003 :column 44 :context "long context" :status 'live)))
         candidates)
    (cl-letf (((symbol-function 'witness-index-records)
               (lambda () records)))
      (setq candidates (witness-consult--global-candidates)))
    (should (= (length candidates) 2))
    (let ((layout-a (get-text-property 0 'witness-layout
                                       (nth 0 candidates)))
          (layout-b (get-text-property 0 'witness-layout
                                       (nth 1 candidates))))
      (should (equal layout-a layout-b))
      (should (< (plist-get layout-a :file-start)
                 (plist-get layout-a :position-start)))
      (should (< (plist-get layout-a :position-start)
                 (plist-get layout-a :state-start)))
      (should (< (plist-get layout-a :state-start)
                 (plist-get layout-a :context-start))))
    (dolist (candidate candidates)
      (let* ((record (get-text-property 0 'witness-index-record candidate))
             (name (witness-index-record-name record))
             (separator (length name))
             (align (get-text-property separator 'display candidate)))
        (should (equal align
                       `(space :align-to
                               (+ left
                                  ,(plist-get
                                    (get-text-property 0 'witness-layout
                                                       candidate)
                                    :file-start)))))))))

(ert-deftest witness-jump-pushes-origin-to-mark-ring ()
  (witness-test--with-temp-file "alpha\nbeta\ngamma\n"
    (witness-mode 1)
    (search-forward "beta")
    (goto-char (match-beginning 0))
    (witness-set "target")
    (goto-char (point-min))
    (let ((origin (point))
          (witness-push-mark-before-jump t))
      (witness-jump "target")
      (should (looking-at-p "beta"))
      (should (= (mark t) origin)))))


(defmacro witness-test--with-temp-index (&rest body)
  "Evaluate BODY with an isolated global witness index and filesystem root."
  (declare (indent 0) (debug t))
  `(let* ((index-root (make-temp-file "witness-index-test-" t))
          (kill-emacs-hook (copy-sequence kill-emacs-hook))
          (witness-index-file
           (expand-file-name "central-index.el" index-root))
          (witness-index-roots (list index-root))
          (witness-index-ignored-directory-names nil)
          (witness-index-ignored-paths nil)
          (witness-index-auto-refresh nil)
          (witness-index-prune-on-refresh nil)
          (witness-persist-policy 'kill)
          (witness-protect-kill-checkpoint t)
          (witness--live-buffers nil)
          (witness-index--files (make-hash-table :test #'equal))
          (witness-index--loaded nil)
          (witness-index--scan-queue nil)
          (witness-index--scan-seen nil)
          (witness-index--scan-timer nil)
          (witness-index--scan-running nil)
          (witness-index--scan-processed 0)
          (witness-index--scan-checkpoint 0))
     (unwind-protect
         (progn ,@body)
       (when (timerp witness-index--scan-timer)
         (cancel-timer witness-index--scan-timer))
       (dolist (buffer (buffer-list))
         (when-let* ((file (buffer-file-name buffer)))
           (when (file-in-directory-p file index-root)
             (witness-test--dispose-buffer buffer))))
       (ignore-errors (delete-directory index-root t)))))




(ert-deftest witness-kill-modified-buffer-checkpoints-and-retains ()
  "Kill policy checkpoints witnesses even when source text is still modified."
  (witness-test--with-temp-index
    (let ((source (expand-file-name "sample.c" index-root)))
      (with-temp-file source (insert "alpha
beta
gamma
"))
      (find-file source)
      (witness-mode 1)
      (search-forward "beta")
      (goto-char (match-beginning 0))
      (witness-set "modified.kill")
      ;; Move the live marker using unsaved source edits.  The kill boundary
      ;; must checkpoint this dying buffer snapshot instead of dropping it.
      (goto-char (point-min))
      (insert "unsaved-prefix
")
      (should (buffer-modified-p))
      (kill-buffer (current-buffer))
      (should (file-exists-p
               (funcall witness-sidecar-file-function source)))
      (let ((records (witness-index-find "modified.kill")))
        (should (= (length records) 1))
        (should (eq (witness-index-record-source (car records))
                    'cache)))
      ;; The actual global jump candidate universe must retain it too, not just
      ;; the lower-level index lookup.
      (should (= (length (witness-consult--global-candidates)) 1))
      (should (string-match-p
               "modified\.kill"
               (car (witness-consult--global-candidates))))
      ;; Throw away the RAM index: the record must survive from serialized
      ;; state, then reconstruct against the unchanged on-disk source.
      (setq witness-index--files (make-hash-table :test #'equal)
            witness-index--loaded nil)
      (witness-index-load)
      (should (= (length (witness-index-find "modified.kill")) 1))
      (find-file source)
      (witness-mode 1)
      (should (member (witness-status "modified.kill")
                      '(verified relocated exact)))
      (should (string= (buffer-substring-no-properties
                        (marker-position
                         (witness-marker "modified.kill"))
                        (+ (marker-position
                            (witness-marker "modified.kill")) 4))
                       "beta")))))

(ert-deftest witness-kill-handoff-repairs-cache-without-rewrite ()
  "A no-op kill still hands an already-current sidecar to the global cache."
  (witness-test--with-temp-index
    (let ((source (expand-file-name "sample.c" index-root)))
      (with-temp-file source (insert "alpha
beta
"))
      (find-file source)
      (witness-mode 1)
      (search-forward "beta")
      (goto-char (match-beginning 0))
      (witness-set "handoff.current")
      (witness-save)
      ;; Simulate a missing in-memory/serialized acceleration cache while the
      ;; source-of-truth sidecar is already current and needs no rewrite.
      (setq witness-index--files (make-hash-table :test #'equal)
            witness-index--loaded t)
      (when (file-exists-p witness-index-file)
        (delete-file witness-index-file))
      (kill-buffer (current-buffer))
      (should (= (length (witness-index-find "handoff.current")) 1))
      (should (= (length (witness-consult--global-candidates)) 1))
      (should (file-exists-p witness-index-file))
      (setq witness-index--files (make-hash-table :test #'equal)
            witness-index--loaded nil)
      (witness-index-load)
      (should (= (length (witness-index-find "handoff.current")) 1)))))

(ert-deftest witness-kill-checkpoint-failure-does-not-detach-live-state ()
  "A failed strict kill checkpoint must not silently discard live witnesses."
  (witness-test--with-temp-index
    (let ((source (expand-file-name "sample.c" index-root)))
      (with-temp-file source (insert "alpha
beta
"))
      (find-file source)
      (witness-mode 1)
      (search-forward "beta")
      (goto-char (match-beginning 0))
      (witness-set "protected.kill")
      ;; Create a sidecar behind Witness's back so the optimistic
      ;; concurrency guard rejects the checkpoint.
      (with-temp-file (witness-sidecar-file)
        (insert "(:foreign-state t)
"))
      (let ((buffer (current-buffer)))
        (should-error (kill-buffer buffer) :type 'witness-conflict)
        (should (buffer-live-p buffer))
        (should (memq buffer witness--live-buffers))
        (with-current-buffer buffer
          (should (witness-marker "protected.kill")))))))

(ert-deftest witness-global-index-cache-does-not-evaluate-data ()
  "The serialized acceleration cache is data and cannot execute reader forms."
  (witness-test--with-temp-index
    (let ((witness-test--executed nil))
      (with-temp-file witness-index-file
        (insert "#.(setq witness-test--executed t)"))
      (witness-test--without-diagnostics
        (witness-index-load))
      (should-not witness-test--executed)
      (should (= (hash-table-count witness-index--files) 0)))))

(ert-deftest witness-global-index-retains-witness-after-kill ()
  "Killing a persisted source buffer must not evict its global cache record."
  (witness-test--with-temp-index
    (let ((source (expand-file-name "sample.c" index-root)))
      (with-temp-file source (insert "alpha
beta
gamma
"))
      (find-file source)
      (witness-mode 1)
      (search-forward "beta")
      (goto-char (match-beginning 0))
      (witness-set "retained.global")
      (witness-save)
      (should (= (length (witness-index-find "retained.global")) 1))
      (kill-buffer (current-buffer))
      (let ((records (witness-index-find "retained.global")))
        (should (= (length records) 1))
        (should (eq (witness-index-record-source (car records))
                    'cache)))
      ;; Prove it survived as serialized state, not merely as RAM state.
      (setq witness-index--files (make-hash-table :test #'equal)
            witness-index--loaded nil)
      (witness-index-load)
      (let ((records (witness-index-find "retained.global")))
        (should (= (length records) 1))
        (should (equal (witness-index-record-file (car records))
                       source))))))

(ert-deftest witness-global-index-kill-policy-persists-and-retains ()
  "Normal kill-time persistence must populate the global cache before death."
  (witness-test--with-temp-index
    (let ((source (expand-file-name "sample.c" index-root)))
      (with-temp-file source (insert "alpha
beta
"))
      (find-file source)
      (witness-mode 1)
      (search-forward "beta")
      (goto-char (match-beginning 0))
      (witness-set "kill.persisted")
      ;; No explicit `witness-save': buffer kill is the durability edge.
      (kill-buffer (current-buffer))
      (should (= (length (witness-index-find "kill.persisted")) 1))
      (setq witness-index--files (make-hash-table :test #'equal)
            witness-index--loaded nil)
      (witness-index-load)
      (should (= (length (witness-index-find "kill.persisted")) 1)))))

(ert-deftest witness-global-index-load-retains-preexisting-sidecar ()
  "Opening an indexed file repairs a missing central cache from its sidecar."
  (witness-test--with-temp-index
    (let ((source (expand-file-name "sample.c" index-root)))
      (with-temp-file source (insert "alpha
beta
"))
      (find-file source)
      (witness-mode 1)
      (search-forward "beta")
      (goto-char (match-beginning 0))
      (witness-set "load.repair")
      (witness-save)
      (kill-buffer (current-buffer))
      ;; Simulate a lost acceleration cache while keeping the source-of-truth
      ;; sidecar intact.
      (setq witness-index--files (make-hash-table :test #'equal)
            witness-index--loaded t)
      (when (file-exists-p witness-index-file)
        (delete-file witness-index-file))
      (find-file source)
      (witness-mode 1)
      (should (= (length (witness-index-find "load.repair")) 1))
      (kill-buffer (current-buffer))
      (should (file-exists-p witness-index-file))
      (setq witness-index--files (make-hash-table :test #'equal)
            witness-index--loaded nil)
      (witness-index-load)
      (should (= (length (witness-index-find "load.repair")) 1)))))

(ert-deftest witness-global-index-retains-one-killed-among-live-buffers ()
  "Killing one source retains its cache while another source stays live."
  (witness-test--with-temp-index
    (let* ((one (expand-file-name "one.c" index-root))
           (two (expand-file-name "two.c" index-root))
           one-buffer two-buffer)
      (with-temp-file one (insert "ONE\n"))
      (with-temp-file two (insert "TWO\n"))
      (setq one-buffer (find-file-noselect one))
      (with-current-buffer one-buffer
        (witness-mode 1)
        (goto-char (point-min))
        (witness-set "one.live"))
      (setq two-buffer (find-file-noselect two))
      (with-current-buffer two-buffer
        (witness-mode 1)
        (goto-char (point-min))
        (witness-set "two.live"))
      ;; The first buffer dies and crosses the normal kill-time durability
      ;; boundary; the second remains an unsaved-in-index live overlay.
      (kill-buffer one-buffer)
      (let ((one-records (witness-index-find "one.live"))
            (two-records (witness-index-find "two.live")))
        (should (= (length one-records) 1))
        (should (= (length two-records) 1))
        (should (eq (witness-index-record-source (car one-records))
                    'cache))
        (should (eq (witness-index-record-source (car two-records))
                    'live)))
      ;; Once the second buffer dies both records must be durable and survive
      ;; throwing away every in-memory index object.
      (kill-buffer two-buffer)
      (setq witness-index--files (make-hash-table :test #'equal)
            witness-index--loaded nil)
      (witness-index-load)
      (should (= (length (witness-index-find "one.live")) 1))
      (should (= (length (witness-index-find "two.live")) 1)))))

(ert-deftest witness-global-index-duplicate-names-survive-buffer-kills ()
  "Same witness names in different files remain distinct after both close."
  (witness-test--with-temp-index
    (dolist (name '("one.c" "two.c"))
      (let ((source (expand-file-name name index-root)))
        (with-temp-file source (insert "TARGET
"))
        (find-file source)
        (witness-mode 1)
        (goto-char (point-min))
        (witness-set "same.retained")
        (witness-save)
        (kill-buffer (current-buffer))))
    (let ((records (witness-index-find "same.retained")))
      (should (= (length records) 2))
      (should (= (length (delete-dups
                          (mapcar #'witness-index-record-file records)))
                 2)))
    (setq witness-index--files (make-hash-table :test #'equal)
          witness-index--loaded nil)
    (witness-index-load)
    (should (= (length (witness-index-find "same.retained")) 2))))



(ert-deftest witness-global-index-live-delete-masks-cached-record ()
  "A live deletion hides the file's older cached witness immediately."
  (witness-test--with-temp-index
    (let ((source (expand-file-name "sample.c" index-root)))
      (with-temp-file source (insert "alpha\nbeta\n"))
      (find-file source)
      (witness-mode 1)
      (search-forward "beta")
      (goto-char (match-beginning 0))
      (witness-set "cached.old")
      (witness-save)
      (should (= (length (witness-index-find "cached.old")) 1))
      (witness-delete "cached.old")
      (should-not (witness-index-find "cached.old")))))

(ert-deftest witness-global-index-live-rename-masks-old-name ()
  "A live rename exposes only the new witness identity before persistence."
  (witness-test--with-temp-index
    (let ((source (expand-file-name "sample.c" index-root)))
      (with-temp-file source (insert "alpha\nbeta\n"))
      (find-file source)
      (witness-mode 1)
      (search-forward "beta")
      (goto-char (match-beginning 0))
      (witness-set "old.name")
      (witness-save)
      (witness-rename "old.name" "new.name")
      (should-not (witness-index-find "old.name"))
      (let ((records (witness-index-find "new.name")))
        (should (= (length records) 1))
        (should (eq (witness-index-record-source (car records))
                    'live))))))

(ert-deftest witness-global-index-delete-removes-retained-record ()
  "Deleting the last witness removes its closed-file cache entry durably."
  (witness-test--with-temp-index
    (let ((source (expand-file-name "sample.c" index-root)))
      (with-temp-file source (insert "alpha\nbeta\n"))
      (find-file source)
      (witness-mode 1)
      (search-forward "beta")
      (goto-char (match-beginning 0))
      (witness-set "delete.me")
      (witness-save)
      (should (= (length (witness-index-find "delete.me")) 1))
      (witness-delete "delete.me")
      (witness-save)
      (should-not (witness-index-find "delete.me"))
      (kill-buffer (current-buffer))
      (setq witness-index--files (make-hash-table :test #'equal)
            witness-index--loaded nil)
      (witness-index-load)
      (should-not (witness-index-find "delete.me")))))

(ert-deftest witness-global-index-discovers-closed-files ()
  (witness-test--with-temp-index
    (let ((source (expand-file-name "src/sample.c" index-root)))
      (make-directory (file-name-directory source) t)
      (with-temp-file source (insert "alpha\nbeta\ngamma\n"))
      (find-file source)
      (witness-mode 1)
      (search-forward "beta")
      (goto-char (match-beginning 0))
      (witness-set "global.target")
      (witness-save)
      (kill-buffer (current-buffer))
      ;; Prove discovery works independently of the eager write hook.
      (setq witness-index--files (make-hash-table :test #'equal)
            witness-index--loaded t)
      (witness-index-refresh-now)
      (let ((records (witness-index-find "global.target")))
        (should (= (length records) 1))
        (should (equal (witness-index-record-file (car records))
                       source))
        (should (eq (witness-index-record-source (car records))
                    'cache))))))

(ert-deftest witness-global-index-roundtrips-central-cache ()
  (witness-test--with-temp-index
    (let ((source (expand-file-name "sample.c" index-root)))
      (with-temp-file source (insert "alpha\nbeta\n"))
      (find-file source)
      (witness-mode 1)
      (search-forward "beta")
      (goto-char (match-beginning 0))
      (witness-set "persisted.target")
      (witness-save)
      (kill-buffer (current-buffer))
      (witness-index-save)
      (should (file-exists-p witness-index-file))
      (setq witness-index--files (make-hash-table :test #'equal)
            witness-index--loaded nil)
      (witness-index-load)
      (let ((records (witness-index-find "persisted.target")))
        (should (= (length records) 1))
        (should (equal (witness-index-record-file (car records))
                       source))))))

(ert-deftest witness-global-index-live-buffer-overlays-cache ()
  (witness-test--with-temp-index
    (let ((source (expand-file-name "sample.c" index-root)))
      (with-temp-file source (insert "alpha\nbeta\n"))
      (find-file source)
      (witness-mode 1)
      (search-forward "beta")
      (goto-char (match-beginning 0))
      (witness-set "moving.target")
      (witness-save)
      (let ((before (marker-position (witness-marker "moving.target"))))
        (goto-char (point-min))
        (insert "prefix\n")
        (let ((record (car (witness-index-find "moving.target"))))
          (should (eq (witness-index-record-source record) 'live))
          (should (= (witness-index-record-position record)
                     (+ before (length "prefix\n")))))))))

(ert-deftest witness-consult-cached-candidate-promotes-live-in-place ()
  "An active Consult row can change from cached to live without rebuilding UI."
  (let* ((cached
          (witness-index-record-create
           :name "target"
           :file "/tmp/target.c"
           :line 4 :column 2 :context "cached"
           :status 'cached :source 'cache))
         (live
          (witness-index-record-create
           :name "target"
           :file "/tmp/target.c"
           :line 5 :column 3 :context "live"
           :status 'live :source 'live))
         candidates)
    (cl-letf (((symbol-function 'witness-index-records)
               (lambda () (list cached))))
      (setq candidates (witness-consult--global-candidates)))
    (let ((candidate (car candidates)))
      (should (eq (witness-index-record-status
                   (get-text-property 0 'witness-index-record candidate))
                  'cached))
      (should (witness-consult--replace-global-candidate-record
               candidates cached live))
      (should (eq (witness-index-record-status
                   (get-text-property 0 'witness-index-record candidate))
                  'live))
      (should (string-match-p
               "live"
               (witness-consult--global-annotation candidates candidate))))))

(ert-deftest witness-consult-cached-witness-returns-live-after-reopen ()
  "A closed cached candidate must become live again when its file is reopened."
  (witness-test--with-temp-index
    (let ((source (expand-file-name "sample.c" index-root)))
      (with-temp-file source (insert "alpha\nbeta\n"))
      (find-file source)
      (witness-mode 1)
      (search-forward "beta")
      (goto-char (match-beginning 0))
      (witness-set "liveness.target")
      (witness-save)
      (kill-buffer (current-buffer))
      (let* ((cached-record (car (witness-index-find "liveness.target")))
             (cached-candidate (car (witness-consult--global-candidates)))
             (cached-ui-record
              (get-text-property 0 'witness-index-record cached-candidate)))
        (should (eq (witness-index-record-source cached-record) 'cache))
        (should (eq (witness-index-record-status cached-ui-record) 'cached)))
      (find-file source)
      (witness-mode 1)
      (let* ((live-record (car (witness-index-find "liveness.target")))
             (live-candidate (car (witness-consult--global-candidates)))
             (live-ui-record
              (get-text-property 0 'witness-index-record live-candidate)))
        (should (eq (witness-index-record-source live-record) 'live))
        (should (eq (witness-index-record-status live-record) 'live))
        (should (eq (witness-index-record-status live-ui-record) 'live))))))

(ert-deftest witness-global-programmatic-jump-opens-closed-file ()
  (witness-test--with-temp-index
    (let ((source (expand-file-name "sample.c" index-root)))
      (with-temp-file source (insert "alpha\nbeta\ngamma\n"))
      (find-file source)
      (witness-mode 1)
      (search-forward "beta")
      (goto-char (match-beginning 0))
      (witness-set "unique.global")
      (witness-save)
      (kill-buffer (current-buffer))
      (with-temp-buffer
        (witness-jump "unique.global")
        (should (equal (expand-file-name buffer-file-name) source))
        (should (looking-at-p "beta"))))))

(ert-deftest witness-global-index-keeps-duplicate-names-distinct ()
  (witness-test--with-temp-index
    (dolist (name '("one.c" "two.c"))
      (let ((source (expand-file-name name index-root)))
        (with-temp-file source (insert "TARGET\n"))
        (find-file source)
        (witness-mode 1)
        (goto-char (point-min))
        (witness-set "same.name")
        (witness-save)
        (kill-buffer (current-buffer))))
    (let ((records (witness-index-find "same.name")))
      (should (= (length records) 2))
      (should-not
       (equal (witness-index-candidate-string (nth 0 records))
              (witness-index-candidate-string (nth 1 records)))))))


(ert-deftest witness-global-index-menu-stable-across-unrelated-buffer-visits ()
  "Opening and killing unrelated buffers must not change the global universe."
  (witness-test--with-temp-index
    (let ((one (expand-file-name "one.c" index-root))
          (two (expand-file-name "two.c" index-root)))
      (with-temp-file one (insert "ONE\n"))
      (with-temp-file two (insert "TWO\n"))
      (find-file one)
      (witness-mode 1)
      (witness-set "stable.one")
      (kill-buffer (current-buffer))
      (let ((before (mapcar #'witness-index-record-name
                            (witness-index-records))))
        (find-file two)
        (witness-mode 1)
        (should (equal (mapcar #'witness-index-record-name
                               (witness-index-records))
                       before))
        (kill-buffer (current-buffer))
        (should (equal (mapcar #'witness-index-record-name
                               (witness-index-records))
                       before))))))

(ert-deftest witness-global-index-missing-sidecar-visit-does-not-evict-cache ()
  "Merely visiting a file with a temporarily missing sidecar keeps its cache."
  (witness-test--with-temp-index
    (let ((source (expand-file-name "sample.c" index-root)))
      (with-temp-file source (insert "alpha\nbeta\n"))
      (find-file source)
      (witness-mode 1)
      (search-forward "beta")
      (goto-char (match-beginning 0))
      (witness-set "retained.without-sidecar")
      (kill-buffer (current-buffer))
      (let ((sidecar (funcall witness-sidecar-file-function source)))
        (should (file-exists-p sidecar))
        ;; Simulate temporary sidecar unavailability after the cache has
        ;; already learned the durable witness.
        (delete-file sidecar)
        (find-file source)
        (witness-mode 1)
        (should (= (length
                    (witness-index-find "retained.without-sidecar"))
                   1))
        (should (= (length (witness-consult--global-candidates)) 1))))))

(ert-deftest witness-global-index-shutdown-persists-unclosed-live-buffer ()
  "Emacs-exit checkpoint retains witnesses even without an earlier buffer kill."
  (witness-test--with-temp-index
    (let ((source (expand-file-name "sample.c" index-root)))
      (with-temp-file source (insert "alpha\nbeta\n"))
      (find-file source)
      (witness-mode 1)
      (search-forward "beta")
      (goto-char (match-beginning 0))
      (witness-set "shutdown.live")
      ;; The buffer stays alive.  Shutdown itself must checkpoint sidecar then
      ;; serialize the index in the correct order.
      (witness-index--shutdown)
      (should (file-exists-p
               (funcall witness-sidecar-file-function source)))
      (should (file-exists-p witness-index-file))
      (setq witness-index--files (make-hash-table :test #'equal)
            witness-index--loaded nil)
      (witness-index-load)
      (let ((records (witness-index-find "shutdown.live")))
        (should (= (length records) 1))
        (should (equal (witness-index-record-file (car records))
                       source))))))

(ert-deftest witness-global-index-refresh-is-monotonic-by-default ()
  "Ordinary discovery refresh must not prune retained records by absence."
  (witness-test--with-temp-index
    (let ((source (expand-file-name "sample.c" index-root)))
      (with-temp-file source (insert "alpha\n"))
      (find-file source)
      (witness-mode 1)
      (witness-set "monotonic.cache")
      (kill-buffer (current-buffer))
      (let ((sidecar (funcall witness-sidecar-file-function source)))
        (delete-file sidecar)
        (delete-file source)
        (witness-index-refresh-now)
        (should (= (length (witness-index-find "monotonic.cache")) 1))))))

(ert-deftest witness-global-index-explicit-prune-removes-missing-records ()
  "Explicit pruning is the destructive boundary for missing retained records."
  (witness-test--with-temp-index
    (let ((source (expand-file-name "sample.c" index-root)))
      (with-temp-file source (insert "alpha\n"))
      (find-file source)
      (witness-mode 1)
      (witness-set "prune.me")
      (kill-buffer (current-buffer))
      (let ((sidecar (funcall witness-sidecar-file-function source)))
        (delete-file sidecar)
        (delete-file source)
        (should (= (length (witness-index-find "prune.me")) 1))
        (should (= (witness-index-prune) 1))
        (should-not (witness-index-find "prune.me"))))))

(ert-deftest witness-global-index-live-tombstone-only-masks-explicit-delete ()
  "An explicit delete masks one cached name without hiding sibling witnesses."
  (witness-test--with-temp-index
    (let ((source (expand-file-name "sample.c" index-root)))
      (with-temp-file source (insert "alpha\nbeta\n"))
      (find-file source)
      (witness-mode 1)
      (goto-char (point-min))
      (witness-set "keep.me")
      (search-forward "beta")
      (goto-char (match-beginning 0))
      (witness-set "delete.me.live")
      (witness-save)
      (witness-delete "delete.me.live")
      (should (= (length (witness-index-find "keep.me")) 1))
      (should-not (witness-index-find "delete.me.live"))
      (should (= (length (witness-consult--global-candidates)) 1)))))


(ert-deftest witness-concurrent-sidecar-disjoint-updates-merge ()
  "Disjoint witness edits from another writer merge without data loss."
  (witness-test--with-temp-file "alpha\nbeta\ngamma\n"
    (witness-mode 1)
    (goto-char (point-min))
    (witness-set "base")
    (witness-save)
    (let* ((sidecar (witness-sidecar-file))
           (external-state (copy-tree (witness--read-state-file sidecar))))
      (search-forward "gamma")
      (goto-char (match-beginning 0))
      (let ((external-record
             (append
              (list :name "external"
                    :position (point)
                    :insertion-type t
                    :created-at (witness--timestamp))
              (witness--capture-anchor (point)))))
        (setq external-state
              (plist-put external-state :saved-at "2099-01-01T00:00:00Z"))
        (setq external-state
              (plist-put external-state :witnesses
                         (append (plist-get external-state :witnesses)
                                 (list external-record)))))
      (witness--atomic-write sidecar external-state)
      (goto-char (point-min))
      (search-forward "beta")
      (goto-char (match-beginning 0))
      (witness-set "local")
      (should (witness-save))
      (should (equal (witness-names)
                     '("base" "external" "local")))
      (let* ((state (witness--read-state-file sidecar))
             (names (sort (mapcar (lambda (record)
                                    (plist-get record :name))
                                  (plist-get state :witnesses))
                          #'string-lessp)))
        (should (equal names '("base" "external" "local")))))))

(ert-deftest witness-concurrent-sidecar-equivalent-rewrite-is-benign ()
  "A semantically equivalent sidecar rewrite must not cause a false conflict."
  (witness-test--with-temp-file "alpha\nbeta\n"
    (witness-mode 1)
    (goto-char (point-min))
    (witness-set "base")
    (witness-save)
    (let* ((sidecar (witness-sidecar-file))
           (state (copy-tree (witness--read-state-file sidecar))))
      (setq state (plist-put state :saved-at "2099-01-01T00:00:00Z"))
      (witness--atomic-write sidecar state)
      (search-forward "beta")
      (goto-char (match-beginning 0))
      (witness-set "local")
      (should (witness-save))
      (should (equal (witness-names) '("base" "local"))))))

(ert-deftest witness-concurrent-sidecar-overlap-remains-conflict ()
  "Concurrent incompatible changes to one witness remain a hard conflict."
  (witness-test--without-diagnostics
    (witness-test--with-temp-file "alpha\nbeta\ngamma\n"
      (witness-mode 1)
      (goto-char (point-min))
      (witness-set "shared")
      (witness-save)
      (let* ((sidecar (witness-sidecar-file))
             (external-state (copy-tree (witness--read-state-file sidecar))))
        (search-forward "gamma")
        (goto-char (match-beginning 0))
        (let ((external-record
               (append
                (list :name "shared"
                      :position (point)
                      :insertion-type t
                      :created-at
                      (plist-get
                       (car (plist-get external-state :witnesses))
                       :created-at))
                (witness--capture-anchor (point)))))
          (setq external-state
                (plist-put external-state :saved-at "2099-01-01T00:00:00Z"))
          (setq external-state
                (plist-put external-state :witnesses
                           (list external-record))))
        (witness--atomic-write sidecar external-state)
        (goto-char (point-min))
        (search-forward "beta")
        (goto-char (match-beginning 0))
        (witness-reanchor "shared")
        (should-error (witness-save)
                      :type 'witness-conflict)))))


(ert-deftest witness-legacy-sidecar-format-is-read-and-rewritten-canonically ()
  "Pre-1.1 sidecars remain durable across the namespace rename."
  (witness-test--with-temp-file "alpha\nbeta\n"
    (witness-mode 1)
    (search-forward "beta")
    (goto-char (match-beginning 0))
    (witness-set "legacy.sidecar")
    (witness-save)
    (let ((sidecar (witness-sidecar-file)))
      (let ((witness-persist-on-mode-disable nil))
        (witness-mode -1))
      (with-temp-buffer
        (insert-file-contents sidecar)
        (goto-char (point-min))
        (while (search-forward ":witness-format" nil t)
          (replace-match (symbol-name witness--legacy-format-key) t t))
        (write-region (point-min) (point-max) sidecar nil 'silent))
      (witness-mode 1)
      (should (equal (witness-names) '("legacy.sidecar")))
      (should witness--dirty)
      (should witness--schema-migration-needed)
      (should (witness-save))
      ;; Validate the persisted data semantically first; textual inspection is
      ;; retained below as a guard against accidentally emitting both keys.
      (let ((persisted (witness--read-state-file sidecar)))
        (should (eq (plist-get persisted :witness-format)
                    witness--format-version))
        (should-not (plist-member persisted witness--legacy-format-key)))
      (should-not witness--schema-migration-needed)
      (with-temp-buffer
        (insert-file-contents sidecar)
        (goto-char (point-min))
        (should (search-forward ":witness-format" nil t))
        (goto-char (point-min))
        (should-not (search-forward (symbol-name witness--legacy-format-key) nil t))))))

(ert-deftest witness-legacy-central-cache-imports-into-canonical-path ()
  "The pre-1.1 derived cache is imported once without losing witnesses."
  (witness-test--with-temp-index
    (let* ((user-emacs-directory (file-name-as-directory index-root))
           (witness-index-file
            (expand-file-name "witness/index.el" user-emacs-directory))
           (legacy-file
            (witness-index--legacy-cache-file))
           (source (expand-file-name "sample.c" index-root)))
      (with-temp-file source (insert "alpha\nbeta\n"))
      (find-file source)
      (witness-mode 1)
      (search-forward "beta")
      (goto-char (match-beginning 0))
      (witness-set "legacy.cache")
      (witness-save)
      (kill-buffer (current-buffer))
      (witness-index-save)
      (make-directory (file-name-directory legacy-file) t)
      (with-temp-buffer
        (insert-file-contents witness-index-file)
        (goto-char (point-min))
        (while (search-forward ":witness-index-format" nil t)
          (replace-match (symbol-name witness-index--legacy-format-key) t t))
        (write-region (point-min) (point-max) legacy-file nil 'silent))
      (delete-file witness-index-file)
      (setq witness-index--files (make-hash-table :test #'equal)
            witness-index--loaded nil)
      (witness-index-load)
      (should (= (length (witness-index-find "legacy.cache")) 1))
      (should (file-exists-p witness-index-file))
      (with-temp-buffer
        (insert-file-contents witness-index-file)
        (should (search-forward ":witness-index-format" nil t))
        (goto-char (point-min))
        (should-not (search-forward (symbol-name witness-index--legacy-format-key) nil t))))))

(provide 'witness-test)
;;; witness-test.el ends here
