;; ╭──────────────────────────────────────────────────────────────────────────╮
;; │                                                                          │
;; │   E N V                                                                  │
;; │   environment variables                                                  │
;; │                                                                          │
;; │   github.com/andreumassanet/impasto                                      │
;; │                                                                          │
;; ╰──────────────────────────────────────────────────────────────────────────╯

(import-macros {:env env} :lisp/hyprlisp)

;; Original cursor sizes.
(env "XCURSOR_SIZE" "24")
(env "HYPRCURSOR_SIZE" "44")

;; XOS's matching cursor themes and Qt palette integration.
(env "HYPRCURSOR_THEME" "xos-cursor")
(env "XCURSOR_THEME" "Bibata-Modern-Classic")
(env "QT_QPA_PLATFORMTHEME" "qt6ct")

(local home (os.getenv "HOME"))
(local config (or (os.getenv "XDG_CONFIG_HOME") (.. home "/.config")))

(fn user-dirs []
  (local dirs {})
  (local file (io.open (.. config "/user-dirs.dirs")))
  (when file
    (local contents (: file :read "*a"))
    (: file :close)
    (each [line (string.gmatch contents "[^\n]+")]
      (each [name value
             (string.gmatch line "^XDG_(%u+)_DIR=\"(.*)\"$")]
        (tset dirs name
              (string.gsub
               (string.gsub value
                            "^%$HOME(.*)$"
                            (fn [rest] (.. home rest)))
               "\\\\(.)"
               "%1")))))
  dirs)

;; Share the desktop's localized capture folders with XOS and hyprshot.
(local dirs (user-dirs))
(local captures
       (or (. dirs :SCREENSHOTS)
           (.. (or (. dirs :PICTURES) home) "/Screenshots")))
(local recordings
       (or (. dirs :SCREENCASTS)
           (.. (or (. dirs :VIDEOS) home) "/Screencasts")))
(local camera
       (or (. dirs :CAMERA)
           (.. (or (. dirs :PICTURES) home) "/Camera")))

(env "XOS_CAPTURES" captures)
(env "HYPRSHOT_DIR" captures)
(env "XOS_RECORDINGS" recordings)
(env "XOS_CAMERA" camera)
