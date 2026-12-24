;; -*- lexical-binding: t; -*-

;;; Bloblox Rojo/Luau project tools
;; (let ((bloblox-emacs-dir (expand-file-name "~/xos/projects/bloblox/first/emacs")))
;;   (when (file-directory-p bloblox-emacs-dir)
;;     (add-to-list 'load-path bloblox-emacs-dir)
;;     (require 'bloblox)
;;     (use-package eglot-luau
;;       :ensure t
;;       :defer t
;;       :commands (eglot-luau-setup))))

;;; TODO [0/4]
;; - [ ] find-header (C-h C-h)
;; - [ ] consult-apropos package
;; - [ ] Make C-d on isearch deletes the searched region
;; - [ ] Make C-M-j continue the numbered list
;;        1. Module names MUST be capitalized
;;        2. |

(defun my/ielm-load-buffer ()
  "Send the current buffer's contents to the already-running *ielm* and evaluate it there."
  (interactive)
  (let ((ielm-buf (get-buffer "*ielm*"))
        (code (buffer-substring-no-properties (point-min) (point-max))))
    (unless ielm-buf
      (user-error "No *ielm* buffer is running; start it with M-x ielm"))
    (with-current-buffer ielm-buf
      (goto-char (point-max))
      ;; Discard any half-typed input at the prompt
      (delete-region (ielm-pm) (point-max))
      (insert code)
      (ielm-send-input))
    (display-buffer ielm-buf)))

(define-key emacs-lisp-mode-map (kbd "C-c C-l") #'my/ielm-load-buffer)




(use-package witness
  :load-path "~/.config/emacs/lisp/witness"
  :bind ("C-x j" . witness-jump)
  :bind ("C-x s" . witness-set)
  :config 
  (setq witness-persist-policy 'kill
        witness-jump-interface 'consult
        witness-jump-completion-styles '(flex basic)
        witness-index-roots '("/")) ; Search the entire filesystem.
  
  (global-witness-mode 1))


(use-package fuzzlaw-mode
  :load-path "~/.config/emacs/lisp/fuzzlaw-mode"
  :config (add-to-list 'auto-mode-alist '("\\.fuzz\\'" . fuzzlaw-mode)))

;;; Melpa

(require 'package)
(add-to-list 'package-archives '("melpa" . "https://melpa.org/packages/") t)
(package-initialize)

;;; Keybinds

(global-set-key (kbd "C-h M-f") 'find-function)
(global-set-key (kbd "C-c c") 'quick-calc)
(global-set-key (kbd "C-M-<tab>") 'indent-relative)
(global-set-key (kbd "C-h C-l") 'find-library)
(global-set-key (kbd "C-h M-h") 'remove-hook)
(global-set-key (kbd "C-h C-b") 'button-describe)
(global-set-key (kbd "C-h C-v") 'set-variable)
(global-set-key (kbd "C-c p") 'beginning-of-buffer)
(global-set-key (kbd "C-c n") 'end-of-buffer)
(global-set-key (kbd "C-S-o") 'duplicate-dwim)
(global-set-key (kbd "C-x C-r") 'consult-recent-file)
(global-set-key (kbd "C-h C-f") 'describe-face)
(global-set-key (kbd "C-x k") 'kill-current-buffer)
(global-set-key (kbd "C-c i") 'consult-imenu)
(setq imenu-auto-rescan t)
(global-set-key (kbd "C-h t") 'consult-theme)
(global-set-key (kbd "C-x i") 'package-install)
(global-set-key (kbd "M-n") 'forward-paragraph)
(global-set-key (kbd "M-p") 'backward-paragraph)
(global-set-key (kbd "C-x C-t") 'transpose-regions)
(global-set-key (kbd "C-c f") #'laluxx/toggle-init-files)
(global-set-key (kbd "C-c r") 'comment-or-uncomment-region)
(global-set-key (kbd "C-h C-g") 'garbage-collect)
(global-set-key (kbd "C-x C-g") 'find-grep)
(global-set-key (kbd "C-x x b") 'consult-line-multi)

(require 'woman)
(keymap-global-set "C-h w"
                   (lambda ()
                     (interactive)
                     (let ((woman-use-topic-at-point t))
                       (woman))))


(global-set-key (kbd "C-S-l") 'downcase-dwim)
(global-set-key (kbd "<mouse-8>") 'previous-buffer)
(global-set-key (kbd "<mouse-9>") 'next-buffer)
(global-set-key (kbd "C-h M-a") 'advice-remove)
(global-set-key (kbd "C-=") 'text-scale-increase)
(global-set-key (kbd "C-c C-g") 'gud-gdb)
(global-set-key (kbd "C-M-S-o") 'copy-from-above-command)

(setq delete-pair-blink-delay nil)
(global-set-key (kbd "C-S-d") 'laluxx/delete-or-insert-pair)
(global-set-key (kbd "M-0") 'laluxx/delete-or-insert-pair)

(global-set-key (kbd "C-M-=") 'text-scale-increase)
(global-set-key (kbd "C-M--") 'text-scale-decrease)


(defun laluxx/transpose-chars (&optional arg)
  (interactive "*p")
  (let* ((cb (char-before))
         (ca (char-after))
         ;; Ensure we aren't at the very edge of a buffer where char-before/after are nil
         (pair (and cb ca (string cb ca)))
         (match (cdr (assoc pair '(("->" . "<-") ("<-" . "->")
                                   ("!=" . "==") ("==" . "!=")
                                   ("<=" . ">=") (">=" . "<=")
                                   ("+=" . "-=") ("-=" . "+=")
                                   ("++" . "--") ("--" . "++"))))))
    (if match
        (progn
          (delete-region (1- (point)) (1+ (point)))
          (insert (substring match 0 1))
          (save-excursion (insert (substring match 1 2))))
      (transpose-chars arg))))


(keymap-global-set "C-t" 'laluxx/transpose-chars)
(keymap-global-set "C-S-t" (lambda () (interactive) (laluxx/transpose-chars -1)))

(global-set-key (kbd "M-N") 'transpose-paragraphs)
(global-set-key (kbd "M-P") (lambda () (interactive) (transpose-paragraphs -1)))


;; Nuke the nested fraction maps directly from the translation layer
(define-key iso-transl-ctl-x-8-map "1" nil)
(define-key iso-transl-ctl-x-8-map "2" nil)
(define-key iso-transl-ctl-x-8-map "3" nil)
(define-key iso-transl-ctl-x-8-map "0" "⁰")
(define-key iso-transl-ctl-x-8-map "1" "¹")
(define-key iso-transl-ctl-x-8-map "2" "²")
(define-key iso-transl-ctl-x-8-map "3" "³")
(define-key iso-transl-ctl-x-8-map "4" "⁴")
(define-key iso-transl-ctl-x-8-map "5" "⁵")
(define-key iso-transl-ctl-x-8-map "6" "⁶")
(define-key iso-transl-ctl-x-8-map "7" "⁷")
(define-key iso-transl-ctl-x-8-map "8" "⁸")
(define-key iso-transl-ctl-x-8-map "9" "⁹")



(defun laluxx/transpose (arg)
  "Transpose the current line or active region."
  (interactive "p")
  (if (use-region-p)
      (let* ((column (current-column))
             (beg (save-excursion (goto-char (region-beginning)) (line-beginning-position)))
             (end (save-excursion (goto-char (region-end)) (if (bolp) (point) (line-beginning-position 2))))
             (len (- end beg))
             (direction (if (>= arg 0) 1 -1)))
        (let ((region (delete-and-extract-region beg end)))
          (forward-line direction)
          (save-excursion (insert region))
          ;; Re-select the exact original length to prevent "growth"
          (set-mark (point))
          (goto-char (+ (point) len))
          (exchange-point-and-mark)
          (move-to-column column)
          (setq deactivate-mark nil)))
    (transpose-lines arg)))

(global-set-key (kbd "C-S-p") (lambda () (interactive) (laluxx/transpose -1)))
(global-set-key (kbd "C-S-n") (lambda () (interactive) (laluxx/transpose 1)))


(global-set-key (kbd "C-h C-c") 'describe-char)


;;; Region

(delete-selection-mode)


;; Modal i guess
(defun insert-or (key action)
  "Bind KEY to insert itself or run ACTION on region.
Fully preserves undo behavior for self-insertion."
  (if (string= key (char-to-string (string-to-char key))) ; single character keys only
      (define-key (current-global-map) (kbd key)
                  `(menu-item "" nil :filter
                              (lambda (&optional _)
                                (if (use-region-p)
                                    (progn
                                      (setq this-command ',action)
                                      ',action)
                                  (setq this-command 'self-insert-command)
                                  (let ((last-command-event ,(string-to-char key)))
                                    'self-insert-command)))))
    (define-key (current-global-map) (kbd key)
                `(lambda ()
                   (interactive)
                   (if (use-region-p)
                       (call-interactively ',action)
                     (insert ,key))))))

(insert-or "a" 'align)
(insert-or "n" 'rectangle-number-lines)
(insert-or "d" 'delete-region)
(insert-or "s" 'laluxx/kill-strings-in-region)
(insert-or "p" 'laluxx/kill-parentheses-in-region)
(insert-or "c" 'comment-dwim)
(insert-or "g" 'laluxx/google-this)
(global-set-key (kbd "C-c g") 'laluxx/google-this)
(insert-or "e" 'eval-region)
(insert-or "," 'align-commas-in-region)


(setq browse-url-browser-function #'browse-url-firefox
      browse-url-firefox-program "firefox")

(defun laluxx/google-this (query)
  "Open QUERY directly if it looks like a URL, otherwise search Google.
Interactively uses the active region, or the symbol at point if no region is active."
  (interactive
   (list (if (use-region-p)
             (buffer-substring-no-properties (region-beginning) (region-end))
           (thing-at-point 'symbol t)))) ;; The 't' strips text properties
  (let ((q (and query (string-trim query))))
    (cond
     ((or (null q) (string-empty-p q))
      (message "No region or thing at point to search!"))
     ;; Has a scheme: https://..., file://..., etc.
     ((string-match-p "\\`[a-zA-Z][a-zA-Z0-9+.-]*://" q)
      (browse-url q))
     ;; Bare domain: example.com, www.foo.org/path
     ((string-match-p "\\`\\(?:www\\.\\)?[^ /]+\\.[a-zA-Z]\\{2,\\}\\(?:/\\S-*\\)?\\'" q)
      (browse-url (concat "https://" q)))
     (t
      (browse-url (concat "https://www.google.com/search?q="
                          (url-hexify-string q)))))))




;;; Syntax table

;; ;; Treat Top Left and Top Right corners as matching parentheses
;; (modify-syntax-entry ?⌜ "(⌝" (standard-syntax-table))
;; (modify-syntax-entry ?⌝ ")⌜" (standard-syntax-table))

;; ;; Treat Bottom Left and Bottom Right corners as matching parentheses
;; (modify-syntax-entry ?⌞ "(⌟" (standard-syntax-table))
;; (modify-syntax-entry ?⌟ ")⌞" (standard-syntax-table))




;;; EWW

(global-set-key (kbd "C-c e") 'eww)

(defun laluxx/setup-eww ()
  (olivetti-mode)
  (olivetti-set-width 118))

(add-hook 'eww-mode-hook #'laluxx/setup-eww)

(defvar laluxx/eww-just-searched nil
  "Flag to indicate if the EWW render was triggered by a new search.")

(defun laluxx/eww-set-search-flag (&rest _)
  (setq laluxx/eww-just-searched t))

(advice-add 'eww :before #'laluxx/eww-set-search-flag)

(defun laluxx/eww-hide-top-lines ()
  "Hide the top lines of an EWW buffer, but only on the initial search."
  (when laluxx/eww-just-searched
    (goto-char (point-min))
    (forward-line 10)
    (recenter 0)
    ;; Turn the flag off so clicking links doesn't trigger this!
    (setq laluxx/eww-just-searched nil)))

(add-hook 'eww-after-render-hook #'laluxx/eww-hide-top-lines)


;;; PERFORMANCE

;; I read left to right, emacs.
(setq-default bidi-display-reordering 'left-to-right
              bidi-paragraph-direction 'left-to-right)
(setq bidi-inhibit-bpa t)

;; (setq redisplay-skip-fontification-on-input t)

;; (add-hook 'after-save-hook
;;           #'executable-make-buffer-file-executable-if-script-p)


;;; Gnus

(global-set-key (kbd "C-c g") 'gnus)

(setq gnus-select-method
      '(nnimap "gmail"
               (nnimap-address "imap.gmail.com")
               (nnimap-server-port 993)
               (nnimap-stream ssl)
               ;; Gnus asks for these if you leave them out, but setting them here is faster.
               (nnimap-user "lorenzoaddamo10@gmail.com")))

(setq user-mail-address "lorenzoaddamo10@gmail.com")


;;; UI

(defun display-startup-echo-area-message ()
  (message ""))

(setq initial-scratch-message nil)
(setq inhibit-startup-message t)
(setq frame-resize-pixelwise t)
(setq-default cursor-in-non-selected-windows t)

(use-package ligature
  :ensure t
  :config
  ;; NOTE This config is specific for Jetbrains mono
  (ligature-set-ligatures 't '("--" "---" "==" "===" "!=" "!==" "=!="
                               "=:=" "=/=" "<=" ">=" "&&" "&&&" "&=" "++" "+++" "***" ";;" "!!"
                               "??" "???" "?:" "?." "?=" "<:" ":<" ":>" ">:" "<:<" "<>" "<<<" ">>>"
                               "<<" ">>" "||" "-|" "_|_" "|-" "||-" "|=" "||=" "##" "###" "####"
                               "#{" "#[" "]#" "#(" "#?" "#_" "#_(" "#:" "#!" "#=" "^=" "<$>" "<$"
                               "$>" "<+>" "<+" "+>" "<*>" "<*" "*>" "</" "</>" "/>" "<!--" "<#--"
                               "-->" "->" "->>" "<<-" "<-" "<=<" "=<<" "<<=" "<==" "<=>" "<==>"
                               "==>" "=>" "=>>" ">=>" ">>=" ">>-" ">-" "-<" "-<<" ">->" "<-<" "<-|"
                               "<=|" "|=>" "|->" "<->" "<~~" "<~" "<~>" "~~" "~~>" "~>" "~-" "-~"
                               "~@" "[||]" "|]" "[|" "|}" "{|" "[<" ">]" "|>" "<|" "||>" "<||"
                               "|||>" "<|||" "<|>" "..." ".." ".=" "..<" ".?" "::" ":::" ":=" "::="
                               ":?" ":?>" "//" "///" "/*" "*/" "/=" "//=" "/==" "@_" "__" "???"
                               "<:<" ";;;"))
  (global-ligature-mode t))




;;;; Window dividers

(setq window-divider-default-right-width 1)
(window-divider-mode)

(defun laluxx/set-window-divider-colors ()
  (interactive)
  (let ((bg-color (face-attribute 'default :background nil t)))
    (set-face-foreground 'window-divider bg-color)
    (set-face-background 'window-divider bg-color)))

(advice-add 'enable-theme :after
            (lambda (&rest _)
              (laluxx/set-window-divider-colors)))


;;;; Theme

(setq custom-safe-themes t)
(setq-default cursor-in-non-selected-windows nil)

(use-package doom-themes
  :load-path "~/.config/emacs/lisp/themes"
  ;; :config  (load-theme 'doom-one)
  )

;; (use-package iris-theme
;;   :load-path "~/.config/emacs/lisp/iris-theme"
;;   :config (load-theme 'iris))


(use-package kaolin-themes
  :ensure t
  :config (load-theme 'kaolin-galaxy)
  )


(custom-theme-set-faces
  'kaolin-galaxy
  `(cursor                       ((t :background "#9587DD")))
  `(diredfl-file-suffix          ((t :foreground "#615B75")))
  `(diredfl-dir-name             ((t :foreground "#9587DD")))
  `(org-block                    ((t :background "#1a191e")))
  `(org-code                     ((t :foreground "#9587DD")))
  `(org-document-info-keyword    ((t :foreground "#615B75")))
  `(org-block-begin-line         ((t :foreground "#5e5c70" :background "#1d1c21" :height 0.9 :extend t)))
  `(org-block-end-line           ((t :foreground "#5e5c70" :background "#1d1c21" :height 0.9 :extend t)))
  `(org-document-title           ((t :foreground "#41b0f3")))
  `(org-level-1                  ((t :foreground "#9587DD" :height 1.7 :weight bold)))
  `(org-level-2                  ((t :foreground "#709688" :height 1.6 :weight bold)))
  `(outline-1                    ((t :foreground "#9587DD" :weight bold)))
  `(outline-2                    ((t :foreground "#709688" :weight bold)))
  `(outline-3                    ((t :foreground "#cea2ca" :weight bold)))
  `(outline-4                    ((t :foreground "#f5c791" :weight bold)))
  `(outline-5                    ((t :foreground "#65E6A7" :weight bold)))
  `(outline-6                    ((t :foreground "#ef6787" :weight bold)))
  `(font-lock-constant-face      ((t :foreground "#9587DD" :weight black)))
  `(font-lock-variable-name-face ((t :foreground "#cea2ca" :weight black)))
  `(font-lock-comment-face       ((t :foreground "#615B75" :weight normal)))
  `(font-lock-type-face          ((t :foreground "#ef6787")))
  `(font-lock-builtin-face       ((t :foreground "#615B75")))
  `(completions-common-part      ((t :foreground "#cea2ca" :weight black)))
  `(completions-first-difference ((t :foreground "#bebec4" :weight black)))
  `(orderless-match-face-0       ((t :foreground "#cea2ca" :weight black)))
  `(orderless-match-face-1       ((t :foreground "#9587DD" :weight black)))
  `(orderless-match-face-2       ((t :foreground "#ef6787" :weight black)))
  `(font-lock-keyword-face       ((t :foreground "#9587DD" :weight black)))
  `(show-paren-match             ((t :foreground "#9587DD" :background "#2a2931" :weight bold)))
  `(region                       ((t :foreground "#bebec4" :background "#2B2638" :weight normal)))
  `(vertico-current              ((t :background "#2a2931" :weight bold)))
  `(lazy-highlight               ((t :background "#2a2931" :weight bold)))
  `(isearch                      ((t :foreground "#9587DD" :background "#2a2931" :weight bold)))
  `(mode-line-buffer-id          ((t :foreground "#9587DD")))
  `(mode-line-emphasis           ((t :foreground "#9587DD")))
  `(doom-modeline-buffer-path    ((t :foreground "#cea2ca")))
  `(highlight                    ((t :background "#2a2931" :weight bold)))
  `(match                        ((t :foreground "#9587DD" :weight black)))
  `(corfu-current                ((t :background "#2a2931" :weight bold)))
  `(corfu-annotations            ((t :foreground "#615B75")))
  `(corfu-border                 ((t :background "#191a1b")))
  `(corfu-bar                    ((t :background "#9587DD")))
  `(minibuffer-prompt            ((t :foreground "#9587DD" :weight bold)))
  `(minibuffer-nonselected       ((t :foreground "#ef6787" :weight black)))
  `(erc-prompt-face              ((t :foreground "#9587DD" :weight bold)))
  `(erc-current-nick-face        ((t :foreground "#9587DD" :weight black)))
  `(erc-timestamp-face           ((t :foreground "#9587DD")))
  `(header-line                  ((t :foreground "#cea2ca" :background "#2a2931" :underline (:color "#31303A" :position t))))
  `(laluxx/occur-header-line     ((t :foreground "#cea2ca" :background "#2a2931" :underline (:color "#31303A" :position t) :extend t)))
  `(woman-bold                   ((t :foreground "#9587DD" :weight bold)))
  `(info-title-1                 ((t :foreground "#9587DD" :height 1.3 :weight bold)))
  `(info-title-2                 ((t :foreground "#9587DD" :height 1.2 :weight bold)))
  `(info-title-3                 ((t :foreground "#9587DD" :height 1.1 :weight bold)))
  `(info-title-4                 ((t :foreground "#9587DD" :weight bold)))
  `(Info-quoted                  ((t :foreground "#cea2ca" :weight bold)))
  `(eww-valid-certificate        ((t :foreground "#6dd797" :weight regular)))
  `(diff-added                   ((t :foreground "#6dd797" :background "#30453d" :extend t)))
  `(diff-removed                 ((t :foreground "#e84c58" :background "#45282f" :extend t)))
  `(diff-hunk-header             ((t :foreground "#e6e6e8" :background "#3d3b46" :extend t)))
)


;; TODO When the theme is loaded..
;; (custom-theme-set-faces
;;   'kaolin-eclipse
;;   `(region                 ((t :background "#251925" :foreground "#93689A" :weight bold)))
;;   `(header-line            ((t :background "#261926" :foreground "#93689A" :weight bold)))
;;   `(erc-timestamp-face     ((t :background nil       :foreground "#93689A" :weight bold)))
;;   `(erc-current-nick-face  ((t :background nil       :foreground "#9587DD" :weight black)))
;;   `(vertico-current        ((t :background "#332433" :foreground "#bebec4" :box (:line-width -1 :color "#3D293D") :weight normal)))
;;   `(orderless-match-face-0 ((t :background nil       :foreground "#C991E1" :weight black))); Bright Orchid
;;   `(orderless-match-face-1 ((t :background nil       :foreground "#8DE197" :weight black))); Soft Mint :weight
;;   `(orderless-match-face-3 ((t :background nil       :foreground "#F4A9DA" :weight black))); Cotton Candy :weight
;;   `(match                  ((t :background "#3D2B3D" :foreground "#E1ACFF" :weight black :underline (:color "#E1ACFF" :style line :position t))))
;;   `(fringe                 ((t :foreground "#7A6884")))
;;   `(isearch                ((t :background "#251925" :foreground "#93689A" :weight black :underline nil)))
;;   `(lazy-highlight         ((t :background nil       :foreground "#7A6884" :underline (:color "#4D3B4D" :style line))))
;;   `(font-lock-builtin-face ((t :foreground "#e361c3")))
;;   `(font-lock-string-face  ((t :foreground "#6bd9db")))
;;   `(show-paren-match       ((t :background "#332433" :foreground "#e361c3" :weight black)))
;;   `(minibuffer-nonselected ((t :background nil       :foreground "#9587DD" :weight black)))
;;   `(help-key-binding       ((t :background nil       :foreground "#9587DD" :weight black)))
;;   `(magit-header-line      ((t :background "#261926"        :foreground "#93689A" :box (:line-width 3 :color "#261926") :weight bold)))
;;   `(magit-diff-added-highlight  ((t :background "#3e493d" :foreground "#98be65" :weight bold)))
;;   `(magit-diff-removed-highlight  ((t :background "#4f343a" :foreground "#ff6c6b" :weight bold)))
;;   `(magit-diff-added  ((t :background "#333a38" :foreground "#799850" :weight bold)))
;;   `(magit-diff-removed  ((t :background "#392d34" :foreground "#cc5655" :weight bold)))
;;   `(magit-diff-hunk-heading-highlight  ((t :background "#a9a1e1" :foreground "#282c34" :weight bold)))
;;   `(rainbow-delimiters-unmatched-face  ((t :background "#512634" :foreground "#e84c58" :weight bold)))
;;   `(org-level-1  ((t :foreground "#9587DD" :height 1.7 :weight bold)))
;;   `(org-level-2  ((t :foreground "#C68EDE" :height 1.6 :weight bold)))
;;   `(org-level-3  ((t :foreground "#7A6884" :height 1.5 :weight bold)))
;;   `(org-code     ((t :foreground "#9587DD" :weight bold)))
;;   `(markdown-code-face  ((t :background "#332433" :extend t)))

;;  )

(use-package rainbow-delimiters
  :ensure t
  :hook ((prog-mode . rainbow-delimiters-mode)
         (cider-repl-mode . rainbow-delimiters-mode)
         (comint-mode . rainbow-delimiters-mode)
         ))

(use-package rainbow-mode
  :ensure t
  :hook org-mode prog-mode help-mode)


(use-package crystal-point
  :ensure t
  :config (crystal-point-enable))

(use-package hl-todo
  :ensure t
  :hook ((org-mode . hl-todo-mode)
         (prog-mode . hl-todo-mode))
  :bind (("<next>" . hl-todo-next)
         ("<prior>" . hl-todo-previous))
  :config
  (setq hl-todo-highlight-punctuation ":"
        hl-todo-keyword-faces
        `(("TODO"       warning bold)
          ("FIXME"      error bold)
          ("FIX"        error bold)
          ("BUG"        error bold)
          ("ERROR"      error bold)
          ("WRONG"      error bold)
          ("HACK"       font-lock-constant-face bold)
          ("REVIEW"     font-lock-keyword-face bold)
          ("NOTE"       success bold)
          ("DONE"       success bold)
          ("IMPORTANT"  success bold)
          ("PASS"       success bold)
          ("FAIL"       error bold)
          ("DEPRECATED" font-lock-doc-face bold)
          ("AFTER"      font-lock-constant-face bold)
          ("OR"         font-lock-keyword-face bold)
          ("AND"        font-lock-keyword-face bold)
          ("NOTICE"     font-lock-keyword-face bold)
          ("NEXT"       font-lock-keyword-face bold)
          ("MAYBE"      font-lock-keyword-face bold)
          ("SYNTAX"     font-lock-keyword-face bold)
          ("LATER"      font-lock-doc-face bold))))

;;; ERC

;; (require 'erc)
;; (require 'erc-sasl)

;; (setq erc-server "irc.libera.chat")
;; (setq erc-port 6697)
;; (setq erc-nick "Codeko")
;; (setq erc-user-full-name "Codeko")
;; (setq erc-email-userid "user")

;; (setq erc-server-auto-reconnect t)
;; (setq erc-try-new-nick-p t)
;; (setq erc-nick-uniquifier "`")

;; (setq erc-use-auth-source-for-nickserv-password t)

;; (setq erc-sasl-user "Codeko")
;; (setq erc-sasl-mechanism 'plain)

;; (setq erc-autojoin-timing 'ident)
;; (setq erc-autojoin-delay 3)
;; (setq erc-autojoin-channels-alist
;;       '((Libera.Chat
;;          "#lispcafe"
;;          "##dependent")))

;; (setq erc-hide-list
;;       '("JOIN"
;;         "PART"
;;         "QUIT"
;;         "NICK"
;;         "MODE"
;;         "AWAY"
;;         "324"
;;         "329"
;;         "331"
;;         "332"
;;         "333"
;;         "353"
;;         "366"))

;; (setq erc-track-exclude-types
;;       '("JOIN"
;;         "PART"
;;         "QUIT"
;;         "NICK"
;;         "MODE"
;;         "AWAY"
;;         "324"
;;         "329"
;;         "331"
;;         "332"
;;         "333"
;;         "353"
;;         "366"))

;; (setq erc-track-exclude-server-buffer t)
;; (setq erc-track-showcount t)
;; (setq erc-track-shorten-start 1)
;; (setq erc-track-shorten-cutoff 12)
;; (setq erc-track-visibility 'visible)
;; (setq erc-track-when-inactive nil)

;; (setq erc-keywords
;;       '("Codeko"))

;; (setq erc-beep-p nil)
;; (setq erc-beep-match-types nil)
;; (setq erc-prompt-for-password nil)
;; (setq erc-prompt-for-channel-key nil)
;; (setq erc-auto-query 'window-noselect)
;; (setq erc-receive-query-display 'window-noselect)
;; (setq erc-query-display 'window)

;; (setq erc-fill-column 100)
;; (setq erc-fill-function 'erc-fill-variable)
;; (setq erc-fill-static-center 22)
;; (setq erc-timestamp-format "[%H:%M] ")
;; (setq erc-insert-timestamp-function 'erc-insert-timestamp-left)
;; (setq erc-hide-timestamps nil)

;; (setq erc-kill-buffer-on-part t)
;; (setq erc-kill-queries-on-quit t)
;; (setq erc-kill-server-buffer-on-quit t)

;; (setq erc-log-channels-directory
;;       (expand-file-name "erc/logs/" user-emacs-directory))
;; (setq erc-save-buffer-on-part t)
;; (setq erc-log-write-after-send t)
;; (setq erc-log-write-after-insert t)

;; (setq erc-modules
;;       '(autojoin
;;         button
;;         completion
;;         fill
;;         irccontrols
;;         keep-place
;;         list
;;         match
;;         menu
;;         move-to-prompt
;;         netsplit
;;         networks
;;         readonly
;;         ring
;;         sasl
;;         stamp
;;         track))

;; (defun laluxx/erc ()
;;   "Connect to Libera.Chat with ERC."
;;   (interactive)
;;   (erc-tls :server erc-server
;;            :port erc-port
;;            :nick erc-nick))

;; (defun laluxx/erc-mode-setup ()
;;   "Setup ERC buffers."
;;   (setq truncate-lines nil)
;;   (setq-local scroll-conservatively 101)
;;   (setq-local scroll-margin 0))

;; (add-hook 'erc-mode-hook #'laluxx/erc-mode-setup)


;;; Modeline

(use-package doom-modeline
  :ensure t
  :config
  (setq doom-modeline-bar-width 0
        doom-modeline-workspace-name nil)
  (doom-modeline-mode))



(defvar-local my-org-recenter-top-next nil)

(defun my-org-mark-recenter-top (&rest _)
  (setq my-org-recenter-top-next t))

(defun my-org-recenter ()
  (interactive)
  (if my-org-recenter-top-next
      (progn
        (setq my-org-recenter-top-next nil)
        (recenter 0))
    (recenter-top-bottom)))

(with-eval-after-load 'org
  (advice-add 'org-next-visible-heading
              :after #'my-org-mark-recenter-top)

  (advice-add 'org-previous-visible-heading
              :after #'my-org-mark-recenter-top)

  (define-key org-mode-map (kbd "C-l") #'my-org-recenter))
;;; Editing

(electric-pair-mode t)
(setq kill-whole-line t)
(setq-default indent-tabs-mode nil)
(setq duplicate-line-final-position 1)
(setq duplicate-region-final-position 1)
(recentf-mode)

(require 'server)
(unless (server-running-p)
  (server-start))

(setq make-backup-files nil)
(setq auto-save-default nil)

(global-auto-revert-mode)
(setq auto-revert-interval 0.1)
(setq auto-revert-idle-time 0.1)

(save-place-mode)
(savehist-mode)

(use-package iedit
  :ensure t
  :defer t
  :bind (("M-i" . laluxx/iedit-forward-word)
         ("M-I" . laluxx/iedit-backward-word)
         ("C-M-;" . nil))
  :config
  (defun laluxx/iedit-forward-word()
    "Activate iedit-mode and go to the end of the current word."
    (interactive)
    (iedit-mode)
    (forward-word))

  (defun laluxx/iedit-backward-word()
    "Activate iedit-mode and go to the end of the current word."
    (interactive)
    (iedit-mode)
    (backward-word)))

;;;; Align

(with-eval-after-load 'align
  (add-to-list
   'align-rules-list
   '(numeric-columns
     (regexp . "[-+]?[0-9][0-9_]*\\([ \t]+\\)[-+]?[0-9]")
     (group . 1)
     (repeat . t)
     (spacing . 1)
     (tab-stop . nil))))


;;;; Lispy

;; TODO Copy a minimal version
;; (use-package lispy
;;   :ensure t
;;   :hook
;;   ((lisp-data-mode . lispy-mode)
;;    (emacs-lisp-mode . lispy-mode)
;;    (lisp-mode . lispy-mode)
;;    (lisp-interaction-mode . lispy-mode)
;;    (scheme-mode . lispy-mode)
;;    (monad-mode . lispy-mode))
;;   :config
;;   (defun laluxx/recenter-after-special-lispy-outline-next (&rest _)
;;     "Recenter the heading at the top after `special-lispy-outline-next'."
;;     (recenter-top-bottom 0))

;;   (advice-add 'special-lispy-outline-next
;;               :after
;;               #'laluxx/recenter-after-special-lispy-outline-next))

(defun comment-sexp (&optional arg)
  "Comment the sexp at or following point.
With prefix ARG, comment that many sexps starting from point.
If ARG is negative, comment -ARG sexps ending at point.
If the last command was `comment-sexp', it calls `undo' instead."
  (interactive "P")
  (if (eq last-command 'comment-sexp)
      (undo)
    (save-excursion
      (let* ((n (prefix-numeric-value arg))
             (start (point))
             end)
        (if (< n 0)
            ;; Negative argument - go backward
            (progn
              (setq end start)
              (forward-sexp n)
              (setq start (point)))
          ;; Positive argument - go forward
          (progn
            (forward-sexp n)
            (setq end (point))))
        ;; Comment the region
        (comment-region start end)
        ;; Reindent to preserve proper formatting
        (indent-region start end)))))

(global-set-key (kbd "C-M-;") 'comment-sexp)


(defun laluxx/wrap-sexp (&optional arg)
  "Wrap the following sexp(s) with delimiters.
With a numeric prefix ARG (e.g., M-3), wrap that many sexps in ().
With one prefix arg (C-u), wrap one sexp with [].
With two prefix args (C-u C-u), wrap one sexp with {}."
  (interactive "P")
  (let* ((count (if (numberp arg) arg 1))
         (wrapper (cond
                   ((equal arg '(16)) '("{" . "}"))
                   ((equal arg '(4))  '("[" . "]"))
                   (t                 '("(" . ")"))))
         (start (car (or (bounds-of-thing-at-point 'sexp)
                         (bounds-of-thing-at-point 'symbol)))))
    (when start
      (save-excursion
        (goto-char start)
        (forward-sexp count)
        (insert (cdr wrapper))
        (goto-char start)
        (insert (car wrapper))))))

(global-set-key (kbd "C-'") 'laluxx/wrap-sexp)


(defun cycle-sexp ()
  "Cycle (), [], {} at point, independent of mode syntax."
  (interactive)
  (let* ((st (copy-syntax-table (syntax-table)))
         (map '(?\( ?\[  ?\[ ?\{  ?\{ ?\(  ?\) ?\]  ?\] ?\}  ?\} ?\)))
         (orig-pt (point))
         (parse-sexp-lookup-properties nil))
    (modify-syntax-entry ?\( "()" st) (modify-syntax-entry ?\) ")(" st)
    (modify-syntax-entry ?\[ "(]" st) (modify-syntax-entry ?\] ")[" st)
    (modify-syntax-entry ?\{ "(}" st) (modify-syntax-entry ?\} "){" st)
    (with-syntax-table st
      (let ((pos (cond ((memq (char-after) '(?\( ?\[ ?\{)) (point))
                       ((memq (char-before) '(?\) ?\] ?\}))
                        (ignore-errors (save-excursion (backward-list 1) (point))))
                       (t (ignore-errors (save-excursion (backward-up-list 1 t t) (point)))))))
        (unless pos (user-error "No pair found"))
        (let ((close-pos (ignore-errors (save-excursion (goto-char pos) (forward-list 1) (1- (point))))))
          (unless close-pos (user-error "Unbalanced pair"))
          (let ((new-open (plist-get map (char-after pos)))
                (new-close (plist-get map (char-after close-pos))))
            (when (and new-open new-close)
              (atomic-change-group
                (goto-char close-pos) (delete-char 1) (insert new-close)
                (goto-char pos) (delete-char 1) (insert new-open)
                (goto-char orig-pt)))))))))

(global-set-key (kbd "C-\"") 'cycle-sexp)


(defun laluxx/unwrap-sexp ()
  "Remove the function call at point, keeping its arguments.
If point is before '(', work on the next sexp.
If point is after ')', work on the previous sexp.
If point is inside a function call like (foo bar baz),
this removes 'foo' and the outer parens, leaving just the arguments."
  (interactive)
  (save-excursion
    ;; If we're right before an opening paren, move forward into it
    (when (looking-at "(")
      (forward-char))
    ;; If we're right after a closing paren, move backward into it
    (when (looking-back ")" 1)
      (backward-char))
    (let* ((start-pos (point))
           ;; Move to the beginning of the current list
           (_ (backward-up-list))
           (list-start (point))
           ;; Find the end of the list
           (_ (forward-sexp))
           (list-end (point))
           ;; Get the content inside the parens
           (content (buffer-substring-no-properties (1+ list-start) (1- list-end))))
      ;; Find where the function name ends (first space or paren)
      (string-match "^[^[:space:])]*[[:space:]]+" content)
      (let* ((func-and-space-end (match-end 0))
             (args (if func-and-space-end
                       (substring content func-and-space-end)
                     "")))
        ;; Delete the entire sexp
        (delete-region list-start list-end)
        ;; Insert just the arguments
        (insert args)
        ;; Try to position point sensibly
        (goto-char list-start)))))

(global-set-key (kbd "C-M-'") 'laluxx/unwrap-sexp)

(defun laluxx/kill-surrounding-sexp ()
  "Kill the surrounding sexp, keeping the inner one."
  (interactive)
  (condition-case nil
      (progn
        (backward-up-list 1 t t); escape strings, no error, generic syntax
        (kill-sexp))
    (error (message "Not inside a surrounding sexp"))))

(global-set-key (kbd "C-S-<backspace>") 'laluxx/kill-surrounding-sexp)



;;;; Scrolling

(setq mouse-wheel-scroll-amount '(2 ((shift) . 4))) ; Two lines at a time
(setq mouse-wheel-progressive-speed nil); don't accelerate scrolling


;;; Window Management

(use-package ewm
  :ensure t
  :config (global-ewm-mode))

(defvar laluxx/toggle-window-below--state nil
  "State remembered by `laluxx/toggle-window-below'.
A plist with :buffer and :height, or nil if nothing is hidden.")

(defun laluxx/toggle-window-below--bottom-p (window)
  "Non-nil if WINDOW is the bottommost window on its frame."
  (null (window-in-direction 'below window)))

(defun laluxx/toggle-window-below ()
  "Toggle the window below the selected one.
Hides it on the first call, remembering its buffer and height.
Works even if point is already in that window.
Restores it in place, and selects it, on the next call."
  (interactive)
  (if laluxx/toggle-window-below--state
      (let* ((state laluxx/toggle-window-below--state)
             (new-win (split-window-below)))
        (set-window-buffer new-win (plist-get state :buffer))
        (window-resize new-win
                        (- (plist-get state :height) (window-height new-win)))
        (set-window-point new-win (plist-get state :point))
        (select-window new-win)
        (setq laluxx/toggle-window-below--state nil))
    (if-let ((win (or (window-in-direction 'below)
                       (and (> (count-windows) 1)
                            (laluxx/toggle-window-below--bottom-p (selected-window))
                            (selected-window)))))
        (progn
          (setq laluxx/toggle-window-below--state
                (list :buffer (window-buffer win)
                      :height (window-height win)
                      :point (window-point win)))
          (delete-window win))
      (message "laluxx/toggle-window-below: no window below to hide"))))

(global-set-key (kbd "C-M-S-j") 'laluxx/toggle-window-below)


(defun laluxx/toggle-buffer (buffer-name open-func)
  "Toggle buffer with BUFFER-NAME.
If buffer doesn't exist, call OPEN-FUNC to create it.
If buffer exists but isn't current, switch to it.
If buffer is current, bury it."
  (interactive)
  (let ((buffer (get-buffer buffer-name)))
    (if buffer
        (if (equal (current-buffer) buffer)
            (bury-buffer)
          (switch-to-buffer buffer))
      (funcall open-func))))

(defun toggle-buffer-below (buffer-name open-function)
  "Toggle BUFFER-NAME in a split window below.
If BUFFER-NAME is current buffer - delete window.
If BUFFER-NAME exists but isn't focused - split below and switch to it.
If BUFFER-NAME doesn't exist - split below and call OPEN-FUNCTION."
  (let ((buffer (get-buffer buffer-name)))
    (cond
     ((equal (current-buffer) buffer)
      (delete-window))

     (buffer
      (split-window-below)
      (other-window 1)
      (switch-to-buffer buffer))

     (t
      (split-window-below)
      (other-window 1)
      (funcall open-function)))))

(defun toggle-buffer-right (buffer-name open-function)
  "Toggle BUFFER-NAME in a split window to the right.
If BUFFER-NAME is current buffer - delete window.
If BUFFER-NAME exists but isn't focused - split right and switch to it.
If BUFFER-NAME doesn't exist - split right and call OPEN-FUNCTION."
  (let ((buffer (get-buffer buffer-name)))
    (cond
     ((equal (current-buffer) buffer)
      (delete-window))

     (buffer
      (split-window-right)
      (other-window 1)
      (switch-to-buffer buffer))

     (t
      (split-window-right)
      (other-window 1)
      (funcall open-function)))))


;;; Nerd icons

(defun laluxx/add-or-update-alist (alist-var key value)
  "Add or update KEY with VALUE in ALIST-VAR.
If KEY exists, its value is updated to VALUE.
If KEY doesn't exist, a new entry is added.
Returns the updated value."
  (setf (alist-get key (symbol-value alist-var)) value))

(defun laluxx/dired-nerd-icon-for-path (path)
  "Return appropriate icon and face for dired PATH."
  (cond
   ((string-match-p "/Downloads/?$" path)
    '("nf-md-folder_download" . nerd-icons-blue))
   ((string-match-p "/Documents/?$" path)
    '("nf-md-folder_file" . nerd-icons-yellow))
   ((string-match-p "/Pictures/?$" path)
    '("nf-md-folder_image" . nerd-icons-purple))
   ((string-match-p "/Music/?$" path)
    '("nf-md-folder_music" . nerd-icons-green))
   ((string-match-p "/Videos/?$" path)
    '("nf-md-folder_play" . nerd-icons-red))
   ((string-match-p "/Desktop/?$" path)
    '("nf-md-desktop_classic" . nerd-icons-silver))
   (t
    '("nf-md-folder" . nerd-icons-yellow))))

(use-package nerd-icons
  :ensure t
  :config
  (global-set-key (kbd "C-x 8 n") 'nerd-icons-insert)


  (laluxx/add-or-update-alist 'nerd-icons-dir-icon-alist
                              "\\.git"
                              '(nerd-icons-codicon "nf-cod-github_alt" :face font-lock-comment-face :weight bold))

  (laluxx/add-or-update-alist 'nerd-icons-extension-icon-alist
                              "apl"
                              '(nerd-icons-devicon "nf-dev-apl" :face nerd-icons-green))


  (laluxx/add-or-update-alist 'nerd-icons-extension-icon-alist
                            "luau"
                            (cdr (assoc "lua" nerd-icons-extension-icon-alist)))

  (laluxx/add-or-update-alist 'nerd-icons-extension-icon-alist
                              "mon"
                              '(nerd-icons-faicon "nf-fa-modx" :face nerd-icons-blue))

  (laluxx/add-or-update-alist 'nerd-icons-extension-icon-alist
                              "ny"
                              '(nerd-icons-faicon "nf-fa-lemon" :face nerd-icons-yellow))

  (laluxx/add-or-update-alist 'nerd-icons-extension-icon-alist
                              "gyp"
                              '(nerd-icons-codicon "nf-cod-json" :face nerd-icons-yellow))

  (laluxx/add-or-update-alist 'nerd-icons-extension-icon-alist
                              "xhtml"
                              '(nerd-icons-devicon "nf-dev-html5" :face nerd-icons-orange))

  (laluxx/add-or-update-alist 'nerd-icons-extension-icon-alist
                              "typ"
                              '(nerd-icons-flicon "nf-linux-typst" :face nerd-icons-blue-alt))

  (laluxx/add-or-update-alist 'nerd-icons-extension-icon-alist
                              "ll"
                              '(nerd-icons-devicon "nf-dev-llvm" :face nerd-icons-blue))

  (laluxx/add-or-update-alist 'nerd-icons-extension-icon-alist
                              "glth"
                              '(nerd-icons-mdicon "nf-md-pentagram" :face nerd-icons-dred))

  (laluxx/add-or-update-alist 'nerd-icons-extension-icon-alist
                              "amor"
                              '(nerd-icons-mdicon "nf-md-bottle_tonic_skull" :face nerd-icons-green))

  (laluxx/add-or-update-alist 'nerd-icons-extension-icon-alist
                              "bc"
                              '(nerd-icons-mdicon "nf-md-hexadecimal" :face nerd-icons-dsilver))

  (laluxx/add-or-update-alist 'nerd-icons-extension-icon-alist
                              "janet"
                              '(nerd-icons-mdicon "nf-md-code_parentheses" :face nerd-icons-yellow))

  (laluxx/add-or-update-alist 'nerd-icons-extension-icon-alist
                              "mate"
                              '(nerd-icons-mdicon "nf-md-lambda" :face nerd-icons-red))

  (laluxx/add-or-update-alist 'nerd-icons-extension-icon-alist
                              "s"
                              '(nerd-icons-sucicon "nf-seti-asm" :face nerd-icons-silver))


  (laluxx/add-or-update-alist 'nerd-icons-extension-icon-alist
                              "diff"
                              '(nerd-icons-octicon "nf-oct-diff" :face nerd-icons-green))

  ;; By name
  (laluxx/add-or-update-alist 'nerd-icons-regexp-icon-alist
                              "^places$"
                              '(nerd-icons-faicon "nf-fa-arrow_pointer" :fg default))
  (laluxx/add-or-update-alist 'nerd-icons-regexp-icon-alist
                              "^recentf$"
                              '(nerd-icons-faicon "nf-fa-file_arrow_up" :fg default))
  (laluxx/add-or-update-alist 'nerd-icons-regexp-icon-alist
                              "^history$"
                              '(nerd-icons-mdicon "nf-md-progress_clock" :face nerd-icons-blue-alt))


  (laluxx/add-or-update-alist 'nerd-icons-extension-icon-alist
                              "imp"
                              '(nerd-icons-mdicon "nf-md-emoticon_devil" :face nerd-icons-purple))


  (laluxx/add-or-update-alist 'nerd-icons-extension-icon-alist
                              "odin"
                              '(nerd-icons-codicon "nf-cod-debug_restart_frame" :face nerd-icons-blue))

  (laluxx/add-or-update-alist 'nerd-icons-extension-icon-alist
                              "jade"
                              '(nerd-icons-pomicon "nf-pom-external_interruption" :face nerd-icons-yellow))

  (laluxx/add-or-update-alist 'nerd-icons-extension-icon-alist
                              "sxp"
                              '(nerd-icons-mdicon "nf-md-code_parentheses" :face nerd-icons-yellow))


  (laluxx/add-or-update-alist 'nerd-icons-mode-icon-alist
                              'erc-mode
                              '(nerd-icons-mdicon "nf-md-chat_processing"))

  (laluxx/add-or-update-alist 'nerd-icons-mode-icon-alist
                              'hexl-mode
                              '(nerd-icons-mdicon "nf-md-hexadecimal" :face nerd-icons))

  (laluxx/add-or-update-alist 'nerd-icons-mode-icon-alist
                              'objdump-mode
                              '(nerd-icons-faicon "nf-fae-hexagon" :face nerd-icons-red))

  (laluxx/add-or-update-alist 'nerd-icons-mode-icon-alist
                              'haskell-interactive-mode
                              '(nerd-icons-faicon "nf-fa-undo" :face nerd-icons-red))


  (defun project-main-language (dir)
    "Detect main language of project in DIR."
    (cond
     ;; Systems languages
     ((directory-files dir nil "\\.\\(c\\|h\\)$") 'c)
     ((directory-files dir nil "\\.\\(cpp\\|hpp\\)$") 'cpp)
     ((directory-files dir nil "\\.rs$") 'rust)
     ((file-exists-p (expand-file-name "go.mod" dir)) 'go)
     ((directory-files dir nil "\\.zig$") 'zig)
     ;; Lisps
     ((directory-files dir nil "\\.el$") 'elisp)
     ((directory-files dir nil "\\.clj$") 'clojure)
     ((directory-files dir nil "\\.rkt$") 'racket)
     ;; Functional
     ((directory-files dir nil "\\.mon$") 'monad)
     ((directory-files dir nil "\\.hs$") 'haskell)
     ((directory-files dir nil "\\.ml$") 'ocaml)
     ;; Scripting
     ((directory-files dir nil "\\.py$") 'python)
     ((directory-files dir nil "\\.rb$") 'ruby)
     ((directory-files dir nil "\\.lua$") 'lua)
     ((or (directory-files dir nil "\\.js$")
          (file-exists-p (expand-file-name "package.json" dir))) 'javascript)
     ((directory-files dir nil "\\.ts$") 'typescript)
     ;; JVM
     ((directory-files dir nil "\\.java$") 'java)
     ((directory-files dir nil "\\.scala$") 'scala)
     ((directory-files dir nil "\\.kt$") 'kotlin)
     ;; Others
     ((directory-files dir nil "\\.cr$") 'crystal)
     ((directory-files dir nil "\\.ex$") 'elixir)
     ((directory-files dir nil "\\.nim$") 'nim)
     (t 'default)))

  (defun get-language-face (lang)
    "Get face color based on project LANG."
    (pcase lang
      ;; Systems Languages
      ('c 'nerd-icons-blue)            ; C
      ('cpp 'nerd-icons-dblue)         ; C++
      ('rust 'nerd-icons-dred)         ; Rust
      ('go 'nerd-icons-lcyan)          ; Go
      ('zig 'nerd-icons-yellow)        ; Zig
      ('elisp 'nerd-icons-purple)      ; Emacs Lisp
      ('clojure 'nerd-icons-lgreen)    ; Clojure
      ('racket 'nerd-icons-red)        ; Racket
      ('monad 'nerd-icons-purple-alt)  ; Monad
      ('haskell 'nerd-icons-lpurple)   ; Haskell
      ('ocaml 'nerd-icons-dorange)     ; OCaml
      ('python 'nerd-icons-dgreen)     ; Python
      ('ruby 'nerd-icons-red)          ; Ruby
      ('lua 'nerd-icons-blue)          ; Lua
      ('javascript 'nerd-icons-yellow) ; JavaScript
      ('typescript 'nerd-icons-lblue)  ; TypeScript
      ('java 'nerd-icons-dmaroon)      ; Java
      ('scala 'nerd-icons-dred)        ; Scala
      ('kotlin 'nerd-icons-lpurple)    ; Kotlin
      ('crystal 'nerd-icons-silver)    ; Crystal
      ('elixir 'nerd-icons-dpurple)    ; Elixir
      ('nim 'nerd-icons-lyellow)       ; Nim
      (_ 'nerd-icons-orange)))         ; Default - Orange

  (defun git-directory-p (dir)
    "Check if DIR has a .git subdirectory."
    (file-exists-p (expand-file-name ".git" dir)))

  ;; (advice-add 'nerd-icons-icon-for-dir :around
  ;;             (lambda (orig-fn dir &rest args)
  ;;               (if (and dir (git-directory-p dir))
  ;;                   (apply #'nerd-icons-octicon "nf-oct-package"
  ;;                          :face (get-language-face (project-main-language dir))
  ;;                          args)
  ;;                 (apply orig-fn dir args))))

  (advice-add 'nerd-icons-icon-for-dir :around
              (lambda (orig-fn dir &rest args)
                (let* ((src-dir (expand-file-name "src" dir))
                       ;; Determine the best path to "probe" for the language
                       (probe-path (if (and dir (file-directory-p src-dir))
                                       src-dir
                                     dir)))
                  (if (and dir (git-directory-p dir))
                      (apply #'nerd-icons-octicon "nf-oct-package"
                             :face (get-language-face (project-main-language probe-path))
                             args)
                    (apply orig-fn dir args)))))


  ;; This is the icons that `doom-modeline' display for `dired-mode'
  ;; Let's update it live as we move arround the file system.
  ;; Add advice to nerd-icons-icon-for-mode for dired-mode.
  (advice-add 'nerd-icons-icon-for-mode
              :around
              (lambda (orig-fn mode &rest args)
                (if (eq mode 'dired-mode)
                    (let* ((path default-directory)
                           (icon-info (laluxx/dired-nerd-icon-for-path path)))
                      (apply #'nerd-icons-mdicon
                             (car icon-info)
                             :face (cdr icon-info)
                             args))
                  (apply orig-fn mode args))))

  (laluxx/add-or-update-alist 'nerd-icons-mode-icon-alist
                              'dired-mode
                              '(nerd-icons-mdicon "nf-md-folder" :face nerd-icons-yellow)); _->
  )

(defun insert-icons-from-alist (alist-symbol)
  "Insert all icons from ALIST-SYMBOL separated by spaces."
  (if (and (boundp alist-symbol)
           (consp (symbol-value alist-symbol)))
      (let ((icons (mapcar #'cdr (symbol-value alist-symbol))))
        (insert (mapconcat #'identity icons " "))
        (message "Inserted %d icons from %s" (length icons) alist-symbol))
    (error "Alist %s not available or empty" alist-symbol)))

(defun insert-all-codicons ()
  "Insert all codicons from nerd-icons/codicon-alist."
  (interactive)
  (insert-icons-from-alist 'nerd-icons/codicon-alist))

(defun insert-all-devicons ()
  "Insert all devicons from nerd-icons/devicon-alist."
  (interactive)
  (insert-icons-from-alist 'nerd-icons/devicon-alist))

(defun insert-all-faicons ()
  "Insert all Font Awesome icons from nerd-icons/faicon-alist."
  (interactive)
  (insert-icons-from-alist 'nerd-icons/faicon-alist))

(defun insert-all-flicons ()
  "Insert all Font Linux icons from nerd-icons/flicon-alist."
  (interactive)
  (insert-icons-from-alist 'nerd-icons/flicon-alist))

(defun insert-all-ipsicons ()
  "Insert all IEC Power Symbols from nerd-icons/ipsicon-alist."
  (interactive)
  (insert-icons-from-alist 'nerd-icons/ipsicon-alist))

(defun insert-all-mdicons ()
  "Insert all Material Design icons from nerd-icons/mdicon-alist."
  (interactive)
  (insert-icons-from-alist 'nerd-icons/mdicon-alist))

(defun insert-all-octicons ()
  "Insert all GitHub Octicons from nerd-icons/octicon-alist."
  (interactive)
  (insert-icons-from-alist 'nerd-icons/octicon-alist))

(defun insert-all-pomicons ()
  "Insert all Pomodoro icons from nerd-icons/pomicon-alist."
  (interactive)
  (insert-icons-from-alist 'nerd-icons/pomicon-alist))

(defun insert-all-powerline-icons ()
  "Insert all Powerline icons from nerd-icons/powerline-alist."
  (interactive)
  (insert-icons-from-alist 'nerd-icons/powerline-alist))

(defun insert-all-sucicons ()
  "Insert all custom icons from nerd-icons/sucicon-alist."
  (interactive)
  (insert-icons-from-alist 'nerd-icons/sucicon-alist))

(defun insert-all-weather-icons ()
  "Insert all weather icons from nerd-icons/wicon-alist."
  (interactive)
  (insert-icons-from-alist 'nerd-icons/wicon-alist))


;;; Dired
;; Dired --stfu
(setq dired-clean-confirm-killing-deleted-buffers nil)
(setq dired-recursive-deletes 'always)
(setq dired-recursive-copies 'always)
(setq delete-by-moving-to-trash t)
(setq dired-no-confirm t)
(setq dired-mark-confirm nil)

                                        ;  Advice the actual deletion mechanism
(advice-add 'dired-internal-do-deletions :around
            (lambda (orig-fun &rest args)
              (cl-letf (((symbol-function 'yes-or-no-p) #'always)
                        ((symbol-function 'y-or-n-p) #'always))
                (apply orig-fun args))))


(with-eval-after-load 'dired-x
  (setq dired-omit-files
        (concat dired-omit-files "\\|\\.d\\'")))


;; TODO FIXME
;; (defun my/dired-disable-omit-in-obj ()
;;   "Disable `dired-omit-mode' in any directory under one literally named \"obj\"."
;;   (when (or member "lichii" (split-string default-directory "/" t) (member "obj" (split-string default-directory "/" t)))
;;     (dired-omit-mode -1)))

;; (add-hook 'dired-mode-hook #'my/dired-disable-omit-in-obj 90)


(defun laluxx/dired-mode-setup ()
  "Custom keybindings and settings for `dired-modexor`."
  ;; (define-key dired-mode-map (kbd "TAB") 'dired-subtree-toggle)
  ;; (define-key dired-mode-map (kbd "TAB") 'laluxx/dired-smart-tab)
  (define-key dired-mode-map (kbd "C-j") 'laluxx/dired-mark-wim)
  (define-key dired-mode-map (kbd "r") 'laluxx/dired-run-file-at-point)
  ;; (define-key dired-mode-map (kbd "D") 'laluxx/dired-delete-by-extensions)
  (define-key dired-mode-map (kbd "D") #'laluxx/dired-delete-by-extensions)
  (define-key dired-mode-map (kbd "a") 'embark-act)
  (define-key dired-mode-map (kbd "P") 'laluxx/dired-apply-patch-at-point)
  (define-key dired-mode-map (kbd "f") 'dired-show-file-type)
  (define-key dired-mode-map (kbd "b") 'dired-up-directory)
  (define-key dired-mode-map (kbd "k") 'dired-previous-line)
  (define-key dired-mode-map (kbd "h") 'dired-up-directory)
  (define-key dired-mode-map (kbd "j") 'dired-next-line)
  (define-key dired-mode-map (kbd "l") 'dired-find-file)
  (define-key dired-mode-map (kbd "i") 'wdired-change-to-wdired-mode)
  (define-key dired-mode-map (kbd "s") 'dired-do-isearch)
  (define-key dired-mode-map (kbd "C-o") 'dired-maybe-insert-subdir)
  (define-key dired-mode-map (kbd "M-n") 'laluxx/dired-next-heading)
  (define-key dired-mode-map (kbd "M-p") 'laluxx/dired-previous-heading)
  (define-key dired-mode-map (kbd "C-S-o") 'laluxx/dired-duplicate-line)
  (define-key dired-mode-map (kbd "C-c C-n") 'dired-next-dirline)
  (define-key dired-mode-map (kbd "C-c C-p") 'dired-prev-dirline)
  (define-key dired-mode-map (kbd "C-c C-c") 'laluxx/dired-svg-to-png)
  (define-key dired-mode-map (kbd "C-c m") 'laluxx/dired-move-marks-inside-here)
  (define-key dired-mode-map (kbd "e") 'dired-do-compress)
  (define-key dired-mode-map (kbd "C-c k") 'laluxx/dired-delete-and-shift)
  (define-key dired-mode-map (kbd "M-^") 'laluxx/dired-move-to-parent-directory)

  (auto-revert-mode 1)
  (dired-omit-mode)
  )

(add-hook 'dired-mode-hook 'laluxx/dired-mode-setup)


(defvar laluxx/dired-delete-by-extensions-no-confirm t
  "If non-nil, `laluxx/dired-delete-by-extensions' deletes without asking for confirmation.")

(defun laluxx/dired-delete-by-extensions (extensions)
  "Prompt for a space-separated list of file extensions and delete
all files with those extensions.  If point is on a directory, delete
recursively inside it; otherwise delete only in the current dired
directory."
  (interactive "sExtensions to delete (space-separated, no dots): ")
  (let* ((ext-list (split-string extensions))
         (at-point (dired-get-filename nil t))
         (recursive (and at-point (file-directory-p at-point)))
         (dir (if recursive at-point (dired-current-directory)))
         (files (cl-remove-if-not
                 (lambda (f)
                   (member (file-name-extension f) ext-list))
                 (if recursive
                     (directory-files-recursively dir ".*" nil)
                   (directory-files dir t)))))
    (if (null files)
        (message "No files matched extensions: %s" extensions)
      (if (or laluxx/dired-delete-by-extensions-no-confirm
              (yes-or-no-p (format "Delete %d file(s)%s [%s]? "
                                    (length files)
                                    (if recursive
                                        (format " recursively in %s"
                                                (file-name-nondirectory (directory-file-name dir)))
                                      "")
                                    (mapconcat #'file-name-nondirectory files ", "))))
          (progn
            (dolist (f files)
              (delete-file f))
            (revert-buffer)
            (message "Deleted %d file(s)." (length files)))
        (message "Aborted.")))))



(defun laluxx/dired-delete-by-extensions-recursive (extensions)
  "Prompt for a space-separated list of file extensions and recursively
delete all files with those extensions inside the directory at point."
  (interactive "sExtensions to delete recursively (space-separated, no dots): ")
  (let* ((ext-list (split-string extensions))
         (dir (dired-get-filename nil t)))
    (unless (and dir (file-directory-p dir))
      (user-error "No directory at point"))
    (let ((files (cl-remove-if-not
                  (lambda (f)
                    (member (file-name-extension f) ext-list))
                  (directory-files-recursively dir ".*" nil))))
      (if (null files)
          (message "No files matched extensions: %s" extensions)
        (if (or laluxx/dired-delete-by-extensions-no-confirm
                (yes-or-no-p (format "Delete %d file(s) recursively in %s [%s]? "
                                      (length files)
                                      (file-name-nondirectory (directory-file-name dir))
                                      (mapconcat #'file-name-nondirectory files ", "))))
            (progn
              (dolist (f files)
                (delete-file f))
              (revert-buffer)
              (message "Deleted %d file(s)." (length files)))
          (message "Aborted."))))))

(defun laluxx/dired-run-file-at-point ()
  "Run the file at point in Dired using its shebang line, via `compile'."
  (interactive)
  (let* ((file (dired-get-file-for-visit))
         (default-directory (file-name-directory file))
         (cmd (laluxx/dired--build-run-command file))
         (compilation-buffer-name-function
          (lambda (_mode) (format "*run: %s*" (file-name-nondirectory file)))))
    (compile cmd)))

(defun laluxx/dired--ensure-linux-secret-service ()
  "Activate the Linux Secret Service before launching an AppImage.
A locked keyring may still need to be unlocked interactively."
  (when (eq system-type 'gnu/linux)
    (require 'dbus)
    (condition-case err
        (dbus-call-method :session
                          "org.freedesktop.DBus"
                          "/org/freedesktop/DBus"
                          "org.freedesktop.DBus"
                          "StartServiceByName"
                          "org.freedesktop.secrets"
                          0)
      (error
       (user-error "Could not activate Secret Service; install/start and unlock a desktop keyring: %s"
                   (error-message-string err))))))

(defun laluxx/dired--build-run-command (file)
  "Build the shell command used to run FILE.

For a file named `Makefile', prompt for optional make arguments.
An empty input runs `make'; for example, entering `test' runs
`make test'.

For other files, execute FILE directly when executable.  For an
AppImage, add execute permission when needed.  Otherwise use the
interpreter specified by its shebang."
  (cond
   ((string= (file-name-nondirectory file) "Makefile")
    (let ((args (string-trim
                 (read-string "make arguments: "))))
      (if (string-empty-p args)
          "make"
        (format "make %s" args))))

   ((equal (downcase (or (file-name-extension file) "")) "appimage")
    (laluxx/dired--ensure-linux-secret-service)
    (unless (file-executable-p file)
      (let ((mode (file-modes file)))
        (set-file-modes file
                        (logior mode (ash (logand mode #o444) -2)))))
    (shell-quote-argument (expand-file-name file)))

   ((file-executable-p file)
    (shell-quote-argument (expand-file-name file)))

   (t
    (let ((interp (laluxx/dired--shebang-interpreter file)))
      (if interp
          (format "%s %s"
                  interp
                  (shell-quote-argument (expand-file-name file)))
        (user-error "%s has no shebang and isn't executable" file))))))

(defun laluxx/dired--shebang-interpreter (file)
  "Return the interpreter named on FILE's #! line, or nil."
  (with-temp-buffer
    (insert-file-contents file nil 0 512)
    (goto-char (point-min))
    (when (looking-at "#!\\s-*\\(\\S-+\\)\\s-*\\(.*\\)$")
      (let ((interp (match-string 1))
            (arg (match-string 2)))
        (if (string-match "env\\'" interp)
            (string-trim arg)
          (file-name-nondirectory interp))))))






(defun laluxx/dired-move-marks-inside-here ()
  "Move all marked files in Dired to the directory at point."
  (interactive)
  (let* ((marks (dired-get-marked-files))
         (dir (dired-get-filename))
         (target (file-name-as-directory dir)))
    (if (not (file-directory-p dir))
        (error "Target is not a directory")
      (dolist (marked marks)
        (let ((new-name (expand-file-name
                         (file-name-nondirectory marked)
                         target)))
          (dired-rename-file marked new-name nil)))
      ;; Revert the buffer to show the new state
      (revert-buffer))))


;; TODO IMPORTANT
;;  -rw-r--r-- 1 l l   13 Jan 13 01:51 00-use.ny
;;  -rw-r--r-- 1 l l  432 Jan 13 01:51 01-comments.ny
;;  -rw-r--r-- 1 l l   14 Jan 13 01:51 02-define.ny
;;  -rw-r--r-- 1 l l   23 Jan 13 01:51 03-define-kebab.ny
;;  -rw-r--r-- 1 l l   31 Jan 13 01:51 04-fn.ny
;;  -rw-r--r-- 1 l l   42 Jan 13 01:51 05-fn-kebab.ny
;;  -rw-r--r-- 1 l l   44 Jan 13 18:32 06-fn-convertion.ny
;;  -rw-r--r-- 1 l l   36 Jan 13 01:51 07-|.ny
;;  -rw-r--r-- 1 l l   36 Jan 13 01:51 07-stmt.ny                | All these
;;  -rw-r--r-- 1 l l   35 Jan 13 17:07 08-literals.ny            | file names must
;;  -rw-r--r-- 1 l l   43 Jan 13 17:07 09-string-escapes.ny      | be incremented
;;  -rw-r--r-- 1 l l   65 Jan 13 17:08 10-multiline-strings.ny   v      by 1
;;       |
;;       v


(defun laluxx/dired-duplicate-line ()
  "Duplicate file/directory with smart numbering in ordered lists.
If current file has a number prefix (e.g., '05-'), creates new file with next
number and shifts all subsequent numbered files up by one."
  (interactive)
  (let* ((current-file (dired-get-filename))
         (current-name (file-name-nondirectory current-file))
         (current-dir (file-name-directory current-file))
         (number-pattern "^\\([0-9]+\\)-")
         new-name new-number extension)

    ;; Check if current file has number prefix
    (if (string-match number-pattern current-name)
        (let* ((current-num-str (match-string 1 current-name))
               (current-num (string-to-number current-num-str))
               (new-num (1+ current-num))
               (num-width (length current-num-str))
               (files-to-shift '()))

          ;; Get extension from current file
          (setq extension (file-name-extension current-file t))

          ;; Collect all files that need shifting (numbers >= new-num)
          (save-excursion
            (goto-char (point-min))
            (while (not (eobp))
              (when-let ((file (ignore-errors (dired-get-filename)))
                         (fname (file-name-nondirectory file)))
                (when (string-match number-pattern fname)
                  (let ((file-num (string-to-number (match-string 1 fname))))
                    (when (>= file-num new-num)
                      (push (cons file file-num) files-to-shift)))))
              (forward-line 1)))

          ;; Sort files by number (descending) to avoid conflicts
          (setq files-to-shift (sort files-to-shift
                                     (lambda (a b) (> (cdr a) (cdr b)))))

          ;; Shift files
          (dolist (file-info files-to-shift)
            (let* ((old-file (car file-info))
                   (old-name (file-name-nondirectory old-file))
                   (old-num-str (progn
                                  (string-match number-pattern old-name)
                                  (match-string 1 old-name)))
                   (old-num (cdr file-info))
                   (shifted-num (1+ old-num))
                   (shifted-num-str (format (format "%%0%dd" num-width) shifted-num))
                   (shifted-name (replace-regexp-in-string
                                  number-pattern
                                  (concat shifted-num-str "-")
                                  old-name
                                  t t))
                   (shifted-path (expand-file-name shifted-name current-dir)))
              (rename-file old-file shifted-path t)))

          ;; Create new file/directory with next number and extension
          (setq new-number (format (format "%%0%dd-" num-width) new-num))
          (setq new-name (expand-file-name
                         (concat new-number (or extension ""))
                         current-dir)))

      ;; Fallback for non-numbered files
      (setq new-name (if (file-directory-p current-file)
                         (concat current-file "-new")
                       (concat (file-name-sans-extension current-file)
                               "-new"
                               (or (file-name-extension current-file t) "")))))

    ;; Create the new entry
    (if (file-directory-p current-file)
        (make-directory new-name)
      (write-region "" nil new-name))

    ;; Refresh and position for rename
    (revert-buffer)
    (dired-goto-file new-name)
    (wdired-change-to-wdired-mode)
    (dired-move-to-filename)
    ;; Position after number prefix, before extension
    (when new-number
      (search-forward new-number nil t))
    (when (and extension (not (string-empty-p extension)))
      (let ((ext-pos (search-forward extension (line-end-position) t)))
        (when ext-pos
          (goto-char (- ext-pos (length extension))))))))

(defun laluxx/dired-delete-and-shift ()
  "Delete file/directory and shift subsequent numbered files down by one.
If current file has a number prefix (e.g., '05-'), deletes it and decrements
all files with higher numbers."
  (interactive)
  (let* ((current-file (dired-get-filename))
         (current-name (file-name-nondirectory current-file))
         (current-dir (file-name-directory current-file))
         (number-pattern "^\\([0-9]+\\)-"))

    ;; Check if current file has number prefix
    (if (string-match number-pattern current-name)
        (let* ((current-num-str (match-string 1 current-name))
               (current-num (string-to-number current-num-str))
               (num-width (length current-num-str))
               (files-to-shift '()))

          ;; Collect all files that need shifting (numbers > current-num)
          (save-excursion
            (goto-char (point-min))
            (while (not (eobp))
              (when-let ((file (ignore-errors (dired-get-filename)))
                         (fname (file-name-nondirectory file)))
                (when (string-match number-pattern fname)
                  (let ((file-num (string-to-number (match-string 1 fname))))
                    (when (> file-num current-num)
                      (push (cons file file-num) files-to-shift)))))
              (forward-line 1)))

          ;; Delete the current file/directory
          (if (file-directory-p current-file)
              (delete-directory current-file t)
            (delete-file current-file))

          ;; Sort files by number (ascending) to avoid conflicts
          (setq files-to-shift (sort files-to-shift
                                     (lambda (a b) (< (cdr a) (cdr b)))))

          ;; Shift files down
          (dolist (file-info files-to-shift)
            (let* ((old-file (car file-info))
                   (old-name (file-name-nondirectory old-file))
                   (old-num (cdr file-info))
                   (shifted-num (1- old-num))
                   (shifted-num-str (format (format "%%0%dd" num-width) shifted-num))
                   (shifted-name (replace-regexp-in-string
                                  number-pattern
                                  (concat shifted-num-str "-")
                                  old-name
                                  t t))
                   (shifted-path (expand-file-name shifted-name current-dir)))
              (rename-file old-file shifted-path t)))

          ;; Refresh buffer
          (revert-buffer))

      ;; Fallback for non-numbered files - just delete normally
      (dired-do-delete))))


(defun laluxx/dired-move-to-parent-directory ()
  "Move file at point to parent directory."
  (interactive)
  (let* ((file (dired-get-filename))
         (parent (file-name-directory (directory-file-name (file-name-directory file))))
         (new-name (concat parent (file-name-nondirectory file))))
    (rename-file file new-name)
    (revert-buffer)))

(defun laluxx/toggle-dired ()
  "Toggle Dired window intelligently.
   - If in Dired with multiple windows: close the Dired window
   - If not in Dired with multiple windows: select Dired window
   - If in Dired with single window: kill the buffer
   - If not in Dired: open Dired in another window"
  (interactive)
  (cond
   ((eq major-mode 'dired-mode)
    (if (one-window-p)
        (kill-this-buffer)
      (delete-window)))
   (t
    (dired-jump-other-window))))

(global-set-key (kbd "C-x C-l") 'laluxx/toggle-dired)
(global-set-key (kbd "C-x C-d") 'laluxx/toggle-dired)


;;;; diredfl

(use-package diredfl
  :ensure t
  :config (diredfl-global-mode))


;;;; nerd icons dired

(use-package nerd-icons-dired
  :ensure t
  ;; :diminish
  ;; :custom-face
  ;; (nerd-icons-dired-dir-face ((t (:inherit nerd-icons-dsilver :foreground unspecified))))
  :hook (dired-mode . nerd-icons-dired-mode))


;;;; Wdired
(use-package wdired
  :config
  (define-key wdired-mode-map (kbd "RET") 'wdired-finish-edit)
  (define-key wdired-mode-map (kbd "C-g") 'wdired-finish-edit))


;;;; Two step

(use-package dired-two-step
  :load-path "~/.config/emacs/lisp/dired-two-step"
  :hook (dired-mode . dired-two-step-mode))


;;; Completion
(setq completion-auto-select nil
      completion-show-help nil
      enable-recursive-minibuffers t
      tab-always-indent 'complete)

;; NOTE Cool alternative to `vertico'
;; (define-key minibuffer-mode-map (kbd "C-p") #'minibuffer-previous-completion)
;; (define-key minibuffer-mode-map (kbd "C-n") #'minibuffer-next-completion)

(defvar laluxx/completing-read-excluded-commands
  '(consult-dark-themes consult-light-themes consult-ugly-theme consult-line load-theme consult-theme toggle-input-method imenu)
  "List of commands where completing-read should not use default value automatically.")

(defvar laluxx/auto-default-rules
  '((describe-face . (lambda (def) (not (member (format "%s" (if (listp def) (car def) def)) '("default" "nil")))))
    (describe-variable . (lambda (def) t)) ; Always auto-select for variables
    (describe-function . (lambda (def) t))) ; Always auto-select for functions
  "Alist of (COMMAND . PREDICATE) determining when to auto-select the default.
The PREDICATE receives the 'def' value as an argument and should return non-nil to auto-select.")

(defun laluxx/completing-read-auto-default (orig-fun prompt collection &optional predicate require-match initial-input hist def inherit-input-method)
  "Advice for `completing-read' to instantly use default value based on `laluxx/auto-default-rules'."
  (let* ((rule (assoc this-command laluxx/auto-default-rules))
         (rule-predicate (cdr rule))
         (should-auto-select
          (and def
               (null initial-input)
               rule ; Only trigger if the command is explicitly in our rules list
               (funcall rule-predicate def))))
    (if should-auto-select
        (if (listp def) (car def) def)
      (funcall orig-fun prompt collection predicate require-match initial-input hist def inherit-input-method))))

(advice-add 'completing-read :around #'laluxx/completing-read-auto-default)


;;;; Corfu

;; TODO If i manually type a possible completion corfu should disappear automatically
;; even if i don't write it completely, maybe i just changed something at the beginning
;; but it result in a match.

(use-package corfu
  :custom
  (completion-highlight-region-function nil)
  (corfu-cycle t)                ;; Enable cycling for `corfu-next/previous'
  (corfu-auto t)                 ;; Enable auto completion
  ;; (corfu-separator ?\s)          ;; Orderless field separator
  ;; (corfu-quit-at-boundary nil)   ;; Never quit at completion boundary
  ;; (corfu-quit-no-match nil)      ;; Never quit, even if there is no match
  ;; (corfu-preview-current nil)    ;; Disable current candidate preview
  ;; (corfu-preselect 'prompt)      ;; Preselect the prompt
  ;; (corfu-on-exact-match nil)     ;; Configure handling of exact matches
  (corfu-scroll-margin 5)        ;; Use scroll margin
  (corfu-bar-width 0.3)

  :ensure t
  :init
  (corfu-history-mode)
  (global-corfu-mode))

(defun corfu-enable-in-minibuffer ()
  "Enable Corfu in the minibuffer."
  (when (local-variable-p 'completion-at-point-functions)
    ;; (setq-local corfu-auto nil) ;; Enable/disable auto completion
    (setq-local corfu-echo-delay nil ;; Disable automatic echo and popup
                corfu-popupinfo-delay nil)
    (corfu-mode 1)))

(add-hook 'minibuffer-setup-hook #'corfu-enable-in-minibuffer)

;; TODO Make this a function so its easy to activate on modes i want
;; (setq-local corfu-auto        t
;;             corfu-auto-delay  0 ;; TOO SMALL - NOT RECOMMENDED
;;             corfu-auto-prefix 1 ;; TOO SMALL - NOT RECOMMENDED
;;             completion-styles '(basic))


(use-package nerd-icons-corfu
  :ensure t
  :config

  ;; OPTIONALLY:
  (setq nerd-icons-corfu-mapping
        '((array :style "cod" :icon "symbol_array" :face font-lock-type-face)
          (boolean :style "cod" :icon "symbol_boolean" :face font-lock-builtin-face)
          (class :style "cod" :icon "symbol_class" :face font-lock-type-face)
          (color :style "cod" :icon "symbol_color" :face success)
          (command :style "cod" :icon "terminal" :face default)
          (constant :style "cod" :icon "symbol_constant" :face font-lock-constant-face)
          (constructor :style "cod" :icon "triangle_right" :face font-lock-function-name-face)
          (enummember :style "cod" :icon "symbol_enum_member" :face font-lock-builtin-face)
          (enum-member :style "cod" :icon "symbol_enum_member" :face font-lock-builtin-face)
          (enum :style "cod" :icon "symbol_enum" :face font-lock-builtin-face)
          (event :style "cod" :icon "symbol_event" :face font-lock-warning-face)
          (field :style "cod" :icon "symbol_field" :face font-lock-variable-name-face)
          (file :style "cod" :icon "symbol_file" :face font-lock-string-face)
          (folder :style "cod" :icon "folder" :face font-lock-doc-face)
          (interface :style "cod" :icon "symbol_interface" :face font-lock-type-face)
          (keyword :style "cod" :icon "symbol_keyword" :face font-lock-keyword-face)
          (macro :style "cod" :icon "symbol_misc" :face font-lock-keyword-face)
          (magic :style "cod" :icon "wand" :face font-lock-builtin-face)
          (method :style "cod" :icon "symbol_method" :face success)
          (function :style "cod" :icon "symbol_method" :face font-lock-function-name-face :background "#FFFFFF")
          (module :style "cod" :icon "file_submodule" :face font-lock-preprocessor-face)
          (numeric :style "cod" :icon "symbol_numeric" :face font-lock-builtin-face)
          (operator :style "cod" :icon "symbol_operator" :face font-lock-comment-delimiter-face)
          (param :style "cod" :icon "symbol_parameter" :face default)
          (property :style "cod" :icon "symbol_property" :face font-lock-variable-name-face)
          (reference :style "cod" :icon "references" :face font-lock-variable-name-face)
          (snippet :style "cod" :icon "symbol_snippet" :face font-lock-string-face)
          (string :style "cod" :icon "symbol_string" :face font-lock-string-face)
          (struct :style "cod" :icon "symbol_structure" :face font-lock-variable-name-face)
          (text :style "cod" :icon "text_size" :face font-lock-doc-face)
          (typeparameter :style "cod" :icon "list_unordered" :face font-lock-type-face)
          (type-parameter :style "cod" :icon "list_unordered" :face font-lock-type-face)
          (unit :style "cod" :icon "symbol_ruler" :face font-lock-constant-face)
          (value :style "cod" :icon "symbol_field" :face font-lock-builtin-face)
          (variable :style "cod" :icon "symbol_variable" :face font-lock-variable-name-face)
          (t :style "cod" :icon "code" :face font-lock-warning-face)))

  ;; Remember to add an entry for `t', the library uses that as default.
  ;; The Custom interface is also supported for tuning the variable above.

  (add-to-list 'corfu-margin-formatters #'nerd-icons-corfu-formatter)
  )


;;;; Vertico

(use-package vertico
  :ensure t
  :config
  (setq vertico-count 20)
  (vertico-mode)
  (vertico-multiform-mode))

(defun laluxx/backward-kill-word-and-dot ()
  "Kill word backward, and also remove trailing dot if present."
  (interactive)
  (backward-kill-word 1)
  (when (and (> (point) (point-min))
             (eq (char-before) ?.))
    (delete-char -1)))

(define-key vertico-map (kbd "C-<backspace>") #'laluxx/backward-kill-word-and-dot)


;;;; Consult

(use-package consult
  :ensure t
  :bind (("C-x b"   . #'consult-buffer)
         ("M-s l"   . #'consult-line)
         ("M-s M-s" . #'consult-line)))

(defun laluxx/global-search ()
  "Search text throughout HOME, including hidden files, with Consult."
  (interactive)
  (require 'consult)
  (let ((consult-ripgrep-args
         (concat consult-ripgrep-args
                 " --hidden --glob '!**/.git/**'"
                 " --glob '!**/.cache/**' --glob '!**/node_modules/**'")))
    (consult-ripgrep (expand-file-name "~/"))))

(defun laluxx/global-file-search ()
  "Search file names throughout HOME, including hidden files, with Consult."
  (interactive)
  (require 'consult)
  (let ((consult-fd-args
         "fd --hidden --color=never --type f --exclude .git --exclude .cache --exclude node_modules"))
    (consult-fd (expand-file-name "~/"))))

(setq isearch-lazy-count t)

;;;; Isearch

;; (defun laluxx/isearch-with-region ()
;;   "If a region is active, yank it into the isearch string."
;;   (when (use-region-p)
;;     (let ((region-str (buffer-substring-no-properties (region-beginning) (region-end))))
;;       (deactivate-mark)
;;       (isearch-yank-string region-str))))

;; (add-hook 'isearch-mode-hook #'laluxx/isearch-with-region)

;;;; Orderless

(use-package orderless
  :ensure t
  :init
  ;; Configure a custom style dispatcher (see the Consult wiki)
  ;; (setq orderless-style-dispatchers '(+orderless-consult-dispatch orderless-affix-dispatch)
  ;;       orderless-component-separator #'orderless-escapable-split-on-space)
  (setq completion-styles '(orderless basic)
        completion-category-defaults nil
        completion-category-overrides '((file (styles partial-completion)))))


;;;; Marginalia

(use-package marginalia
  :ensure t
  :config
  (marginalia-mode 1))


;;;; Which Key

(use-package which-key
  :ensure t
  :config (setq which-key-show-early-on-C-h nil)
  :init (which-key-mode))


;;;; Embark

(use-package embark
  :ensure t
  :bind
  (:map minibuffer-local-map
   ("C-c C-c" . embark-collect)
   ("C-c C-e" . embark-export))
  )


;;; Help

(use-package olivetti
  :ensure t
  :bind (("C-<" . olivetti-expand)
         ("C->" . olivetti-shrink)))

(use-package helpful
  :ensure t
  :init
  (global-set-key (kbd "C-h f") #'helpful-callable)
  (global-set-key (kbd "C-h v") #'helpful-variable)
  (global-set-key (kbd "C-h k") #'helpful-key)
  (global-set-key (kbd "C-h x") #'helpful-command)
  :config
  (define-key helpful-mode-map (kbd "n") #'laluxx/next-helpful-heading)
  (define-key helpful-mode-map (kbd "p") #'laluxx/previous-helpful-heading)
  :hook (helpful-mode . laluxx/helpful-setup))

(defun laluxx/helpful-setup ()
  "Enable Olivetti mode and set the preferred width."
  (olivetti-mode 1)
  (olivetti-set-width 72)); 84

(defun laluxx/navigate-helpful-heading (direction)
  "Move point to the next or previous text with helpful-heading face.
DIRECTION can be 'next or 'previous. If no heading is found, keep point
at current position and show message."
  (interactive)
  (let ((orig-point (point))
        (found nil)
        (search-fn (if (eq direction 'next)
                       #'next-single-property-change
                     #'previous-single-property-change))
        (limit (if (eq direction 'next)
                   (point-max)
                 (point-min))))

    ;; Search for heading
    (while (and (not found)
                (if (eq direction 'next)
                    (not (eobp))
                  (not (bobp))))
      (goto-char (funcall search-fn (point) 'face nil limit))
      (when (eq (get-text-property (point) 'face) 'helpful-heading)
        (setq found t)
        ;; For previous direction, go to beginning of line
        (when (eq direction 'previous)
          (beginning-of-line))))

    ;; If no heading found, restore position and notify user
    (unless found
      (goto-char orig-point)

      (message "No more helpful headings %s"
               (if (eq direction 'next) "after this point" "before this point"))
      )))

(defun laluxx/next-helpful-heading ()
  "Move to next helpful heading."
  (interactive)
  (laluxx/navigate-helpful-heading 'next)
  (recenter))

(defun laluxx/previous-helpful-heading ()
  "Move to previous helpful heading."
  (interactive)
  (laluxx/navigate-helpful-heading 'previous)
  (recenter))


;;; Info
(setq Info-use-header-line nil)

(with-eval-after-load 'info
  (define-key Info-mode-map (kbd "n") 'Info-forward-node)
  (define-key Info-mode-map (kbd "p") 'Info-backward-node)
  (define-key Info-mode-map (kbd "]") 'Info-next)
  (define-key Info-mode-map (kbd "[") 'Info-prev))

(defun laluxx/info-mode-setup ()
  "Set up my preferences for Info mode."
  (olivetti-mode 1)
  (olivetti-set-width 72)
  (text-scale-set 1))

(add-hook 'Info-mode-hook 'laluxx/info-mode-setup)


;;; Ediff

(use-package ediff
  :ensure nil
  :config
  ;; Ediff is virtually unusable without those.  Especially on tiling
  ;; window managers.  But even on a regular desktop enviroment it is
  ;; confusing and cumbersome to have the control panel in another frame.
  (setq ediff-split-window-function 'split-window-horizontally)
  (setq ediff-window-setup-function 'ediff-setup-windows-plain))


;;; Dictionary

(use-package define-word
  :ensure t
  :bind ("C-h C-w" . define-word)
  :config
  (put 'define-word 'interactive-form
       '(interactive
         (list (or (current-word t)
                   (read-string "Word: "))
               nil
               current-prefix-arg))))


;;;; Ispell

(setq ispell-dictionary "american")
(setq ispell-alternate-dictionary "/usr/share/dict/words")

(defun laluxx/ispell-forward ()
  "Check spelling of current word and move to next word.
If point is in the middle of a word, move to beginning before spell checking."
  (interactive)
  (unless (looking-at "\\>")  ; if not at end of word
    (forward-word))           ; move to next word beginning
  (ispell-word)
  (forward-word))

(global-set-key (kbd "M-$") 'laluxx/ispell-forward)


;;; Proced

(setq proced-enable-color-flag t)


;;; Erc
(require 'erc-sasl)
(setq erc-sasl-user "Codeko"
      erc-sasl-password "sburomago")



;;; Magit

(use-package magit
  :ensure t
  :config (setq magit-format-file-function #'magit-format-file-nerd-icons))


;;; Elfeed

(use-package elfeed
  :ensure t
  :bind ("C-x e" . elfeed)
  :config
  (setq elfeed-feeds
        '("https://protesilaos.com/master.xml"
          "http://nullprogram.com/feed/"
          "https://planet.emacslife.com/atom.xml")))

(defun laluxx/elfeed-show-hook ()
  (olivetti-mode 1)
  (olivetti-set-width 116)
  (text-scale-set 1))

(add-hook 'elfeed-show-mode-hook 'laluxx/elfeed-show-hook)



;;; Whitespace mode

;; Only show tabs and trailing
;; (setq whitespace-style '(face tabs trailing tab-mark))
;; (add-hook 'prog-mode-hook #'whitespace-mode)

;; (defun laluxx/cleanup-on-save ()
;;   (when (derived-mode-p 'prog-mode)
;;     (whitespace-cleanup)))

;; (add-hook 'before-save-hook #'laluxx/cleanup-on-save)



;;; Eglot

;; (add-hook 'c-mode-hook 'eglot-ensure)
;; (add-hook 'c++-mode-hook 'eglot-ensure)

(add-hook 'eglot-managed-mode-hook
          (lambda ()
            (eglot-inlay-hints-mode -1)
            (eglot-semantic-tokens-mode -1)))

;; Disable logging completely (for performance)
(setq eglot-events-buffer-config '(:size 0 :format short))
(setq eldoc-idle-delay 0.2)

(with-eval-after-load 'eglot
  (add-to-list 'eglot-stay-out-of 'yasnippet)
  (define-key eglot-mode-map (kbd "C-c l r") 'eglot-rename)
  (define-key eglot-mode-map (kbd "C-c l f") 'eglot-format)
  (define-key eglot-mode-map (kbd "C-c l a") 'eglot-code-actions)
  (define-key eglot-mode-map (kbd "C-c l o") 'eglot-code-action-organize-imports)
  (define-key eglot-mode-map (kbd "C-c l q") 'eglot-shutdown)
  (define-key eglot-mode-map (kbd "C-c l Q") 'eglot-shutdown-all))


;;; LSP

;; Add ~/.local/bin to exec-path
(add-to-list 'exec-path (expand-file-name "~/.local/bin"))

;; Haskell toolchain: GHCup GHC 9.10.3 and the matching HLS bindist.
;; Stack is configured (system-ghc: true) to use this same GHC build; HLS
;; must match the compiler build, not just its version.
(let ((ghcup-bin (expand-file-name "~/.ghcup/bin"))
      (hls-bin (expand-file-name "~/.local/opt/hls-2.15.0.0/bin")))
  (add-to-list 'exec-path ghcup-bin)
  (add-to-list 'exec-path hls-bin)
  (setenv "PATH" (concat hls-bin ":" ghcup-bin ":" (getenv "PATH"))))

(use-package lsp-mode
  :ensure t
  :hook ((c-mode . lsp)
         (haskell-mode . lsp))
  :config

  (setq lsp-ui-doc-enable nil)
  (setq lsp-ui-doc-show-with-mouse nil)
  (setq lsp-enable-symbol-highlighting nil)
  (setq lsp-idle-delay 0.1) ; clangd is fast
  (setq lsp-headerline-breadcrumb-enable nil)
  (global-set-key (kbd "C-c C-k") #'lsp-ui-doc-show) ;; TODO only when lsp mode

  ;; Set up OLS as the language server for Odin, ensuring lsp-mode is loaded first (even if we are in :config)
  (with-eval-after-load 'lsp-mode
    (setq-default lsp-auto-guess-root t) ;; Helps find the ols.json file with Projectile or project.el
    (add-to-list 'lsp-language-id-configuration '(odin-mode . "odin"))
    (add-to-list 'lsp-language-id-configuration '(odin-ts-mode . "odin"))
    (add-to-list 'lsp-language-id-configuration '(haskell-mode . "haskell"))
    (add-to-list 'lsp-language-id-configuration '(amortia-mode . "amortia")))

  (lsp-register-client
   (make-lsp-client :new-connection (lsp-stdio-connection "~/Desktop/test/odin/ols/ols")
                    :major-modes '(odin-mode odin-ts-mode)
                    :server-id 'ols
                    :multi-root t)) ;; Ensures lsp-mode sends "workspaceFolders" to the server


  (lsp-register-client
   ;; HLS does not support multi-root well: one server per project avoids
   ;; loading unrelated Haskell projects from the persisted lsp session.
   (make-lsp-client :new-connection (lsp-stdio-connection '("haskell-language-server-wrapper" "--lsp"))
                    :major-modes '(haskell-mode)
                    :server-id 'haskell-language-server))


  (lsp-register-client
   (make-lsp-client :new-connection (lsp-stdio-connection '("typst-lsp"))
                    :major-modes '(typst-ts-mode)
                    :server-id 'typst-lsp
                    :multi-root t))


  (lsp-register-client
   (make-lsp-client :new-connection (lsp-stdio-connection '("amortia-lsp"))
                    :major-modes '(amortia-mode)
                    :server-id 'amortia-lsp
                    :multi-root t))

  ;; Add a hook to autostart OLS
  (add-hook 'odin-mode-hook
            (lambda () (when (and buffer-file-name
                                  (string= (file-name-extension buffer-file-name) "odin"))
                         (lsp-deferred))))


  (add-hook 'haskell-mode-hook #'lsp-deferred)

  (add-hook 'typst-ts-mode-hook #'lsp-mode)
  (add-hook 'amortia-mode-hook #'lsp-mode)
  )


(use-package lsp-ui
  :ensure t
  :config
  (define-key lsp-ui-mode-map [remap xref-find-definitions] #'lsp-ui-peek-find-definitions)
  (define-key lsp-ui-mode-map [remap xref-find-references] #'lsp-ui-peek-find-references)
  (setq lsp-ui-doc-frame-parameters
        '((border-width . 0)
          ))
  )



;;; Flycheck

(use-package flycheck
  :ensure t
  :bind (:map flycheck-mode-map
              ("C-c M-n" . flycheck-next-error)
              ("C-c M-p" . flycheck-previous-error)
              ("C-c C-h" . flycheck-first-error)))

(use-package consult-flycheck
  :ensure t)

(defun laluxx/consult-errors ()
  "Start Flymake in `emacs-lisp-mode', Flycheck otherwise.
Then call appropriate consult function."
  (interactive)
  (cond
   ((derived-mode-p 'emacs-lisp-mode)
    (unless (bound-and-true-p flymake-mode)
      (flymake-mode 1)
      (flymake-start))
    (if (flymake-diagnostics)
        (consult-flymake)
      (message "No Flymake errors")))
   (t
    (unless (bound-and-true-p flycheck-mode)
      (flycheck-mode 1)
      (flycheck-buffer))
    (if (flycheck-has-current-errors-p)
        (consult-flycheck)
      (message "No Flycheck errors")))))

(global-set-key (kbd "C-h C-e") #'laluxx/consult-errors)


;;; Compilation

;; MORE IS.. MORE :)
(setq compilation-buffer-name-function
      (lambda (mode)
        (generate-new-buffer-name (concat "*" (downcase mode) "*"))))



(setq compilation-scroll-output t)
(setq compilation-ask-about-save nil)
(setq compilation-max-output-line-length nil)
(add-hook 'compilation-filter-hook 'ansi-color-compilation-filter) ; Interpret ANSI as colors
(add-hook 'compilation-mode-hook (lambda () (setq-local truncate-lines t)))

(defun laluxx/save-and-set-compile ()
  "Save the current buffer if in a `prog-mode', and compile interactively."
  (interactive)
  (when (derived-mode-p 'prog-mode)
    (save-buffer))
  (call-interactively 'compile))

(global-set-key (kbd "C-x C-c") 'laluxx/save-and-set-compile)
(global-set-key (kbd "C-x c") 'recompile)


(define-key compilation-mode-map (kbd "C-d")
  (lambda () (interactive) (kill-buffer) (delete-window)))

;;;; compilation-mode-diff

(require 'diff-mode)

(defface my-compilation-diff-context
  '((t :inherit shadow))
  "Face for non-change context lines in compilation inline diffs.")

(defun my/compilation--in-diff-hunk-p (pos)
  "Return non-nil if the line starting at POS lies inside an active diff hunk.
First rejects POS's own line if it's a shallow-indent status line
\(exactly two leading spaces/tabs followed by content, e.g. \"  ↳ ...\"
or \"  ✓ ...\"), which marks the end of the diff block. Otherwise walks
backward until it finds the owning '@@ ... @@' hunk header (success)
or hits something that isn't part of a hunk body (failure)."
  (save-excursion
    (goto-char pos)
    (forward-line 0)
    (if (looking-at-p "^[ \t][ \t][^ \t\n]")
        nil                             ; the line itself ends the diff block
      (forward-line -1)
      (catch 'done
        (while t
          (cond
           ;; Found the hunk header that owns this line.
           ((looking-at-p "^@@ .* @@")
            (throw 'done t))
           ;; File headers always precede/close a hunk, never continue one.
           ((looking-at-p "^\\(---\\|\\+\\+\\+\\)[ \t]")
            (throw 'done nil))
           ;; A shallow-indent (exactly 2 spaces) status line above us also
           ;; ends the hunk boundary going upward.
           ((looking-at-p "^[ \t][ \t][^ \t\n]")
            (throw 'done nil))
           ;; Ordinary hunk-body line (context/added/removed/no-newline marker):
           ;; keep walking upward.
           ((looking-at-p "^[ \t+-]\\|^\\\\")
            (if (bobp)
                (throw 'done nil)
              (forward-line -1)))
           ;; Anything else means we've left the hunk.
           (t (throw 'done nil))))))))

(defun my/compilation--diff-context-matcher (limit)
  "Font-lock MATCHER: next context line that is really inside a hunk."
  (let (found)
    (while (and (not found)
                (re-search-forward "^[ \t][^\n]*\\(?:\n\\|\\'\\)" limit t))
      (when (my/compilation--in-diff-hunk-p (match-beginning 0))
        (setq found t)))
    found))

(defun my/compilation--diff-added-matcher (limit)
  "Font-lock MATCHER: next '+' line that is really inside a hunk."
  (let (found)
    (while (and (not found)
                (re-search-forward "^\\+\\(?:[ \t][^\n]*\\)?\\(?:\n\\|\\'\\)" limit t))
      (when (my/compilation--in-diff-hunk-p (match-beginning 0))
        (setq found t)))
    found))

(defun my/compilation--diff-removed-matcher (limit)
  "Font-lock MATCHER: next '-' line that is really inside a hunk."
  (let (found)
    (while (and (not found)
                (re-search-forward "^-\\(?:[ \t][^\n]*\\)?\\(?:\n\\|\\'\\)" limit t))
      (when (my/compilation--in-diff-hunk-p (match-beginning 0))
        (setq found t)))
    found))

(defun my/compilation-render-inline-diffs ()
  "Inject diff-mode font-locking into compilation-mode buffers."
  (font-lock-add-keywords
   nil
   '(;; 1. File headers: '--- file' or '+++ actual'
     ("^\\(---\\|\\+\\+\\+\\)[ \t].*\n?" 0 'diff-file-header append)

     ;; 2. Hunk headers: '@@ -7,7 +7,7 @@'
     ("^@@ .* @@\n?" 0 'diff-hunk-header append)

     ;; 3. Added lines — only when actually inside a hunk.
     (my/compilation--diff-added-matcher 0 'diff-added append)

     ;; 4. Removed lines — only when actually inside a hunk.
     (my/compilation--diff-removed-matcher 0 'diff-removed append)

     ;; 5. Context lines — only when actually inside a hunk.
     (my/compilation--diff-context-matcher 0 'my-compilation-diff-context append)

     ;; 6. Tree Unicode characters: reset to default to pierce through leaking shadow faces
     ("[├└│─]+" 0 'default override)

     ;; 7. Variable names before '::' (e.g. fuzz-id-int ::)
     ("\\([a-zA-Z0-9_-]+\\)[ \t]*::" 1 'font-lock-variable-face override))))

(add-hook 'compilation-mode-hook #'my/compilation-render-inline-diffs)

;; (require 'diff-mode)

;; (defface my-compilation-diff-context
;;   '((t :inherit shadow))
;;   "Face for non-change context lines in compilation inline diffs.")

;; (defun my/compilation-render-inline-diffs ()
;;   "Inject diff-mode font-locking into compilation-mode buffers."
;;   (font-lock-add-keywords
;;    nil
;;    '(;; 1. File headers: '--- file' or '+++ actual'
;;      ("^\\(---\\|\\+\\+\\+\\)[ \t].*\n?" 0 'diff-file-header append)

;;      ;; 2. Hunk headers: '@@ -7,7 +7,7 @@'
;;      ("^@@ .* @@\n?" 0 'diff-hunk-header append)

;;      ;; 3. Added lines: Matches '+' strictly followed by space/tab or end-of-line.
;;      ;; Anchoring to \\(?:\n\\|\\'\\) prevents partial character matches.
;;      ("^\\+\\(?:[ \t][^\n]*\\)?\\(?:\n\\|\\'\\)" 0 'diff-added append)

;;      ;; 4. Removed lines: Matches '-' strictly followed by space/tab or end-of-line.
;;      ;; This fixes the bug where a single '-' at the start of a normal line triggered the diff face.
;;      ("^-\\(?:[ \t][^\n]*\\)?\\(?:\n\\|\\'\\)" 0 'diff-removed append)

;;      ;; 5. Context lines: Any line starting with a space or tab
;;      ("^[ \t][^\n]*\n?" 0 'my-compilation-diff-context append)

;;      ;; 6. Tree Unicode characters: Reset to default to pierce through leaking shadow faces
;;      ("[├└│─]+" 0 'default override)

;;      ;; 7. Variable names before '::' (e.g. fuzz-id-int ::)
;;      ;; Group 1 gets font-lock-variable-face, overriding background shadow leaks
;;      ("\\([a-zA-Z0-9_-]+\\)[ \t]*::" 1 'font-lock-variable-face override))))

;; ;; Attach to the mode hook
;; (add-hook 'compilation-mode-hook #'my/compilation-render-inline-diffs)



;;; TODO [#A]

;; (defun laluxx/auto-local-exec-advice (args)
;;   "Prepend `./` to the command string if the first word is a local executable."
;;   (let ((cmd (car args)))
;;     ;; Ensure we have a string, grab the first word (ignoring paths with /),
;;     ;; and check if that exact word is an executable file in the current dir.
;;     (if (and (stringp cmd)
;;              (string-match "^\\s-*\\([^/ \t\n]+\\)" cmd)
;;              (file-executable-p (expand-file-name (match-string 1 cmd))))
;;         ;; Reconstruct the arguments list with the modified command
;;         (cons (replace-match (concat "./" (match-string 1 cmd)) t t cmd 1)
;;               (cdr args))
;;       ;; Otherwise, pass arguments through untouched
;;       args)))

;; ;; Apply the exact same advice to both shell execution and compilation
;; (advice-add 'shell-command :filter-args #'laluxx/auto-local-exec-advice)
;; (advice-add 'compile :filter-args #'laluxx/auto-local-exec-advice)


;;; Occur

(defface laluxx/occur-header-line
  '((t (:inherit   font-lock-function-name-face
        :weight    bold
        :underline nil)))
  "Face used for buffer names in occur buffers."
  :group 'matching)

(with-eval-after-load 'replace
  (setq list-matching-lines-buffer-name-face
        'laluxx/occur-header-line))

(defun laluxx/occur-mode-setup ()
  "Setup for occur-mode."
  (setq truncate-lines t))

(add-hook 'occur-mode-hook #'laluxx/occur-mode-setup)


;;; Org

(require 'org-tempo)


(setq org-startup-with-inline-images t)
(setq org-edit-src-content-indentation 0)
(setq org-goto-auto-isearch nil)
(setq org-enforce-todo-dependencies t)
(setq org-hide-emphasis-markers t)
(setq org-agenda-files '("~/org-roam"))
(setq org-log-done 'time)
(setq org-return-follows-link t)

(setq org-adapt-indentation t
      org-hide-leading-stars t)

(with-eval-after-load 'org
  (setq org-startup-with-latex-preview t)
  (plist-put org-format-latex-options :scale 3.0))


;; Enable Scheme in Org Babel
(org-babel-do-load-languages
 'org-babel-load-languages
 '((scheme . t)
   (emacs-lisp . t)))

(setq org-confirm-babel-evaluate nil)


;; My HACK To make scheme execution faster and not
;; randomly open geiser repl and make it work more than once...
(defun org-babel-execute:scheme (body params)
  "Execute Scheme code block with Guile."
  (org-babel-eval
   (format "guile -c \"(write (let () %s)) (newline)\"" body)
   ""))

;; My HACK To make scheme execution faster and not
;; randomly open geiser repl and make it work more than once...
(defun org-babel-execute:scheme (body params)
  "Execute Scheme code block with Guile using geiser REPL."
  (let ((session (or (cdr (assq :session params)) "*org-babel-scheme*"))
        (result-type (cdr (assq :result-type params)))
        (original-window (selected-window))
        (original-buffer (current-buffer)))
    (when (string= session "none")
      (setq session "*org-babel-scheme*"))
    (let ((result
           (save-window-excursion
             (unwind-protect
                 (org-babel-scheme-execute-with-geiser
                  body
                  (eq result-type 'output)
                  'guile
                  session
                  nil
                  nil)
               ;; Ensure we're back in the original window/buffer
               (when (window-live-p original-window)
                 (select-window original-window))
               (when (buffer-live-p original-buffer)
                 (set-buffer original-buffer))))))
      ;; Mark unspecified results
      (if (and result (string-match-p "^#<unspecified>$" (string-trim result)))
          'org-babel-scheme-no-result
        result))))

;; Advise org-babel-insert-result to skip insertion for our marker
(defun org-babel-scheme-skip-unspecified (orig-fun result &rest args)
  "Don't insert results for #<unspecified> scheme values."
  (unless (eq result 'org-babel-scheme-no-result)
    (apply orig-fun result args)))

(advice-add 'org-babel-insert-result :around #'org-babel-scheme-skip-unspecified)

;; Suppress the "Executing Scheme..." and "evaluating:" messages
(defun org-babel-scheme-suppress-messages (orig-fun &rest args)
  "Suppress 'Executing Scheme...' and 'evaluating:' messages."
  (let ((original-message (symbol-function 'message)))
    (cl-letf (((symbol-function 'message)
               (lambda (format-string &rest msg-args)
                 (unless (or (string-match-p "^Executing Scheme" format-string)
                             (string-match-p "^evaluating:" format-string))
                   (apply original-message format-string msg-args)))))
      (apply orig-fun args))))

(advice-add 'org-babel-execute-src-block :around #'org-babel-scheme-suppress-messages)



(defun laluxx/org-tempo-remove-stray-bracket ()
  "Remove the '>' that electric-pair-mode inserts before tempo expansion."
  (when (and (looking-back "<[a-zA-Z]+" (line-beginning-position))
             (looking-at ">"))
    (delete-char 1)))

(advice-add 'org-tempo-complete-tag :before #'laluxx/org-tempo-remove-stray-bracket)

(defun org-summary-todo (n-done n-not-done)
  "Switch entry to DONE when all subentries are done, to TODO otherwise."
  (let (org-log-done org-todo-log-states)   ; turn off logging
    (org-todo (if (= n-not-done 0) "DONE" "TODO"))))


;; NOTE BREAKS CORFU
(use-package org-fragtog
  :ensure t
  :hook (org-mode-hook . org-fragtog-mode))




;; This should be an option btw
;; (defun laluxx/suppress-org-links-buffer (orig-fn &rest args)
;;   "Suppress *Org Links* buffer display during org-insert-link."
;;   (cl-letf (((symbol-function 'switch-to-buffer-other-window)
;;              (lambda (buffer &rest _args)
;;                (if (equal buffer "*Org Links*")
;;                    (get-buffer-create buffer)
;;                  (switch-to-buffer buffer)))))
;;     (apply orig-fn args)))

;; (advice-add 'org-insert-link :around #'laluxx/suppress-org-links-buffer)

(defun org-kbd-follow (key-or-function)
  "Follow a kbd link by showing help for KEY-OR-FUNCTION.
If KEY-OR-FUNCTION is bound to a command, show help for that command.
Otherwise, treat it as a function name and show help for that function."
  (let* ((key-sequence (ignore-errors (kbd key-or-function)))
         (command (when key-sequence
                    (ignore-errors (key-binding key-sequence))))
         (function-symbol (intern-soft key-or-function)))
    (cond
     ;; If it's a valid keybinding with a command
     (command
      (if (fboundp 'helpful-function)
          (helpful-function command)
        (describe-function command)))
     ;; If it's a function name
     ((and function-symbol (fboundp function-symbol))
      (if (fboundp 'helpful-function)
          (helpful-function function-symbol)
        (describe-function function-symbol)))
     ;; Neither worked
     (t
      (message "No command bound to %s and no function named %s found"
               key-or-function key-or-function)))))

(defun org-kbd-export (key-or-function desc backend)
  "Export kbd links to various formats."
  (let ((display (or desc key-or-function)))
    (cond
     ((eq backend 'html)
      (format "<kbd>%s</kbd>" display))
     ((eq backend 'latex)
      (format "\\texttt{%s}" display))
     ((eq backend 'ascii)
      (format "`%s'" display))
     ((eq backend 'md)
      (format "`%s`" display))
     (t display))))

(defun org-insert-kbd-link ()
  "Insert a kbd link by reading a key sequence from the user."
  (interactive)
  (let* ((key (read-key-sequence "Press key: "))
         (key-desc (key-description key)))
    (insert (format "[[kbd:%s][%s]]" key-desc key-desc))))

(with-eval-after-load 'org
  (org-link-set-parameters "kbd"
                           :follow #'org-kbd-follow
                           :export #'org-kbd-export
                           :face 'help-key-binding))


;;;; Style

(use-package org-bullets
  :ensure t
  :hook (org-mode . org-bullets-mode)
  :config
  (setq org-bullets-bullet-list '("◉" "○" "●" "•")))


(defface laluxx/org-horizontal-rule
  '((default)
    (((background light)) :strike-through "gray70")
    (t :strike-through "gray30"))
  "Face for horizontal rules.")

(defun laluxx/org-footnotes-and-hr ()
  "Style footnotes and horizontal rules like org-modern."
  (font-lock-add-keywords
   nil
   `(;; Footnote definitions at start of line: ^[fn:name]
     ("^\\(\\[fn:\\)[[:word:]-_]+\\]"
      (0 '(face nil display ,(cadr org-script-display)))
      (1 '(face nil display ,(propertize "[" 'display (cadr org-script-display)))))
     ;; Footnote references inline: [fn:name]
     ("[^\n]\\(\\(\\[fn:\\)[[:word:]-_]+\\]\\)"
      (1 '(face nil display ,(cadr org-script-display)))
      (2 '(face nil display ,(propertize "[" 'display (cadr org-script-display)))))
     ;; Superscripts: ^{word}
     ("\\(\\^{\\)\\([^}]+\\)\\(}\\)"
      (1 '(face nil invisible t))  ; Hide ^{
      (2 '(face nil display ,(cadr org-script-display)))  ; Apply same style as footnotes
      (3 '(face nil invisible t)))  ; Hide }
     ;; Superscripts: ^char (single character)
     ("\\(\\^\\)\\([^[:space:]{}]\\)"
      (1 '(face nil invisible t))  ; Hide ^
      (2 '(face nil display ,(cadr org-script-display))))  ; Apply same style as footnotes
     ;; Subscripts: _{word}
     ("\\(_{\\)\\([^}]+\\)\\(}\\)"
      (1 '(face nil invisible t))  ; Hide _{
      (2 '(face nil display ,(car org-script-display)))  ; Subscript style
      (3 '(face nil invisible t)))  ; Hide }
     ;; Horizontal rules: -----
     ("^[ \t]*-\\{5,\\}$" 0
      '(face laluxx/org-horizontal-rule
        display (space :width (- text 1)))))
   'append))

(add-hook 'org-mode-hook #'laluxx/org-footnotes-and-hr)


;;;; Roam

(use-package org-roam
  :ensure t
  :custom (org-roam-directory "~/org-roam")
  :bind (("C-c C-r C-i" . org-roam-node-insert)
         ("C-c C-r C-f" . org-roam-node-find)
         ("C-c C-r C-c" . org-roam-capture)
         ("C-c C-r C-b" . org-roam-buffer-toggle))
  :config (org-roam-db-autosync-mode))


;;;; TODO's

(defun laluxx/toggle-todo ()
  (interactive)
  (if (not (file-exists-p "TODO.org")) (message "TODO.org not found")
    (let ((orig truncate-lines) (win (display-buffer (find-file-noselect "TODO.org"))))
      (setq-local truncate-lines t)
      (set-window-parameter win 'todo-orig (cons (current-buffer) orig))
      (add-hook 'window-configuration-change-hook
                (lambda () (let ((p (window-parameter win 'todo-orig)))
                             (when (and p (not (window-live-p win)))
                               (with-current-buffer (car p) (setq-local truncate-lines (cdr p)))
                               (set-window-parameter win 'todo-orig nil)))) nil t)
      (other-window 1))))

(global-set-key (kbd "C-x t") #'laluxx/toggle-todo)


;;;; Keybinds

(global-set-key (kbd "C-]") 'org-store-link)
(global-set-key (kbd "C-c a") 'org-agenda)

(with-eval-after-load 'org
  (setq org-return-follows-link t)
  (define-key org-mode-map (kbd "C-c C-r") nil) ; We use it for org-roam
  (define-key org-mode-map (kbd "C-'") nil) ; We use it for wrapping
  (define-key org-mode-map (kbd "C-c k") 'org-insert-kbd-link)
  (define-key org-mode-map (kbd "M-n") 'org-metadown)
  (define-key org-mode-map (kbd "M-p") 'org-metaup)
  (define-key org-mode-map (kbd "M-f") 'org-metaright)
  (define-key org-mode-map (kbd "M-b") 'org-metaleft)
  (define-key org-mode-map (kbd "C-j") 'laluxx/org-eval-src-block-at-point)
  (define-key org-mode-map (kbd "M-N") 'org-shiftdown)
  (define-key org-mode-map (kbd "M-P") 'org-shiftup)
  (define-key org-mode-map (kbd "M-F") 'org-shiftright)
  (define-key org-mode-map (kbd "M-B") 'org-shiftleft))


;;;; Hacks

(defun laluxx/org-todo-auto-update ()
  "Automatically update TODO state based on checkboxes or child tasks.
- Marks heading DONE when all checkboxes are checked
- Marks heading TODO when checkboxes are unchecked
- Marks parent DONE when all children are DONE
- Marks parent TODO when any child is not DONE"
  (save-excursion
    (org-back-to-heading t)
    (let ((end (save-excursion (outline-next-heading) (point)))
          (state (org-get-todo-state)))
      (when state
        ;; Handle checkboxes
        (when (re-search-forward "\\[\\([0-9]+\\)%\\]\\|\\[\\([0-9]+\\)/\\([0-9]+\\)\\]" end t)
          (let* ((percent (match-string 1))
                 (current (match-string 2))
                 (total (match-string 3))
                 (all-done (or (equal percent "100")
                              (and current total (equal current total)))))
            (if all-done
                (unless (member state org-done-keywords)
                  (org-todo 'done))
              (when (member state org-done-keywords)
                (org-todo 'todo)))))))))

(defun laluxx/org-update-parent-todo ()
  "Update parent TODO state based on children completion."
  (save-excursion
    (when (org-up-heading-safe)
      (let* ((children (org-map-entries
                        (lambda () (org-get-todo-state))
                        nil 'tree))
             (children (cdr children))
             (parent-state (org-get-todo-state)))
        (when (and parent-state children)
          (let ((all-done (cl-every (lambda (s) (or (null s) (member s org-done-keywords)))
                                    children))
                (any-todo (cl-some (lambda (s) (and s (not (member s org-done-keywords))))
                                  children)))
            (cond
             ((and all-done (not (member parent-state org-done-keywords)))
              (org-todo 'done))
             ((and any-todo (member parent-state org-done-keywords))
              (org-todo 'todo)))))
        (laluxx/org-update-parent-todo)))))

(add-hook 'org-checkbox-statistics-hook 'laluxx/org-todo-auto-update)
(add-hook 'org-after-todo-state-change-hook 'laluxx/org-update-parent-todo)



;;; Latex

(use-package auctex
  :ensure t)


;;; PDF

(use-package pdf-tools
  :ensure t
  :config (pdf-tools-install))

(use-package org-pdftools
  :ensure t
  :hook (org-mode . org-pdftools-setup-link))

(use-package tsv-mode
  :load-path "~/.config/emacs/lisp/tsv-mode")

(use-package loc
  :load-path "~/.config/emacs/lisp/loc")

;;; Audio

(use-package eplay
  :load-path "~/.config/emacs/lisp/eplay"
  :hook (dired-mode . eplay-mode))


;;;; Midi

(use-package midi-mode
  :load-path "~/.config/emacs/lisp/midi-mode")


;;;; Turtle

(use-package ttl-mode
  :ensure t
  :config (add-to-list 'auto-mode-alist '("\\.ttl\\'" . ttl-mode)))



;;; Rust

(use-package rust-mode
  :ensure t)


;;; Glsl

(use-package glsl-mode
  :ensure t)


;;; Nytrix

(use-package nytrix-mode
  :load-path "~/.config/emacs/lisp/nytrix-mode")


;;; Python
;;;; Auto env

(use-package python-auto-env
  :load-path "~/.config/emacs/lisp/python-auto-env"
  :config (python-auto-env-global-mode 1))

(use-package python
  :ensure nil; Built-in package
  :config

  ;; (setq python-shell-virtualenv-root "/home/l/xos/projects/python/platformer/env")
  (define-key python-mode-map (kbd "C-c C-j") nil)

  (setq python-shell-interpreter "python3"
        python-shell-interpreter-args "-i"))


(defun laluxx/python-prettify-symbols ()
  "Prettify lambda keyword in Python mode."
  (push '("lambda" . "λ") prettify-symbols-alist)
  (prettify-symbols-mode))

(add-hook 'python-mode-hook 'laluxx/python-prettify-symbols)

(defvar laluxx/python-clear-on-save nil)

(defun laluxx/python-ensure-shell-and-send-buffer ()
  "Ensure Python shell is running, clear it, and send the current buffer to it."
  (interactive)
  (let ((shell-was-running (python-shell-get-process)))
    (unless shell-was-running
      (run-python)
      ;; Show the Python shell window when it's first created
      (python-shell-switch-to-shell)
      ;; Switch back to the original buffer
      (other-window 1))
    ;; Wait a moment for the shell to be ready if it was just started
    (unless shell-was-running
      (sit-for 1))
    ;; Clear the REPL before sending buffer
    (if laluxx/python-clear-on-save
        (with-current-buffer (process-buffer (python-shell-get-process))
          (comint-clear-buffer)))
    (python-shell-send-buffer)))


(defun laluxx/python-send-buffer-on-save ()
  "When saving, ensure Python shell is running and send the current buffer."
  (add-hook 'after-save-hook
            (lambda ()
              (laluxx/python-ensure-shell-and-send-buffer))
            nil 'local))

(add-hook 'python-mode-hook 'laluxx/python-send-buffer-on-save)

(defun setup-python-keys ()
  "Set up custom keybindings for the Python interactive mode."
  (local-set-key (kbd "<up>") 'comint-previous-input)
  (local-set-key (kbd "<down>") 'comint-next-input)
  (local-set-key (kbd "C-l") 'comint-clear-buffer))

(add-hook 'inferior-python-mode-hook 'setup-python-keys)


;;; Jade

(defun laluxx/jade-save-hook ()
  "Run the compiler on the current file when saving a .jade file."
  (when (and (buffer-file-name)
             (string-match "\\.jade\\'" (buffer-file-name)))
    (let ((jade-executable
           (if (string-prefix-p "/home/l/xos/projects/c/jade" default-directory)
               "./jade"
             "jade")))
      (shell-command (concat jade-executable " "
                            (shell-quote-argument (buffer-file-name)))))))

(add-hook 'after-save-hook 'laluxx/jade-save-hook)


;;; LLVM

(add-to-list
 'treesit-language-source-alist
 '(llvm "https://github.com/benwilliamgraham/tree-sitter-llvm"))

(use-package llvm-ts-mode
  :ensure t)


;;; coredump

(use-package coredump
  :load-path "~/.config/emacs/lisp/coredump"
  :bind ("C-x d" . coredump))

;;; Monad

(use-package monad-mode
  :load-path "~/.config/emacs/lisp/monad-mode"
  :config
  (setq monad-repl-show-prompt nil))

(defun laluxx/monad-prettify-symbols ()
  "Prettify backslash to lambda in Monad mode."
  (push '("lambda" . "λ") prettify-symbols-alist)
  (prettify-symbols-mode))

(add-hook 'monad-mode-hook 'laluxx/monad-prettify-symbols)


;;; APL

(setq gnu-apl-libemacs-location "/usr/lib/x86_64-linux-gnu/apl/libemacs.so")

(use-package gnu-apl-mode
  :ensure t)


;;; Web

(use-package live-server
  :load-path "~/.config/emacs/lisp/live-server")

(setq css-fontify-colors nil)




;;; C

(add-hook 'c-mode-hook
          (lambda ()
            (setq c-default-style "cc-mode")
            (setq c-basic-offset 4)))

(defun laluxx/toggle-c-header ()
  "Smart toggle between C source and header files.
- If only one window: open corresponding file in a new window,
  split using Emacs's default splitting logic
- If corresponding file is already open in another window: switch to that window
- Otherwise: open corresponding file in current window"
  (interactive)
  (let* ((current-file (buffer-file-name))
         (extension (file-name-extension current-file))
         (base-name (file-name-sans-extension current-file))
         target-file
         target-buffer
         target-window)
    (unless current-file
      (error "Buffer is not visiting a file"))
    ;; Determine the target file based on the extension
    (setq target-file
          (cond ((string= extension "c") (concat base-name ".h"))
                ((string= extension "h") (concat base-name ".c"))
                (t (error "Not a C or Header file: %s" current-file))))
    ;; Check if target file exists
    (unless (file-exists-p target-file)
      (error "File does not exist: %s" target-file))
    ;; Get the buffer name for the target file
    (setq target-buffer (get-file-buffer target-file))
    ;; Check if target buffer is already displayed in a window
    (when target-buffer
      (setq target-window (get-buffer-window target-buffer)))
    (cond
     ;; If target is already visible in another window, switch to it
     (target-window
      (select-window target-window))
     ;; If only one window, let Emacs decide how to split
     ((= (length (window-list)) 1)
      (find-file-other-window target-file))
     ;; Otherwise, open target in current window
     (t
      (find-file target-file)))))

(global-set-key (kbd "C-x C-h") 'laluxx/toggle-c-header)




(defun laluxx/copy-c-declaration ()
  "Copy the current C function declaration to the kill ring, suitable for header files."
  (interactive)
  (save-excursion
    (c-beginning-of-defun)
    (let (declaration start end return-type function-name parameters)
      (beginning-of-line)
      (setq start (point))
      ;; Find the position just before the function body begins
      (re-search-forward "{")
      (backward-char)
      (setq end (point))
      ;; Extract the function declaration
      (setq declaration (buffer-substring-no-properties start end))
      ;; Prepare the declaration for copying and display
      (setq declaration (replace-regexp-in-string "[[:space:]\n]+" " " declaration))
      (setq declaration (string-trim declaration))
      (setq declaration (concat declaration ";"))

      ;; Adjusted regex to capture any C identifier as the return type and function name
      (if (string-match "\\([a-zA-Z_][a-zA-Z0-9_]*[[:space:]*]+\\)\\([a-zA-Z_][a-zA-Z0-9_]*\\)[[:space:]]*(\\(.*\\))" declaration)
          (setq return-type (match-string 1 declaration)
                function-name (match-string 2 declaration)
                parameters (match-string 3 declaration)))

      ;; Manually propertize the parsed declaration
      (setq declaration
            (concat (propertize return-type 'face 'font-lock-type-face)  ;; Return type (custom types too)
                    (propertize function-name 'face 'font-lock-function-name-face)  ;; Function name
                    "("
                    (propertize parameters 'face 'font-lock-variable-name-face)  ;; Parameters
                    ");"))

      ;; Copy to kill ring
      (kill-new declaration)
      ;; Display in the minibuffer with properties
      (message "%s %s"
               (propertize "KILLED:" 'face 'error)
               declaration))))

(global-set-key (kbd "C-c k") 'laluxx/copy-c-declaration)



;;; Amortia

(use-package amortia-mode
  :load-path "~/.config/emacs/lisp/amortia-mode")


;;; Erlang

(use-package erlang
  :ensure t)


;;; Texinfo

(defun laluxx/texinfo-compile-and-view ()
  "Compile current Texinfo file with makeinfo and open in Info mode."
  (interactive)
  (let* ((texi-file (buffer-file-name))
         (info-file (concat (file-name-sans-extension texi-file) ".info")))
    (save-window-excursion
      ;; Compile the texinfo file
      (compile (format "makeinfo %s" (shell-quote-argument texi-file))))
    ;; Wait a moment for compilation to finish, then open the info file
    (run-with-timer
     0.5 nil
     (lambda ()
       (when (file-exists-p info-file)
         (info info-file))))))


(defun laluxx/texinfo-after-save-hook ()
  "Hook to run makeinfo and open Info after saving a Texinfo file."
  (when (derived-mode-p 'texinfo-mode)
    (laluxx/texinfo-compile-and-view)))

(add-hook 'after-save-hook #'laluxx/texinfo-after-save-hook)

;; Optional: Add a keybinding to manually trigger it
(with-eval-after-load 'texinfo
  (define-key texinfo-mode-map (kbd "C-c C-v") #'laluxx/texinfo-compile-and-view))

;;; Prog modes

;;; Luau

(use-package luau-mode
  :load-path "~/.config/emacs/lisp/luau-mode")


;;;; lua

;; (use-package lua-mode
;;   :ensure t
;;   :mode "\\.luau\\'"
;;   :custom
;;   (lua-indent-level 4))


;;;; Typescript

(use-package typescript-mode
  :ensure t)



;;;; Haskell

(use-package haskell-mode
  :ensure t
  :config
  (setq haskell-process-show-debug-tips nil))

(defun laluxx/haskell-prettify-symbols ()
  "Prettify backslash to lambda in Haskell mode."
  (push '("\\" . "λ") prettify-symbols-alist)
  (prettify-symbols-mode))

(add-hook 'haskell-mode-hook 'laluxx/haskell-prettify-symbols)

(defun laluxx/haskell-load-on-save ()
  "When saving, load the current Haskell file interactively."
  (add-hook 'after-save-hook
            (lambda ()
              (call-interactively 'haskell-process-load-file))
            nil 'local))

(add-hook 'haskell-mode-hook 'laluxx/haskell-load-on-save)

(defun laluxx/haskell-smart-newline ()
  "Insert newline, indent, and if applicable, add the function name on the new line in Haskell."
  (interactive)
  (let ((function-name nil)
        (current-line (thing-at-point 'line t)))
    ;; Check for the function name in the previous lines
    (save-excursion
      (if (re-search-backward "^\\([a-zA-Z0-9_']+\\)\\s-+::" nil t)
          (setq function-name (match-string 1))))

    ;; Insert the newline and indent
    (haskell-indentation-newline-and-indent)

    ;; Determine the current line context
    (when (and function-name
               (not (string-blank-p current-line)) ;; Ignore empty lines
               (not (string-match-p "^\\s-*l\\s-*=" current-line))) ;; Ignore lines defining 'l'
      (insert function-name " "))))


(with-eval-after-load 'haskell-mode
  (define-key haskell-mode-map (kbd "C-j") 'laluxx/haskell-smart-newline)
  (with-eval-after-load 'haskell-indentation
    (define-key haskell-indentation-mode-map (kbd "C-j") 'laluxx/haskell-smart-newline)))

(defun setup-haskell-interactive-keys ()
  "Set up custom keybindings for the Haskell interactive mode."
  (local-set-key (kbd "<up>") 'haskell-interactive-mode-history-previous)
  (local-set-key (kbd "<down>") 'haskell-interactive-mode-history-next)
  (local-set-key (kbd "C-l") 'haskell-interactive-mode-clear)
  (local-set-key (kbd "C-a") 'haskell-interactive-mode-beginning)
  )

(add-hook 'haskell-interactive-mode-hook 'setup-haskell-interactive-keys)


;;; Tidal

(use-package midi-kbd
  :ensure t
  ;; :config (midikbd-open "/dev/snd/midiC4D0")
)

(use-package tidal
  :ensure t
  :bind (:map tidal-mode-map
              ("<Ch1> <C_-1>"      . tidal-run-d1)
              ("<Ch1> <Csharp_-1>" . tidal-run-d2)
              ("<Ch1> <D_-1>"      . tidal-run-d3)
              ("<Ch1> <Dsharp_-1>" . tidal-run-d4)
              ("<Ch1> <E_-1>"      . tidal-run-d5)
              ("<Ch1> <F_-1>"      . tidal-run-d6)

              ("<Ch1> <up-C_-1>"      . tidal-stop-d1)
              ("<Ch1> <up-Csharp_-1>" . tidal-stop-d2)
              ("<Ch1> <up-D_-1>"      . tidal-stop-d3)
              ("<Ch1> <up-Dsharp_-1>" . tidal-stop-d4)
              ("<Ch1> <up-E_-1>"      . tidal-stop-d5)
              ("<Ch1> <up-F_-1>"      . tidal-stop-d6)

              ("<Ch1> <E_0>"       . tidal-run-d1)
              ("<Ch1> <F_0>"       . tidal-run-d2)
              ("<Ch1> <Fsharp_0>"  . tidal-run-d3)
              ("<Ch1> <G_0>"       . tidal-run-d4)
              ("<Ch1> <Gsharp_0>"  . tidal-run-d5)
              ("<Ch1> <A_0>"       . tidal-run-d6)
              ("<Ch1> <Gsharp_1>"  . tidal-hush)))



;;; Glyth

;; (use-package glyth-mode
;;   :load-path "~/.config/emacs/lisp/glyth-mode")

;; (use-package llvm-ts-mode
;;   :ensure t)


;;; Matematica

(use-package matematica-mode
  :load-path "~/.config/emacs/lisp/matematica-mode")

;; (use-package roblox-mode
;;   :load-path "~/.config/emacs/lisp/roblox-mode/roblox-mode.el")

;;; Meson

(use-package meson-mode
  :ensure t)


;;; Scheme

(use-package geiser
  :ensure t
  :config
  (setq geiser-repl-classify-output-p t)
)

(use-package geiser-guile
  :ensure t)


;;; Clojure

(use-package clojure-mode
  :ensure t)

(use-package cider
  :ensure t)

(add-hook 'lsp-ui-mode-hook
          (lambda ()
            (when (derived-mode-p 'clojure-mode)
              (setq-local xref-backend-functions
                          (remove 'lsp--xref-backend xref-backend-functions))
              (define-key lsp-ui-mode-map [remap xref-find-definitions] nil))))


;;; Elisp

(defun use-package-completion-at-point ()
  "Complete package names after 'use-package' keyword."
  (let ((end (point))
        beg)
    (save-excursion
      ;; Move back over any symbol we're in the middle of
      (skip-syntax-backward "w_")
      (setq beg (point))
      (skip-syntax-backward " \t\n")

      ;; Check if we're after use-package
      ;; We need to be right after "(use-package" with possible whitespace
      (when (looking-back "(use-package\\s-*" (line-beginning-position 0))
        ;; Return the CAPF completion table
        (list beg end
              (completion-table-dynamic
               (lambda (_)
                 ;; Ensure package archives are available
                 (unless package-archive-contents
                   (package-refresh-contents))
                 ;; Get list of all available packages
                 (let ((packages nil))
                   (dolist (archive package-archive-contents)
                     (push (symbol-name (car archive)) packages))
                   packages)))
              :annotation-function
              (lambda (pkg)
                (when-let* ((desc (cadr (assq (intern pkg) package-archive-contents))))
                  (concat " " (package-desc-summary desc))))
              :exclusive 'no)))))

(defun use-package-setup-capf ()
  "Add use-package completion to `completion-at-point-functions'."
  (add-hook 'completion-at-point-functions
            #'use-package-completion-at-point nil t))

(add-hook 'emacs-lisp-mode-hook #'use-package-setup-capf)


(defun laluxx/find-package-source-code ()
  "Opens a .el file corresponding to the extended 'word' under the cursor.
Checks first in ~/.config/emacs/lisp/, then in ~/.config/emacs/elpa/."
  (interactive)
  (save-excursion
    (let* ((start (progn (skip-chars-backward "^ \t\n") (point)))
           (end (progn (skip-chars-forward "^ \t\n") (point)))
           (package-name (buffer-substring-no-properties start end))
           (lisp-dir "~/.config/emacs/lisp/")
           (elpa-dir "~/.config/emacs/elpa/")
           file-path)
      ;; Check in lisp directory first
      (setq file-path (laluxx/find-in-lisp-dir lisp-dir package-name))
      (unless file-path
        ;; If not found in lisp, check in elpa
        (setq file-path (laluxx/find-in-elpa-dir elpa-dir package-name)))
      (if file-path
          (find-file-other-window file-path)
        (message "No source file found for package: %s" package-name)))))


(defun laluxx/find-in-lisp-dir (lisp-dir package-name)
  "Find package source in the lisp directory."
  (let ((package-dir (expand-file-name package-name lisp-dir)))
    (if (file-directory-p package-dir)
        (car (directory-files package-dir t "\\.el$"))
      (let ((el-file (expand-file-name (concat package-name ".el") lisp-dir)))
        (when (file-exists-p el-file)
          el-file)))))

(defun laluxx/find-in-elpa-dir (elpa-dir package-name)
  "Find package source in the elpa directory."
  (let ((directories (directory-files elpa-dir t "\\`[^.].*"))
        file-path)
    (catch 'found
      (dolist (dir directories)
        (when (and (file-directory-p dir)
                   (not (string-suffix-p ".signed" dir))
                   (string-match-p (format "\\`%s-.*" (regexp-quote package-name)) (file-name-nondirectory dir)))
          (setq file-path (expand-file-name (concat package-name ".el") dir))
          (unless (file-exists-p file-path)
            (let ((el-files (directory-files dir t "\\.el\\'")))
              (when el-files
                (setq file-path (car el-files)))))
          (when file-path
            (throw 'found file-path)))))
    file-path))

(global-set-key (kbd "C-h C-p") 'laluxx/find-package-source-code)
(global-set-key (kbd "C-h p") 'laluxx/find-package-source-code)


(use-package package-lint
  :ensure t)


(use-package porg
  :load-path "~/.config/emacs/lisp/porg"
  :config
  (setq porg-blocks-files '("file.ciao"))
  (setq porg-blocks-padding 2)
  :hook (prog-mode . porg-mode)
        (yaml-ts-mode . porg-mode)
)


;; (find-file user-init-file)


(add-hook 'after-init-hook
          (lambda ()
            (message "Emacs ready in %s" (emacs-init-time))))



;;; Sqlite

(use-package sqlite-ui
  :load-path "~/.config/emacs/lisp/sqlite-ui")



;;; Reverse Engineering
;;;; Radare2

(use-package r2-mode
  :load-path "~/.config/emacs/lisp/r2-mode")


;;;; Objdump

;; (use-package objdump-mode
;;   :load-path "~/.config/emacs/lisp/objdump-mode")



;;; Ielm

(setq ielm-header "")
(setq ielm-prompt " 󰄾 ")


(with-eval-after-load 'ielm
  (define-key ielm-map (kbd "C-l") 'comint-clear-buffer))

(defun laluxx/toggle-ielm ()
  "Toggle IELM buffer in a split window."
  (interactive)
  (toggle-buffer-below "*ielm*" 'ielm))

(global-set-key (kbd "C-c C-i") 'laluxx/toggle-ielm)


;;; Term

(setq explicit-shell-file-name "/usr/bin/bash")

(defun laluxx/term-below ()
  "Toggle terminal below current window, managing multiple term buffers by directory."
  (interactive)
  (cond
   ;; Case 1: We're in a term-mode buffer - just close the window
   ((eq major-mode 'term-mode)
    (delete-window))

   ;; Case 2: We're in a non-term buffer
   (t
    (let* ((current-dir (file-truename (expand-file-name default-directory)))
           (existing-term (laluxx/find-term-for-directory current-dir)))
      (if existing-term
          ;; Check if term is visible
          (let ((term-window (get-buffer-window existing-term)))
            (if term-window
                ;; Term is visible - focus it instead of closing
                (select-window term-window)
              ;; Term exists but not visible - show it
              ;; First, close any other visible term windows
              (laluxx/close-other-term-windows)
              (progn
                (split-window-below)
                (other-window 1)
                (switch-to-buffer existing-term))))
        ;; No existing term for this directory hierarchy - create new one
        ;; First, close any visible term windows to make room
        (laluxx/close-other-term-windows)
        (split-window-below)
        (other-window 1)
        ;; Generate unique buffer name based on directory
        (let* ((dir-name (file-name-nondirectory (directory-file-name current-dir)))
               (buffer-name (generate-new-buffer-name (format "*terminal-%s*" dir-name)))
               (new-term-buffer (make-term buffer-name "/usr/bin/bash")))
          ;; Switch to the new term buffer and set it up
          (switch-to-buffer (concat "*" buffer-name "*"))
          (term-mode)
          (term-char-mode)
          ;; Store the directory
          (setq-local laluxx/term-directory current-dir)))))))

(defun laluxx/close-other-term-windows ()
  "Close all visible term-mode windows."
  (dolist (window (window-list))
    (when (eq (buffer-local-value 'major-mode (window-buffer window)) 'term-mode)
      (delete-window window))))

(defun laluxx/find-term-for-directory (dir)
  "Find an existing term buffer whose directory is a parent of DIR."
  (let ((dir (file-name-as-directory dir))
        (best-match nil)
        (best-match-len 0))
    (dolist (buffer (buffer-list))
      (with-current-buffer buffer
        (when (and (eq major-mode 'term-mode)
                   (boundp 'laluxx/term-directory)
                   laluxx/term-directory)
          (let ((term-dir (file-name-as-directory
                          (file-truename (expand-file-name laluxx/term-directory)))))
            ;; Check if the term's directory is a parent of (or equal to) current directory
            (when (string-prefix-p term-dir dir)
              ;; Keep the longest matching parent (most specific)
              (when (> (length term-dir) best-match-len)
                (setq best-match buffer
                      best-match-len (length term-dir))))))))
    best-match))


(global-set-key (kbd "C-S-j") 'laluxx/term-below)

(defadvice term (before force-shell activate)
  "Use explicit-shell-file-name without prompting."
  (interactive
   (list (if (and explicit-shell-file-name
                  (file-exists-p explicit-shell-file-name))
             explicit-shell-file-name
           (read-from-minibuffer "Run program: " explicit-shell-file-name)))))

(defun laluxx/term-kill-on-exit (process _event)
  "Kill buffer and delete window (if not the last one) when the process finishes."
  (when (memq (process-status process) '(exit signal))
    (let ((buf (process-buffer process)))
      (when (buffer-live-p buf)
        (let ((win (get-buffer-window buf)))
          (when win
            ;; Only delete the window if it's NOT the only one in the frame
            (unless (one-window-p)
              (delete-window win)))
          (kill-buffer buf))))))

(add-hook 'term-exec-hook
          (lambda ()
            (set-process-sentinel (get-buffer-process (current-buffer))
                                  #'laluxx/term-kill-on-exit)))

(defun laluxx/term-paste-raw ()
  "Yank from the kill-ring and send it directly to the term process."
  (interactive)
  (let ((str (current-kill 0)))
    (process-send-string (get-buffer-process (current-buffer)) str)))

(with-eval-after-load 'term
  (define-key term-raw-map (kbd "C-y") 'laluxx/term-paste-raw))



(defvar laluxx/hidden-modeline-list
  '(cider-stacktrace-mode term-mode minibuffer-mode embark-collect-mode inferior-emacs-lisp-mode)
  "List of major modes and buffer name patterns that should not display a mode line.")

(defun laluxx/maybe-hide-mode-line ()
  "Hide mode line if current buffer matches a mode or name pattern in the list."
  (when (seq-some (lambda (item)
                    (if (symbolp item)
                        (eq major-mode item)
                      (string-match-p item (buffer-name))))
                  laluxx/hidden-modeline-list)
    (setq-local mode-line-format nil)))

(add-hook 'after-change-major-mode-hook #'laluxx/maybe-hide-mode-line)



;;; Comint

(defun laluxx/preemptive-window-close ()
  "Close the window and kill the buffer immediately without confirmation prompts."
  (let* ((buf (current-buffer))
         (proc (get-buffer-process buf))
         (win (get-buffer-window buf)))
    ;; 1. Silence the 'Active process' prompt
    (when proc
      (set-process-query-on-exit-flag proc nil))

    ;; 2. Delete the window first (if not the last one)
    (when (and win (not (one-window-p)))
      (delete-window win))

    ;; 3. Kill the buffer (this kills the process too)
    (kill-buffer buf)))

(advice-add 'comint-delchar-or-maybe-eof :around
            (lambda (orig-fun &rest args)
              (let ((proc (get-buffer-process (current-buffer))))
                ;; Check if we are at the end of buffer and about to send EOF
                (if (and (eobp)
                         proc
                         (= (point) (marker-position (process-mark proc))))
                    ;; If yes: Cleanup and DON'T run the original command
                    (laluxx/preemptive-window-close)
                  ;; If no: Behave exactly like the original command
                  (apply orig-fun args)))))


;;; Splits

;; Mhhh, I don't really love this.

;; (defun laluxx/split-window-function (&optional window)
;;   "Split top-and-bottom first, then split the root window side-by-side."
;;   (let ((win (or window (selected-window))))
;;     (cond
;;      ;; 1st Split: 1 window -> 2 windows (top and bottom)
;;      ((one-window-p t)
;;       (split-window win nil 'below))

;;      ;; 2nd Split: 2 windows -> 3 windows
;;      ;; We split the 'frame-root-window' to ensure the new pane takes full height
;;      ((= (length (window-list nil 'nomini)) 2)
;;       (split-window (frame-root-window) nil 'right))

;;      ;; 3rd+ Split: Fall back to standard Emacs sensible defaults
;;      (t
;;       (let ((split-height-threshold 80)
;;             (split-width-threshold 160))
;;         (split-window-sensibly win))))))

;; (setq split-window-preferred-function #'laluxx/split-window-function)


;;; Display buffer alist

(defmacro laluxx/set-display-buffer-rules (&rest rules)
  "Set display-buffer rules, removing duplicates on re-evaluation."
  `(setq display-buffer-alist
         (append ',rules
                 (seq-filter (lambda (entry)
                               (not (member (car entry)
                                          ',(mapcar #'car rules))))
                             display-buffer-alist))))

(laluxx/set-display-buffer-rules
 ("\\*cider-error\\*"
  (display-buffer-below-selected)
  (window-height . 10)
  (window-min-height . 10))
 ("\\*cider-doc\\*"
  (display-buffer-below-selected)
  (window-height . 0.4)
  (window-min-height . 10))
 ("\\*grep\\*"
  (display-buffer-below-selected)
  (window-height . 0.5)
  (window-min-height . 10))
 ("\\*woman.*\\*"
  (display-buffer-use-some-window display-buffer-pop-up-window)
  (inhibit-same-window . t))
 ("\\*Embark Collect.*\\*"
  (display-buffer-below-selected)
  (window-height . fit-window-to-buffer)
  (window-min-height . 5))
)



;;; My useless functions

;; (defun laluxx/dired-copy-recursive-to-clipboard ()
;;   "Concatenate all files in the current Dired directory recursively and copy to clipboard.
;; Includes the relative file path as a header for each file's content."
;;   (interactive)
;;   ;; 1. Ensure we are actually in a Dired buffer
;;   (unless (derived-mode-p 'dired-mode)
;;     (user-error "This command must be run from a Dired buffer"))

;;   (let* ((dir (dired-current-directory))
;;          ;; 2. Recursively find all files (matches "" regexp)
;;          (files (directory-files-recursively dir ""))
;;          (file-count 0)
;;          (combined-text
;;           ;; 3. Use a temporary buffer to efficiently build the string
;;           (with-temp-buffer
;;             (dolist (file files)
;;               ;; Only process standard, readable files to avoid freezing on weird sockets/symlinks
;;               (when (and (file-regular-p file) (file-readable-p file))
;;                 (unless (zerop file-count)
;;                   (insert "\n\n"))
;;                 ;; Insert the file name header
;;                 (insert (format "--- %s ---\n\n" (file-relative-name file dir)))
;;                 (goto-char (point-max))
;;                 ;; Insert the file's contents
;;                 (insert-file-contents file)
;;                 (goto-char (point-max))
;;                 (setq file-count (1+ file-count))))
;;             (buffer-string))))

;;     ;; 4. Send the final string to the kill-ring/system clipboard
;;     (kill-new combined-text)

;;     ;; 5. Message the user
;;     (message "Successfully concatenated and copied %d files to the clipboard." file-count)))

;; Bind it
;; (with-eval-after-load 'dired
;;   (define-key dired-mode-map (kbd "W") 'laluxx/dired-copy-recursive-to-clipboard))


(require 'term)
(require 'package) ; Required to inherit the package.el faces

(defvar laluxx/yay--package-cache nil
  "Hash table mapping package names to (repo version status).")

(defvar laluxx/yay--package-names nil
  "List of all package names for completion.")

(defun laluxx/yay--refresh-cache (&optional force)
  "Refresh the package cache if empty, or if FORCE is non-nil."
  (when (or force (not laluxx/yay--package-cache))
    (setq laluxx/yay--package-cache (make-hash-table :test 'equal :size 15000))
    (setq laluxx/yay--package-names nil)

    ;; Pass 1: Official repos (Blazing fast, rich metadata)
    (with-temp-buffer
      (call-process "pacman" nil t nil "-Sl")
      (goto-char (point-min))
      (while (not (eobp))
        (let* ((line (buffer-substring-no-properties (line-beginning-position) (line-end-position)))
               (parts (split-string line " " t)))
          (when (>= (length parts) 3)
            (let* ((repo (nth 0 parts))
                   (name (nth 1 parts))
                   (version (nth 2 parts))
                   ;; Pacman appends "[installed]" or "[installed: v]" if it's already on the system
                   (status (if (>= (length parts) 4) "installed" "available")))
              (puthash name (list repo version status) laluxx/yay--package-cache)
              (push name laluxx/yay--package-names))))
        (forward-line 1)))

    ;; Pass 2: AUR packages (Names only, no network calls to keep it instant)
    (with-temp-buffer
      (call-process "yay" nil t nil "-Pc")
      (goto-char (point-min))
      (while (not (eobp))
        (let ((name (buffer-substring-no-properties (line-beginning-position) (line-end-position))))
          (when (and (not (string-blank-p name))
                     (not (gethash name laluxx/yay--package-cache)))
            (puthash name (list "aur" "unknown" "available") laluxx/yay--package-cache)
            (push name laluxx/yay--package-names)))
        (forward-line 1)))

    (setq laluxx/yay--package-names (nreverse laluxx/yay--package-names))))

(defun laluxx/yay--affixation (candidates)
  "Format CANDIDATES to exactly mirror `package-install' styling."
  (let ((max-name 0)
        (max-version 0))

    ;; Calculate dynamic column widths based on the visible candidates
    (dolist (cand candidates)
      (setq max-name (max max-name (length cand)))
      (when-let ((info (gethash cand laluxx/yay--package-cache)))
        (setq max-version (max max-version (length (nth 1 info))))))

    ;; Clamp maximums to prevent an outlier from breaking the layout
    (setq max-name (min max-name 40))
    (setq max-version (min max-version 25))

    ;; Apply formatting and faces
    (mapcar
     (lambda (cand)
       (let* ((info (gethash cand laluxx/yay--package-cache))
              (repo (or (nth 0 info) "aur"))
              (version (or (nth 1 info) "unknown"))
              (status (or (nth 2 info) "available"))

              ;; Mirroring package.el faces
              (status-face (if (string= status "installed")
                               'package-status-installed
                             'package-status-available))
              (repo-face 'package-description)
              (version-face 'default)

              (align-name (max 0 (- max-name (length cand))))
              (annotation (concat
                           (make-string (+ 2 align-name) ?\s)
                           (propertize (format "%-*s" max-version version) 'face version-face)
                           "  "
                           (propertize (format "%-10s" status) 'face status-face)
                           "  "
                           (propertize repo 'face repo-face))))
         (list cand "" annotation)))
     candidates)))

(defun laluxx/yay--completion-table (string pred action)
  "Dynamic completion table providing package metadata."
  (if (eq action 'metadata)
      `(metadata (category . package)
                 (affixation-function . laluxx/yay--affixation))
    (complete-with-action action laluxx/yay--package-names string pred)))

(defun laluxx/yay-install (pkg)
  "Install the Arch package PKG using yay.
Mirrors the behavior and visual style of `package-install'.
Call with a prefix argument (\\[universal-argument]) to force a cache refresh."
  (interactive
   (progn
     (laluxx/yay--refresh-cache current-prefix-arg)
     (list (completing-read "Install yay package: "
                            #'laluxx/yay--completion-table
                            nil nil))))
  (when (string-blank-p pkg)
    (user-error "No package provided"))

  (let* ((info (gethash pkg laluxx/yay--package-cache))
         (status (and info (nth 2 info))))
    (if (string= status "installed")
        (message "`%s' is already installed" pkg)
      (let* ((buf-name (format "yay-%s" pkg))
             (buf (make-term buf-name "yay" nil "-S" pkg)))
        (switch-to-buffer buf)
        (term-char-mode)
        (message "Installing `%s'..." pkg)))))


(global-set-key (kbd "C-x y") #'laluxx/yay-install)





(defvar laluxx/find-file-cache (make-hash-table :test 'equal)
  "Hash table caching recursive file lists per directory.
Keys are fully expanded directory names with a trailing slash.
Values are lists of relative file paths.")

(defvar laluxx/ignored-directories-regexp
  "\\`\\(?:\\.\\|\\.\\.\\|\\.git\\|node_modules\\|\\.cache\\|__pycache__\\|build\\|dist\\)\\'"
  "Regexp of directory names to skip when building the cache.")

(defun laluxx/find-cached-parent (dir)
  "Find the most specific cached parent directory of DIR."
  (let ((best-match nil)
        (max-len 0))
    (maphash (lambda (cached-dir _)
               (when (and (string-prefix-p cached-dir dir)
                          (not (string= cached-dir dir))
                          (> (length cached-dir) max-len))
                 (setq best-match cached-dir)
                 (setq max-len (length cached-dir))))
             laluxx/find-file-cache)
    best-match))

(defun laluxx/find-file-recursive (&optional refresh)
  "Recursively find a file starting from the current buffer's directory.
If inside a known project, delegates to `project-find-file'.
Otherwise, intelligently reuses caches from parent directories or subdirectories.
Call with a prefix argument (C-u) to force a full disk rescan for this directory."
  (interactive "P")
  (if (project-current nil)
      (call-interactively #'project-find-file)
    (let* ((dir (file-name-as-directory (expand-file-name default-directory)))
           (cached-files (gethash dir laluxx/find-file-cache)))

      (when (or refresh (not cached-files))
        (let ((parent (and (not refresh) (laluxx/find-cached-parent dir))))
          (if parent
              (let* ((parent-files (gethash parent laluxx/find-file-cache))
                     (prefix (file-name-as-directory (file-relative-name dir parent)))
                     (prefix-len (length prefix))
                     (extracted-files nil))
                (dolist (f parent-files)
                  (when (string-prefix-p prefix f)
                    (push (substring f prefix-len) extracted-files)))
                (setq cached-files (nreverse extracted-files))
                (puthash dir cached-files laluxx/find-file-cache))

            (let* ((raw-files
                    (directory-files-recursively
                     dir "" nil
                     (lambda (d)
                       (let ((d-dir (file-name-as-directory d)))
                         (and (not (string-match-p laluxx/ignored-directories-regexp
                                                  (file-name-nondirectory d)))
                              (or refresh (not (gethash d-dir laluxx/find-file-cache))))))))
                   (new-files (mapcar (lambda (f) (file-relative-name f dir)) raw-files)))

              (unless refresh
                (maphash (lambda (cached-dir files)
                           (when (and (string-prefix-p dir cached-dir)
                                      (not (string= dir cached-dir)))
                             (let ((sub-prefix (file-name-as-directory (file-relative-name cached-dir dir))))
                               (dolist (f files)
                                 (push (concat sub-prefix f) new-files)))))
                         laluxx/find-file-cache))

              (setq cached-files new-files)
              (puthash dir cached-files laluxx/find-file-cache)))))

      ;; Create a completion table that attaches the 'file' category metadata
      (let* ((completion-table
              (lambda (string pred action)
                (if (eq action 'metadata)
                    '(metadata (category . file))
                  (complete-with-action action cached-files string pred))))
             (selected-file (completing-read "Find file: " completion-table)))
        (find-file (expand-file-name selected-file dir))))))

(defun laluxx/add-to-cache-on-save ()
  "Automatically inject newly saved files into relevant existing caches."
  (when-let* ((filepath (buffer-file-name)))
    (maphash (lambda (cached-dir files)
               (when (string-prefix-p cached-dir filepath)
                 (let ((relative-path (file-relative-name filepath cached-dir)))
                   (unless (member relative-path files)
                     (puthash cached-dir (cons relative-path files) laluxx/find-file-cache)))))
             laluxx/find-file-cache)))

(add-hook 'after-save-hook #'laluxx/add-to-cache-on-save)
(global-set-key (kbd "C-x f") #'laluxx/find-file-recursive)

(defun laluxx/recenter-after-xref-if-paren (&rest _args)
  "Recenter if point lands before an opening paren whose matching closing paren is off-screen."
  (when (and (looking-at "(")
             (save-excursion
               (condition-case nil
                   (let ((close-pos (progn (forward-sexp) (point))))
                     (not (pos-visible-in-window-p close-pos)))
                 (error nil))))
    (recenter-top-bottom 0)))

(advice-add 'xref-find-definitions :after #'laluxx/recenter-after-xref-if-paren)

(defun laluxx/delete-or-insert-pair (&optional arg)
  "Call `delete-pair', or insert parentheses around mark and point.
With prefix ARG (C-u), use square brackets [] instead of parentheses ().
If the mark is after point, insert opening bracket first, then closing.
Otherwise insert closing bracket first, then opening."
  (interactive "P")
  (condition-case nil
      (delete-pair)
    (error
     (let* ((p (point))
            (m (mark t))
            (open (if arg "[" "("))
            (close (if arg "]" ")")))
       (if (not m)
           ;; No mark: insert pair at point
           (progn
             (insert open close)
             (backward-char 1))
         ;; With mark: wrap region
         (if (> m p)
             (progn
               (insert open)
               (exchange-point-and-mark)
               (insert close)
               ;; (exchange-point-and-mark)
               )
           (progn
             (insert close)
             (exchange-point-and-mark)
             (insert open)
             (exchange-point-and-mark))))))))

(defun align-commas-in-region (start end)
  "Align all commas in the region between START and END."
  (interactive "r")
  (align-regexp start end ",\\(\\s-*\\)" 1 1 t))

(defun laluxx/monad-patch-file-kind (file)
  "Return the Monad patch kind for FILE.

Return `mpatch' for verified compact patches and `handoff' for
legacy handoff tar archives.  Return nil for unsupported files."
  (cond
   ((string-match-p "\\.mpatch\\'" file)
    'mpatch)
   ((string-match-p
     "\\.tar\\(?:\\.gz\\|\\.xz\\|\\.zst\\)?\\'"
     file)
    'handoff)
   (t nil)))


(defun laluxx/monad-find-repository-root (file)
  "Find the Monad repository root associated with FILE.

Walk upward from FILE's directory looking for Monad's executable
`make' driver and `CMakeLists.txt'."
  (locate-dominating-file
   (file-name-directory file)
   (lambda (dir)
     (let ((make-driver (expand-file-name "make" dir)))
       (and (file-regular-p make-driver)
            (file-executable-p make-driver)
            (file-exists-p
             (expand-file-name "CMakeLists.txt" dir)))))))


(defun laluxx/dired-apply-patch-at-point (arg)
  "Apply the Monad patch or handoff archive at point.

Supported inputs are:

    *.mpatch
        Monad compact verified patches.

    *.tar
    *.tar.gz
    *.tar.xz
    *.tar.zst
        Legacy Monad LLM handoff archives.

Both formats are deliberately passed through Monad's own verified
patch protocol:

    ./make patch FILE

With prefix ARG, perform validation only:

    ./make patch FILE --dry-run

The Monad repository root is found by walking upward from FILE and
looking for the executable `make' driver together with
`CMakeLists.txt'."
  (interactive "P")
  (let* ((file (file-truename (dired-get-file-for-visit)))
         (kind (laluxx/monad-patch-file-kind file)))

    (unless (file-regular-p file)
      (user-error "No regular file at point"))

    (unless kind
      (user-error
       "Not a Monad patch: expected .mpatch or .tar[.gz|.xz|.zst]"))

    (let ((root (laluxx/monad-find-repository-root file)))
      (unless root
        (user-error
         "Could not find Monad repository root above %s"
         (file-name-directory file)))

      (let* ((default-directory root)
             (make-driver (expand-file-name "make" root))
             (command
              (mapconcat
               #'shell-quote-argument
               (append
                (list make-driver "patch" file)
                (when arg '("--dry-run")))
               " "))
             (description
              (pcase kind
                ('mpatch "verified patch")
                ('handoff "handoff archive"))))

        (message "%s Monad %s: %s"
                 (if arg "Checking" "Applying")
                 description
                 (file-name-nondirectory file))

        (compilation-start
         command
         'compilation-mode
         (lambda (_)
           (format "*Monad %s%s*"
                   description
                   (if arg " dry-run" ""))))))))


(with-eval-after-load 'dired
  (define-key dired-mode-map
              (kbd "p")
              #'laluxx/dired-apply-patch-at-point))

(defun laluxx/blend (color1 color2 alpha)
  "Blend COLOR1 and COLOR2 with ALPHA (0.0-1.0)."
  (pcase-let* ((`(,r1 ,g1 ,b1) (color-name-to-rgb color1))
               (`(,r2 ,g2 ,b2) (color-name-to-rgb color2))
               (r (+ (* r1 alpha) (* r2 (- 1 alpha))))
               (g (+ (* g1 alpha) (* g2 (- 1 alpha))))
               (b (+ (* b1 alpha) (* b2 (- 1 alpha)))))
    (color-rgb-to-hex r g b 2)))

(defun laluxx/kill-parentheses-in-region (start end)
  "Delete all '(' and ')' characters within the region.
This version uses a direct scan to ensure all parentheses are removed
regardless of their nesting or syntax state."
  (interactive "r")
  (atomic-change-group
    (save-excursion
      (save-restriction
        (narrow-to-region start end)
        (goto-char (point-min))
        (while (re-search-forward "[()]" nil t)
          (replace-match ""))))))


(defun laluxx/kill-strings-in-region (start end)
  "Empty all strings within the region, leaving only \"\".
This version uses a manual syntax scan for maximum reliability and speed."
  (interactive "r")
  (atomic-change-group
    (save-excursion
      (let ((pos start))
        (while (< pos end)
          (let ((state (parse-partial-sexp pos end nil nil nil 'syntax-table)))
            ;; n-th 3 is non-nil if we are inside a string
            (if (nth 3 state)
                (let ((s-start (nth 8 state))
                      (s-end (condition-case nil
                                 (scan-sexps (nth 8 state) 1)
                               (error nil))))
                  (if (and s-end (<= s-end end))
                      (progn
                        (delete-region (1+ s-start) (1- s-end))
                        ;; Update end and pos because buffer length changed
                        (setq end (- end (- s-end s-start 2)))
                        (setq pos (1- s-end)))
                    (setq pos end))) ; Bail if string is unclosed
              (setq pos (point)))))))))

(defun laluxx/center-line-in-window ()
  "Center the text on the current line within the window width."
  (interactive)
  (let* ((window-width (window-width))
         (line-start (line-beginning-position))
         (line-end (line-end-position))
         (line-text (string-trim (buffer-substring line-start line-end)))
         (line-length (length line-text))
         (padding (max 0 (/ (- window-width line-length) 2))))
    (save-excursion
      (beginning-of-line)
      (delete-region line-start line-end)
      (insert (make-string padding ?\s) line-text))))

(defun laluxx/message-location ()
  (interactive)
  (let ((location (format "%s:%s:%s"
                          (buffer-file-name (current-buffer))
                          (line-number-at-pos)
                          (current-column))))
    (kill-new location)
    (message location)))

(defun laluxx/toggle-init-files ()
  "Toggle between user-init-file and early-init-file.
If in neither, or another file, default to user-init-file."
  (interactive)
  (let* ((early-init (expand-file-name "early-init.el" user-emacs-directory))
         ;; Standardize the path to handle symlinks or relative opens
         (current-path (when buffer-file-name (file-truename buffer-file-name)))
         (init-path (file-truename user-init-file))
         (early-path (file-truename early-init)))
    (cond
     ((string= current-path init-path)
      (find-file early-path))
     ((string= current-path early-path)
      (find-file init-path))
     (t (find-file init-path)))))


;;; Custom
(custom-set-variables
 ;; custom-set-variables was added by Custom.
 ;; If you edit it by hand, you could mess it up, so be careful.
 ;; Your init file should contain only one such instance.
 ;; If there is more than one, they won't work right.
 '(doom-modeline-workspace-name nil)
 '(ignored-local-variable-values '((encoding . utf-8)))
 '(package-selected-packages
   '(0x0 agda-lib-mode all-the-icons anzu auctex bicycle cider cloc
         cmake-mode consult-flycheck consult-hoogle corfu
         crystal-point deadgrep define-word diredfl doom-modeline dune
         eat eglot-luau eglot-typescript-preset elcord elfeed embark
         embark-consult erlang evil ewm fennel-mode frameshot
         geiser-guile gh-md glsl-mode gnu-apl-mode gptel
         gruber-darker-theme guru-mode helpful hl-todo idris-mode
         iedit jinx kaolin-themes ligature lispy llvm-ts-mode lsp-ui
         magit marginalia meson-mode midi-kbd mistty moody
         nano-modeline nerd-icons-corfu nerd-icons-dired nix-mode
         nlinum olivetti orderless org-bullets org-fragtog
         org-pdftools org-roam package-lint page-break-lines pomodoro
         qml-mode racket-mode rainbow-delimiters rainbow-mode ripgrep
         rust-mode shader-mode sml-mode solaire-mode super-save
         sweeprolog terraform-doc tidal treemacs ttl-mode tuareg
         typescript-mode typst-ts-mode unicode-math-input vertico
         vterm vundo zig-mode))
 '(safe-local-variable-values
   '((eval put 'test-js-eval 'common-lisp-indent-function 1)
     (eval put 'test-ps-js 'common-lisp-indent-function 1)
     (Package . Hemlock-Internals) (Log . hemlock.log)
     (eval and buffer-file-name
           (not (eq major-mode 'package-recipe-mode))
           (or (require 'package-recipe-mode nil t)
               (let ((load-path (cons "../package-build" load-path)))
                 (require 'package-recipe-mode nil t)))
           (package-recipe-mode)))))


;;;; Faces

(set-face-attribute 'variable-pitch nil
                    :family "IBM Plex Sans"
                    :height 1.0)

(custom-set-faces
 ;; custom-set-faces was added by Custom.
 ;; If you edit it by hand, you could mess it up, so be careful.
 ;; Your init file should contain only one such instance.
 ;; If there is more than one, they won't work right.
 '(diredfl-number ((t (:weight bold))))
 '(fixed-pitch-serif ((t (:family "Iosevka Comfy Wide Motion" :slant normal :weight black))))
 '(flymake-warning-echo ((t (:slant italic))))
 '(font-lock-function-name-face ((t (:weight black))))
 '(org-level-3 ((t (:inherit outline-3 :height 1.5))))
 '(org-level-4 ((t (:inherit outline-4 :height 1.4))))
 '(org-level-5 ((t (:inherit outline-5 :height 1.3))))
 '(org-level-6 ((t (:inherit outline-5 :height 1.2))))
 '(org-level-7 ((t (:inherit outline-5 :height 1.1)))))





(load-file (let ((coding-system-for-read 'utf-8))
                (shell-command-to-string "agda-mode locate")))

(load-file (let ((coding-system-for-read 'utf-8))
                (shell-command-to-string "agda --emacs-mode locate")))
