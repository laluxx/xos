;;; objdump-mode.el --- Disassemble and browse object files -*- lexical-binding: t -*-

;; Copyright (C) 2025 Free Software Foundation, Inc.

;; Author: Laluxx
;; Version: 0.1.0
;; Package-Requires: ((emacs "26.1"))
;; Keywords: tools, disassemble, reverse-engineering
;; URL: https://github.com/laluxx/objdump-mode

;; This file is not part of GNU Emacs.

;; This program is free software; you can redistribute it and/or modify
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

;; This package provides a major mode for viewing and navigating object file
;; disassembly output from objdump.  It includes syntax highlighting for
;; assembly instructions, addresses, registers, and symbols, as well as
;; navigation commands for jumping between functions and addresses.
;;
;; Features:
;; - Syntax highlighting for assembly code
;; - Function navigation (n/p for next/previous function)
;; - Address jumping with completion (a)
;; - Imenu support for function navigation (i/s)
;; - Integration with hexl-mode for viewing raw bytes (RET)
;; - Smart cursor movement through hex bytes (C-n/C-p/C-f/C-b)
;; - Automatic detection of executable and object files
;;
;; Usage:
;;   M-x objdump RET <object-file> RET
;;
;; Or simply open any executable or object file - it will automatically
;; be disassembled and displayed in objdump-mode.

;;; Code:

(require 'hexl)

;;; Customization

(defgroup objdump nil
  "Major mode for viewing object file disassembly."
  :group 'tools
  :prefix "objdump-")

(defcustom objdump-command "objdump"
  "Command to run for disassembling object files."
  :type 'string
  :group 'objdump)

;;; Faces

(defface objdump-address
  '((t :inherit font-lock-constant-face))
  "Face for memory addresses."
  :group 'objdump)

(defface objdump-symbol
  '((t :inherit font-lock-function-name-face))
  "Face for symbol names."
  :group 'objdump)

(defface objdump-instruction
  '((t :inherit font-lock-keyword-face :weight bold))
  "Face for assembly instructions."
  :group 'objdump)

(defface objdump-register
  '((t :inherit font-lock-variable-name-face))
  "Face for CPU registers."
  :group 'objdump)

(defface objdump-immediate
  '((t :inherit font-lock-constant-face))
  "Face for immediate values."
  :group 'objdump)

(defface objdump-comment
  '((t :inherit font-lock-comment-face))
  "Face for comments and file info."
  :group 'objdump)

;;; Buffer-local variables

(defvar-local objdump-file-name nil
  "Name of the object file being examined.")

(defvar-local objdump-binary-buffer nil
  "Buffer containing the binary file in `hexl-mode'.")

(defvar-local objdump-symbol-table nil
  "Symbol table for the current buffer.")

(defvar-local objdump--longest-symbol-length 0
  "Length of the longest symbol name in the current buffer.")

(defvar-local objdump--longest-addr-length 0
  "Length of the longest address in the current buffer.")

(defvar-local objdump-hexl-window-shrunk nil
  "Whether the hexl window has been shrunk.")

;;; Font-lock

(defvar objdump-font-lock-keywords
  `(("^ *\\([0-9a-f]+\\):" 1 'objdump-address)
    ("^[0-9a-f]+ <\\([^>]+\\)>:$" 1 'objdump-symbol)
    ("<\\([^>]+\\)>" 1 'objdump-symbol)
    ("\t[0-9a-f ]+\t\\([a-z][a-z0-9.]*\\)" 1 'objdump-instruction)
    (,(concat "\\b\\(%[a-z][a-z0-9]*\\|[re][abcd]x\\|[re]sp\\|[re]bp\\|"
              "[re]si\\|[re]di\\|[re]ip\\|r[0-9]+\\|[xyz]mm[0-9]+\\)\\b")
     . objdump-register)
    ("\\b\\(\\$?-?0x[0-9a-fA-F]+\\|\\$[0-9]+\\)\\b" . objdump-immediate)
    ("\\(#.*\\|File .*\\|\\.?\\.?L[A-Za-z0-9]*:\\)" . objdump-comment))
  "Syntax highlighting rules for objdump mode.")


(defun objdump-quit ()
  "Kill the objdump buffer.
If it is the only window, just kill the buffer.
If other windows exist, also delete this window."
  (interactive)
  (let ((buf (current-buffer))
        (only-window (one-window-p t)))
    (if only-window
        (kill-buffer buf)
      (delete-window (selected-window))
      (kill-buffer buf))))

;;; Keymap

(defvar objdump-mode-map
  (let ((map (make-sparse-keymap)))
    (define-key map "s" #'imenu)
    (define-key map "a" #'objdump-goto-address)
    (define-key map "i" #'imenu)
    (define-key map "g" #'objdump-revert)
    (define-key map "p" #'objdump-previous-function)
    (define-key map "n" #'objdump-next-function)
    (define-key map "q" #'objdump-quit)
    (define-key map (kbd "C-n") #'objdump-next-line)
    (define-key map (kbd "C-p") #'objdump-previous-line)
    (define-key map (kbd "C-f") #'objdump-forward-byte)
    (define-key map (kbd "C-b") #'objdump-backward-byte)
    (define-key map (kbd "C-a") #'objdump-beginning-of-line)
    (define-key map (kbd "C-e") #'objdump-end-of-line)
    (define-key map (kbd "RET") #'objdump-visit-address-in-hexl)
    (define-key map (kbd "C-j") #'objdump-visit-address-in-hexl)
    map)
  "Keymap for `objdump-mode'.")

;;; Navigation helpers

(defun objdump--line-has-hex-p ()
  "Return non-nil if the current line has hex instruction bytes."
  (save-excursion
    (beginning-of-line)
    (looking-at "^\\s-*[0-9a-f]+:\\s-+[0-9a-f]")))

(defun objdump--get-hex-range ()
  "Get the start and end positions of hex bytes on the current line.
Return a cons cell (START . END), or nil if not on a hex line."
  (save-excursion
    (beginning-of-line)
    (when (looking-at "^\\s-*[0-9a-f]+:\\s-+\\([0-9a-f ]\\{2,\\}\\)\\s-+\\S-")
      (cons (match-beginning 1) (match-end 1)))))

(defun objdump--find-nearest-hex-position (target-column)
  "Find the nearest hex position to TARGET-COLUMN in the current line.
Return the point position of the nearest hex digit, or nil if none found."
  (when-let* ((range (objdump--get-hex-range))
              (start (car range))
              (end (cdr range)))
    (save-excursion
      (let ((min-diff nil)
            (best-pos nil))
        (goto-char start)
        (while (< (point) end)
          (when (looking-at "[0-9a-f]")
            (let* ((cur-col (current-column))
                   (diff (abs (- cur-col target-column))))
              (when (or (null min-diff) (<= diff min-diff))
                (setq min-diff diff
                      best-pos (point)))))
          (forward-char))
        best-pos))))

(defun objdump--next-hex-line ()
  "Move to the next line with hex bytes, preserving column position if possible."
  (let ((target-column (current-column)))
    (forward-line)
    (while (and (not (eobp))
                (not (objdump--line-has-hex-p)))
      (forward-line))
    (when (objdump--line-has-hex-p)
      (when-let* ((pos (objdump--find-nearest-hex-position target-column)))
        (goto-char pos)
        t))))

(defun objdump--prev-hex-line ()
  "Move to the previous line with hex bytes, preserving column position."
  (let ((target-column (current-column)))
    (forward-line -1)
    (while (and (not (bobp))
                (not (objdump--line-has-hex-p)))
      (forward-line -1))
    (when (objdump--line-has-hex-p)
      (when-let* ((pos (objdump--find-nearest-hex-position target-column)))
        (goto-char pos)
        t))))

(defun objdump-get-address-at-point ()
  "Extract the hexadecimal address from the current line.
Return nil if no address is found."
  (save-excursion
    (beginning-of-line)
    (when (looking-at "^ *\\([0-9a-f]+\\):")
      (string-to-number (match-string 1) 16))))

;;; Function navigation

(defun objdump-beginning-of-defun (&optional arg)
  "Move backward to the beginning of a function.
With ARG, do it that many times.  Negative ARG means move forward."
  (interactive "^p")
  (unless arg (setq arg 1))
  (let ((found t)
        (pos (point)))
    (if (< arg 0)
        (dotimes (_ (- arg) found)
          (end-of-line)
          (when (re-search-forward "^[0-9a-f]+ <[^>]+>:$" nil t)
            (beginning-of-line))
          (setq found (not (= pos (point)))))
      (dotimes (_ arg found)
        (unless (looking-at "^[0-9a-f]+ <[^>]+>:$")
          (end-of-line)
          (re-search-backward "^[0-9a-f]+ <[^>]+>:$" nil t))
        (setq found (not (= pos (point))))))
    found))

(defun objdump-end-of-defun (&optional arg)
  "Move forward to the next end of function.
With ARG, do it that many times.  Negative ARG means move backward."
  (interactive "^p")
  (unless arg (setq arg 1))
  (let ((start-pos (point))
        (found t))
    (unless (looking-at "^[0-9a-f]+ <[^>]+>:$")
      (objdump-beginning-of-defun 1))
    (forward-line 1)
    (while (and (not (eobp))
                (not (looking-at "^[0-9a-f]+ <[^>]+>:$"))
                (not (looking-at "^\\s-*$"))
                (not (looking-at "^Disassembly of")))
      (forward-line 1))
    (setq found (not (= start-pos (point))))
    (when (and found (> arg 1))
      (setq found (objdump-end-of-defun (1- arg))))
    found))

(defun objdump-next-function ()
  "Move to the start of the next function."
  (interactive)
  (let ((old-point (point)))
    (end-of-line)
    (if (re-search-forward "^[0-9a-f]+ <[^>]+>:$" nil t)
        (progn
          (goto-char (line-beginning-position))
          (recenter))
      (goto-char old-point)
      (message "No more functions"))))

(defun objdump-previous-function ()
  "Move to the start of the previous function."
  (interactive)
  (let ((old-point (point)))
    (beginning-of-line)
    (if (re-search-backward "^[0-9a-f]+ <[^>]+>:$" nil t)
        (progn
          (goto-char (line-beginning-position))
          (recenter))
      (goto-char old-point)
      (message "No previous functions"))))

;;; Movement commands

(defun objdump-forward-byte ()
  "Move forward through hex bytes."
  (interactive)
  (when-let* ((range (objdump--get-hex-range)))
    (let ((hex-end (cdr range)))
      (cond
       ((and (< (point) hex-end)
             (looking-at "[0-9a-f]")
             (not (looking-back "[0-9a-f]" (1- (point)))))
        (forward-char))
       ((< (point) hex-end)
        (forward-char)
        (skip-chars-forward " ")
        (when (>= (point) hex-end)
          (when (objdump--next-hex-line)
            (beginning-of-line)
            (when (looking-at "^\\s-*[0-9a-f]+:\\s-+")
              (goto-char (match-end 0))))))))))

(defun objdump-backward-byte ()
  "Move backward through hex bytes."
  (interactive)
  (when-let* ((range (objdump--get-hex-range)))
    (let ((hex-start (car range)))
      (cond
       ((> (point) hex-start)
        (backward-char)
        (when (looking-at "\\s-")
          (skip-chars-backward " ")
          (when (looking-back "[0-9a-f]" (1- (point)))
            (backward-char))))
       (t
        (when (save-excursion
                (forward-line -1)
                (objdump--line-has-hex-p))
          (forward-line -1)
          (when-let* ((prev-range (objdump--get-hex-range))
                      (prev-end (cdr prev-range)))
            (goto-char prev-end)
            (backward-char)
            (while (and (> (point) (car prev-range))
                        (not (looking-at "[0-9a-f]")))
              (backward-char)))))))))

(defun objdump-next-line ()
  "Move to the next line, preserving column when possible."
  (interactive)
  (unless (objdump--next-hex-line)
    (when (re-search-forward "^[0-9a-f]+ <.*>:$" nil t)
      (forward-line)
      (when (objdump--line-has-hex-p)
        (beginning-of-line)
        (when (looking-at "^\\s-*[0-9a-f]+:\\s-+")
          (goto-char (match-end 0)))))))

(defun objdump-previous-line ()
  "Move to the previous line, preserving column when possible."
  (interactive)
  (unless (objdump--prev-hex-line)
    (when (re-search-backward "^[0-9a-f]+ <.*>:$" nil t)
      (forward-line)
      (when (objdump--line-has-hex-p)
        (beginning-of-line)
        (when (looking-at "^\\s-*[0-9a-f]+:\\s-+")
          (goto-char (match-end 0)))))))

(defun objdump-beginning-of-line ()
  "Move to the first hex character of the line."
  (interactive)
  (when-let* ((range (objdump--get-hex-range)))
    (goto-char (car range))))

(defun objdump-end-of-line ()
  "Move to the last hex character of the line."
  (interactive)
  (when-let* ((range (objdump--get-hex-range)))
    (goto-char (cdr range))
    (backward-char)
    (while (and (> (point) (car range))
                (not (looking-at "[0-9a-f]")))
      (backward-char))))

;;; Address jumping

(defun objdump--collect-addresses ()
  "Collect all addresses from the current objdump buffer.
Return a list of (ADDR HEX-BYTES INSTRUCTION MARKER) tuples."
  (let ((addresses '())
        (max-addr-len 0))
    (save-excursion
      (goto-char (point-min))
      (while (re-search-forward
              "^\\s-*\\([0-9a-f]+\\):\\s-+\\([0-9a-f ]+\\)?\\(?:\t\\(.+\\)\\)?"
              nil t)
        (let* ((addr (match-string 1))
               (hex-bytes (or (match-string 2) ""))
               (instruction (or (match-string 3) ""))
               (marker (point-marker)))
          (setq max-addr-len (max max-addr-len (length addr)))
          (push (list addr hex-bytes instruction marker) addresses))))
    (setq objdump--longest-addr-length (+ 2 max-addr-len))
    (nreverse addresses)))

(defun objdump--format-address-candidate (addr-info)
  "Format an address candidate for completion display.
ADDR-INFO is (ADDR HEX-BYTES INSTRUCTION MARKER)."
  (let* ((addr (nth 0 addr-info))
         (completion-text (format "0x%s" addr)))
    (propertize completion-text
                'addr addr
                'hex-bytes (nth 1 addr-info)
                'instruction (nth 2 addr-info)
                'marker (nth 3 addr-info))))

(defun objdump-address-completion-annotator (cand)
  "Annotate address CAND with instruction info.
This is used by completion frameworks like marginalia."
  (let* ((hex-bytes (get-text-property 0 'hex-bytes cand))
         (instruction (get-text-property 0 'instruction cand))
         (addr-len (length cand))
         (addr-padding (make-string
                        (max 0 (- objdump--longest-addr-length addr-len))
                        ?\s)))
    (concat
     addr-padding
     "  "
     (when hex-bytes
       (concat
        (propertize hex-bytes 'face 'font-lock-comment-face)
        "\t"))
     (when instruction
       (with-temp-buffer
         (insert instruction)
         (delay-mode-hooks
           (objdump-mode)
           (font-lock-ensure)
           (buffer-string)))))))

(defun objdump-goto-raw-address (addr)
  "Go to ADDR in the objdump buffer."
  (let* ((clean-addr (replace-regexp-in-string "^0x" "" addr))
         (regexp (format "^\\s-*%s:" clean-addr)))
    (save-excursion
      (goto-char (point-min))
      (if (re-search-forward regexp nil t)
          (progn
            (goto-char (match-beginning 0))
            (set-window-point (selected-window) (point))
            (recenter))
        (message "Address %s not found" addr)))))

(defun objdump-goto-address ()
  "Jump to any address in the objdump buffer using completion."
  (interactive)
  (let* ((addresses (objdump--collect-addresses))
         (candidates (mapcar #'objdump--format-address-candidate addresses))
         (completion-category-defaults
          '((objdump-address-completion (styles basic partial-completion))))
         (completion-category-overrides
          '((objdump-address-completion (styles basic partial-completion))))
         (completion (completing-read
                      "Go to address: "
                      (lambda (str pred action)
                        (if (eq action 'metadata)
                            '(metadata (category . objdump-address-completion))
                          (complete-with-action action candidates str pred))))))
    (when-let* ((marker (get-text-property 0 'marker completion)))
      (goto-char marker)
      (recenter))))

;;; Hexl integration

(defun objdump-ensure-hexl-buffer ()
  "Ensure we have a `hexl-mode' buffer for the binary file.
Return the buffer or nil if the binary file cannot be found."
  (unless (and objdump-binary-buffer
               (buffer-live-p objdump-binary-buffer))
    (when (and objdump-file-name
               (file-exists-p objdump-file-name))
      (let ((buf (find-file-noselect objdump-file-name)))
        (with-current-buffer buf
          (unless (eq major-mode 'hexl-mode)
            (hexl-mode))
          (setq objdump-binary-buffer buf)))))
  objdump-binary-buffer)

(defun objdump-visit-address-in-hexl ()
  "Visit the address from the current objdump line in a `hexl-mode' buffer."
  (interactive)
  (let ((addr (objdump-get-address-at-point)))
    (unless addr
      (user-error "No valid address found on current line"))
    (unless objdump-file-name
      (user-error "No binary file path stored"))
    (unless (file-exists-p objdump-file-name)
      (user-error "Binary file %s not found" objdump-file-name))
    (find-file-other-window objdump-file-name)
    (unless (eq major-mode 'hexl-mode)
      (hexl-mode))
    (unless objdump-hexl-window-shrunk
      (shrink-window-horizontally 27)
      (setq objdump-hexl-window-shrunk t))
    (hexl-goto-address addr)))

;;; Imenu support

(defun objdump--compute-function-size (start-addr next-addr)
  "Compute function size from START-ADDR to NEXT-ADDR."
  (when (and start-addr next-addr)
    (- (string-to-number next-addr 16)
       (string-to-number start-addr 16))))

(defun objdump-imenu-create-index ()
  "Create imenu index for the objdump buffer."
  (let ((index-alist '())
        (max-len 0)
        (max-addr-len 0)
        (prev-addr nil))
    (save-excursion
      (goto-char (point-min))
      (while (re-search-forward "^\\([0-9a-f]+\\) <\\([^>]+\\)>:$" nil t)
        (let* ((addr (match-string 1))
               (name (match-string 2))
               (name-len (length name))
               (addr-len (+ 2 (length addr)))
               (size (when prev-addr
                       (objdump--compute-function-size prev-addr addr)))
               (location (point-marker))
               (completion-item name))
          (setq max-len (max max-len name-len)
                max-addr-len (max max-addr-len addr-len))
          (put-text-property 0 (length completion-item)
                             'objdump-address addr completion-item)
          (when size
            (put-text-property 0 (length completion-item)
                               'objdump-size size completion-item))
          (push (cons completion-item location) index-alist)
          (setq prev-addr addr))))
    (setq objdump--longest-symbol-length (+ max-len 2)
          objdump--longest-addr-length (+ max-addr-len 2))
    (nreverse index-alist)))

;;; Main command

(defun objdump-revert ()
  "Rerun objdump on the object file."
  (interactive)
  (unless objdump-file-name
    (error "No defined object file name for this buffer"))
  (let ((pos (point)))
    (objdump objdump-file-name)
    (goto-char pos)))

;;;###autoload
(defun objdump (filename)
  "Run objdump to disassemble FILENAME and display the result."
  (interactive
   (list (read-file-name "Object file to disassemble: " nil nil t)))
  (let ((output-buffer (get-buffer-create (concat "*Objdump " filename "*")))
        (command (concat objdump-command " -dCSlr " (shell-quote-argument filename))))
    (with-current-buffer output-buffer
      (let ((inhibit-read-only t))
        (erase-buffer)))
    (message "Running %s..." command)
    (shell-command command output-buffer)
    (with-current-buffer output-buffer
      (objdump-mode)
      (setq objdump-file-name filename))
    (switch-to-buffer output-buffer)
    (message "%s... %s" command
             (propertize "DONE" 'face '(:inherit success :weight bold)))))

;;; Mode definition

;;;###autoload
(define-derived-mode objdump-mode special-mode "Objdump"
  "Major mode for viewing object file disassembly.

\\{objdump-mode-map}"
  (setq font-lock-defaults '(objdump-font-lock-keywords))
  (setq truncate-lines t)
  (setq imenu-create-index-function #'objdump-imenu-create-index)
  (setq-local beginning-of-defun-function #'objdump-beginning-of-defun)
  (setq-local end-of-defun-function #'objdump-end-of-defun)
  (advice-add 'imenu :after
              (lambda (&rest _)
                (beginning-of-line)
                (recenter 0))))

;;; Auto-mode setup

(defun objdump--file-should-use-objdump-p (filename)
  "Return non-nil if FILENAME should be opened with objdump.
This checks for object file extensions or executable files."
  (or (string-match-p "\\.\\(o\\|so\\|a\\|ko\\|dylib\\)\\'" filename)
      (and (file-executable-p filename)
           (not (file-directory-p filename))
           (not (string-match-p "\\.\\(sh\\|bash\\|zsh\\|fish\\|py\\|pl\\|rb\\|el\\)\\'" filename)))))

(defun objdump-find-file-hook ()
  "Hook to automatically use objdump-mode for binary/object files."
  (when (and buffer-file-name
             (objdump--file-should-use-objdump-p buffer-file-name))
    (let ((filename buffer-file-name))
      (kill-buffer (current-buffer))
      (objdump filename))))

;;;###autoload
(add-hook 'find-file-hook #'objdump-find-file-hook)

(provide 'objdump-mode)
;;; objdump-mode.el ends here
