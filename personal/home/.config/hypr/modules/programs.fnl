;; ╭──────────────────────────────────────────────────────────────────────────╮
;; │                                                                          │
;; │   P R O G R A M S                                                        │
;; │   default applications · consumed by other modules                       │
;; │                                                                          │
;; │   github.com/andreumassanet/impasto                                      │
;; │                                                                          │
;; ╰──────────────────────────────────────────────────────────────────────────╯

;; Original application choices override Impasto's Nautilus default.
{:terminal "kitty"
 :file_manager "dolphin"
 :browser "gtk-launch \"$(xdg-settings get default-web-browser)\""}
