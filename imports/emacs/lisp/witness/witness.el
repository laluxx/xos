;;; witness.el --- Durable witness points -*- lexical-binding: t; -*-

;; Copyright (C) 2026 witness contributors

;; Author: laluxx
;; Maintainer: laluxx
;; Version: 1.1.2
;; Package-Requires: ((emacs "28.1"))
;; Keywords: convenience, files, hypermedia, tools
;; URL: https://github.com/laluxx/witness

;; This file is not part of GNU Emacs.

;; This program is free software: you can redistribute it and/or modify
;; it under the terms of the GNU General Public License as published by
;; the Free Software Foundation, either version 3 of the License, or
;; (at your option) any later version.

;; This program is distributed in the hope that it will be useful,
;; but WITHOUT ANY WARRANTY; without even the implied warranty of
;; MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
;; GNU General Public License for more details.

;; You should have received a copy of the GNU General Public License
;; along with this program.  If not, see <https://www.gnu.org/licenses/>.

;;; Commentary:

;; Witness turns named source positions into durable file-local
;; references with a persistent global search index.  Live positions are real
;; Emacs markers; persistence uses non-executable sidecar data plus contextual
;; relocation anchors.
;;
;; Basic setup:
;;
;;   (require 'witness)
;;   (global-witness-mode 1)
;;
;; Create a witness with `M-x witness-set'.  In Org, reference it with:
;;
;;   [[witness:../src/codegen.c::purity-check][purity-check]]
;;
;; Requiring this package installs its Org link support as well.

;;; Code:

(require 'witness-core)
(require 'witness-index)
(require 'witness-consult)
(with-eval-after-load 'org
  (require 'witness-org))

(defvar compilation-filter-start)
(declare-function compile "compile" (command &optional comint))


(defcustom witness-colorize-test-compilation t
  "Whether Witness development test output is face-colored in Emacs.

When non-nil, compilation buffers rooted at a Witness source checkout
color only the ERT status token: `passed' uses the `success' face and `FAILED'
uses the `error' face.  Progress, test names, timings, and summaries keep the
normal compilation face.  This affects only Witness development
compilation buffers, not arbitrary compilation output."
  :type 'boolean
  :group 'witness)

(defun witness--development-root (&optional directory)
  "Return a Witness source root dominating DIRECTORY, or nil."
  (let ((root (locate-dominating-file
               (or directory default-directory) "witness.el")))
    (when (and root
               (file-exists-p (expand-file-name "Makefile" root))
               (file-exists-p
                (expand-file-name "test/witness-test.el" root)))
      root)))

(defun witness--colorize-test-compilation-chunk ()
  "Color only ERT status words in newly inserted Witness output."
  (when (and witness-colorize-test-compilation
             (boundp 'compilation-filter-start))
    (let ((inhibit-read-only t)
          (end (copy-marker (point) t)))
      (save-excursion
        ;; Start at the beginning of the potentially split line containing the
        ;; process insertion boundary so chunking cannot defeat highlighting.
        (goto-char compilation-filter-start)
        (let ((start (line-beginning-position)))
          (goto-char start)
          (while (re-search-forward
                  "^[[:space:]]+\\(passed\\)[[:space:]]+\\[" end t)
            (add-face-text-property (match-beginning 1) (match-end 1)
                                    'success t))
          (goto-char start)
          (while (re-search-forward
                  "^[[:space:]]+\\(FAILED\\)[[:space:]]+\\[" end t)
            (add-face-text-property (match-beginning 1) (match-end 1)
                                    'error t))))
      (set-marker end nil))))

(defun witness--maybe-colorize-test-compilation ()
  "Enable Witness-specific ERT coloring in this compilation buffer."
  (when (and witness-colorize-test-compilation
             (witness--development-root default-directory))
    (add-hook 'compilation-filter-hook
              #'witness--colorize-test-compilation-chunk nil t)))

(with-eval-after-load 'compile
  (add-hook 'compilation-mode-hook
            #'witness--maybe-colorize-test-compilation))

;;;###autoload
(defun witness-run-tests ()
  "Run the Witness ERT suite in a colorized compilation buffer."
  (interactive)
  (let ((root (or (witness--development-root)
                  (user-error "Not inside a Witness source checkout"))))
    (require 'compile)
    (let ((default-directory root))
      (compile "make test"))))

(provide 'witness)
;;; witness.el ends here
