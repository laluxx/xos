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
(provide 'xos-journal)
