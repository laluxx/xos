;;; xos-journal.el --- XOS build journal view -*- lexical-binding: t; -*-
(require 'json)
(require 'tabulated-list)
(defgroup xos-journal nil "XOS build journal." :group 'tools)
(defcustom xos-journal-root
  (if (file-exists-p "/etc/xos/source/Makefile") "/etc/xos/source/" nil)
  "XOS checkout used by the build journal." :type '(choice (const nil) directory))
(defvar-local xos-journal--root nil)

(defun xos-journal-entries (payload)
  "Decode the versioned journal PAYLOAD to tabulated list rows."
  (let ((data (json-parse-string payload :object-type 'alist :array-type 'list)))
    (unless (equal (alist-get 'schema data) 1) (error "Unsupported XOS journal schema"))
    (mapcar
     (lambda (job)
       (let ((code (alist-get 'exit_code job)))
         (list (alist-get 'log job)
               (vector (propertize (if (zerop code) "DONE" "FAIL")
                                   'face (if (zerop code) 'success 'error))
                       (alist-get 'label job)
                       (format "%.3f" (alist-get 'wall_seconds job))
                       (number-to-string (alist-get 'output_bytes job))))))
     (alist-get 'jobs data))))

(defun xos-journal-refresh ()
  "Refresh via the same read-only Make command used in the terminal."
  (interactive)
  (let* ((default-directory (file-name-as-directory xos-journal--root))
         (payload (with-temp-buffer
                    (unless (zerop (process-file "make" nil t nil "--no-print-directory" "run"
                                                 "ARGS=--build-profile --json"))
                      (error "XOS journal command failed: %s" (buffer-string)))
                    (buffer-string))))
    (setq tabulated-list-entries (xos-journal-entries payload))
    (tabulated-list-print t)))

(defun xos-journal-open-log ()
  "Open the raw job log read-only."
  (interactive)
  (let ((path (tabulated-list-get-id)))
    (unless (and path (file-readable-p path)) (user-error "No readable log selected"))
    (view-file-other-window path)))

(define-derived-mode xos-journal-mode tabulated-list-mode "XOS-Journal"
  "Browse completed XOS builds."
  (setq tabulated-list-format [("Status" 8 t) ("Job" 30 t) ("Seconds" 12 t) ("Bytes" 12 t)])
  (setq tabulated-list-padding 2)
  (tabulated-list-init-header)
  (add-hook 'tabulated-list-revert-hook #'xos-journal-refresh nil t)
  (local-set-key (kbd "RET") #'xos-journal-open-log))

(defun xos-build-journal (&optional root)
  "Open the XOS build journal for ROOT; with prefix choose a checkout."
  (interactive (list (when current-prefix-arg (read-directory-name "XOS checkout: "))))
  (let ((checkout (or root xos-journal-root (locate-dominating-file default-directory "system.mon")
                      (read-directory-name "XOS checkout: "))))
    (unless (file-exists-p (expand-file-name "Makefile" checkout)) (user-error "XOS Makefile missing"))
    (with-current-buffer (get-buffer-create "*XOS Build Journal*")
      (xos-journal-mode)
      (setq xos-journal--root (expand-file-name checkout))
      (xos-journal-refresh)
      (pop-to-buffer (current-buffer)))))
(defun xos-install-journal-entries (payload)
  "Decode read-only installation evidence, not execution history."
  (let ((data (json-parse-string payload :object-type 'alist :array-type 'list)))
    (unless (and (equal (alist-get 'schema data) 1)
                 (equal (alist-get 'kind data) "install-journal"))
      (error "Unsupported XOS installation journal schema"))
    (mapcar
     (lambda (plan)
       (let ((state (alist-get 'state plan))
             (identifier (alist-get 'plan_id plan)))
         (unless (and (member state '("blocked" "review")) (stringp identifier))
           (error "Invalid XOS installation journal record"))
         (list identifier
               (vector (propertize (upcase state) 'face 'warning)
                       (alist-get 'profile plan)
                       (alist-get 'path (alist-get 'target plan))
                       identifier))))
     (alist-get 'plans data))))

(defun xos-install-journal-refresh ()
  "Read the verified installation evidence through Make."
  (interactive)
  (let* ((default-directory (file-name-as-directory xos-journal--root))
         (payload (with-temp-buffer
                    (unless (zerop (process-file "make" nil t nil "--no-print-directory" "run"
                                                 "ARGS=--install-journal --json"))
                      (error "XOS installation journal failed: %s" (buffer-string)))
                    (buffer-string))))
    (setq tabulated-list-entries (xos-install-journal-entries payload))
    (tabulated-list-print t)))

(define-derived-mode xos-install-journal-mode tabulated-list-mode "XOS-Install-Journal"
  "Inspect non-executable installation plans."
  (setq tabulated-list-format [("Status" 10 t) ("Profile" 12 t) ("Target" 24 t) ("Plan digest" 64 t)])
  (setq tabulated-list-padding 2)
  (tabulated-list-init-header)
  (add-hook 'tabulated-list-revert-hook #'xos-install-journal-refresh nil t))

(defun xos-install-journal (&optional root)
  "Browse recorded installation previews; no disk operation is available."
  (interactive (list (when current-prefix-arg (read-directory-name "XOS checkout: "))))
  (let ((checkout (or root xos-journal-root (locate-dominating-file default-directory "system.mon")
                      (read-directory-name "XOS checkout: "))))
    (unless (file-exists-p (expand-file-name "Makefile" checkout)) (user-error "XOS Makefile missing"))
    (with-current-buffer (get-buffer-create "*XOS Install Journal*")
      (xos-install-journal-mode)
      (setq xos-journal--root (expand-file-name checkout))
      (xos-install-journal-refresh)
      (pop-to-buffer (current-buffer)))))

(require 'compile)
(require 'ansi-color)
(defcustom xos-control-profile "pixel"
  "Locked profile passed to XOS Make workflows." :type 'string :group 'xos-journal)

(defun xos-control-command (action profile)
  "Return a fixed Make argv for ACTION and PROFILE, without shell evaluation."
  (unless (and (stringp profile) (string-match-p "\\`[a-z][a-z0-9-]*\\'" profile))
    (user-error "Invalid XOS profile identifier"))
  (append '("make" "--no-print-directory")
          (cond ((member action '("quick" "boot" "full"))
                 (list "validate" (concat "SCOPE=" action)))
                ((equal action "source inputs") '("run" "ARGS=--source-inputs"))
                ((equal action "store roots") '("run" "ARGS=--store-roots"))
                ((equal action "store check") '("run" "ARGS=--store-check iso"))
                ((equal action "generation history") '("run" "ARGS=--generation-history"))
                ((equal action "services") '("run" "ARGS=--service-status"))
                ((equal action "recipe minimal") '("run" "ARGS=--recipe-plan minimal"))
                ((equal action "recipe details") '("run" "ARGS=--recipe-plan details"))
                ((equal action "service plan") '("run" "ARGS=--service-plan"))
                ((equal action "hardware") '("run" "ARGS=--hardware"))
                ((equal action "timings") '("run" "ARGS=--build-timings"))
                ((equal action "benchmark") '("run" "ARGS=--benchmark-plan 5"))
                ((equal action "graph") '("run" "ARGS=--build-graph iso"))
                (t (user-error "Unknown XOS control action")))
          (list (concat "PROFILE=" profile) "COLOR=always" "VERBOSE=0")))

(defun xos-control-run (action root)
  "Run a known Make action asynchronously from ROOT in a compilation buffer."
  (let* ((default-directory (file-name-as-directory (expand-file-name root)))
         (command (mapconcat #'shell-quote-argument
                             (xos-control-command action xos-control-profile) " "))
         (buffer (compilation-start command 'compilation-mode
                                    (lambda (_) "*XOS Control*"))))
    (with-current-buffer buffer
      (add-hook 'compilation-filter-hook #'ansi-color-compilation-filter nil t))
    buffer))

(defun xos-control (&optional root)
  "Open a unified XOS control menu; all execution routes through Make."
  (interactive (list (when current-prefix-arg (read-directory-name "XOS checkout: "))))
  (let* ((checkout (or root xos-journal-root
                       (locate-dominating-file default-directory "system.mon")
                       (read-directory-name "XOS checkout: ")))
         (action (completing-read "XOS action: "
                                  '("quick" "boot" "full" "hardware" "generation history" "source inputs" "store roots" "store check" "services" "service plan" "recipe minimal" "recipe details" "graph" "timings" "benchmark" "packages" "build journal" "install journal")
                                  nil t nil nil "quick")))
    (unless (file-exists-p (expand-file-name "Makefile" checkout))
      (user-error "XOS Makefile missing"))
    (pcase action
      ("packages" (xos-packages checkout))
      ("build journal" (xos-build-journal checkout))
      ("install journal" (xos-install-journal checkout))
      (_ (xos-control-run action checkout)))))

(defun xos-package-entries (payload)
  "Decode the declared package catalogue, not installed state."
  (let ((data (json-parse-string payload :object-type 'alist :array-type 'list)))
    (unless (and (equal (alist-get 'schema data) 1)
                 (equal (alist-get 'kind data) "declared-package-catalogue"))
      (error "Unsupported XOS package catalogue"))
    (mapcar
     (lambda (item)
       (let* ((name (alist-get 'nix item))
              (selected (eq t (alist-get 'selected item)))
              (roles (alist-get 'roles item))
              (role (or (alist-get (intern (alist-get 'profile data)) roles) (cdar roles))))
         (list name (vector (propertize (if selected "ROOT" "OTHER")
                                       'face (if selected 'success 'shadow))
                            name role (mapconcat #'identity (alist-get 'profiles item) ", ")))))
     (alist-get 'packages data))))

(defun xos-package-refresh ()
  "Read all declared packages through a fixed, read-only Make command."
  (interactive)
  (let* ((default-directory (file-name-as-directory xos-journal--root))
         (profile xos-control-profile)
         (payload (with-temp-buffer
                    (unless (string-match-p "\\`[a-z][a-z0-9-]*\\'" profile)
                      (user-error "Invalid XOS profile identifier"))
                    (unless (zerop (process-file "make" nil t nil "--no-print-directory" "run"
                                                 (concat "PROFILE=" profile)
                                                 "ARGS=--package-search '*' --json"))
                      (error "XOS package catalogue failed: %s" (buffer-string)))
                    (buffer-string))))
    (setq tabulated-list-entries (xos-package-entries payload))
    (tabulated-list-print t)))

(define-derived-mode xos-package-mode tabulated-list-mode "XOS-Packages"
  "Browse Monad package roots; no installation actions."
  (setq tabulated-list-format [("Status" 8 t) ("Package" 28 t) ("Role" 38 t) ("Profiles" 30 t)])
  (setq tabulated-list-padding 2)
  (tabulated-list-init-header)
  (add-hook 'tabulated-list-revert-hook #'xos-package-refresh nil t))

(defun xos-packages (&optional root)
  "Browse locked package declarations from ROOT."
  (interactive)
  (let ((checkout (or root xos-journal-root
                      (locate-dominating-file default-directory "system.mon")
                      (read-directory-name "XOS checkout: "))))
    (unless (file-exists-p (expand-file-name "Makefile" checkout)) (user-error "XOS Makefile missing"))
    (with-current-buffer (get-buffer-create "*XOS Packages*")
      (xos-package-mode)
      (setq xos-journal--root (expand-file-name checkout))
      (xos-package-refresh)
      (pop-to-buffer (current-buffer)))))

(provide 'xos-journal)
