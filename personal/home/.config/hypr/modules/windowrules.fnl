;; ╭──────────────────────────────────────────────────────────────────────────╮
;; │                                                                          │
;; │   W I N D O W R U L E S                                                  │
;; │   per-window and layer rules                                             │
;; │                                                                          │
;; │   github.com/andreumassanet/impasto                                      │
;; │                                                                          │
;; ╰──────────────────────────────────────────────────────────────────────────╯

;; https://wiki.hypr.land/Configuring/Basics/Window-Rules/

(hl.window_rule
 {:name "suppress-maximize-events"
  :match {:class ".*"}
  :suppress_event "maximize"})

(hl.window_rule
 {:name "fix-xwayland-drags"
  :match {:class "^$"
          :title "^$"
          :xwayland true
          :float true
          :fullscreen false
          :pin false}
  :no_focus true})

(hl.window_rule
 {:name "quickshell-settings"
  :match {:class "^(org\\.quickshell)$" :title "^(Settings)$"}
  :float true :center true :size [980 680]})

(hl.window_rule
 {:name "quickshell-keys"
  :match {:class "^(org\\.quickshell)$" :title "^(Keys)$"}
  :float true :center true :size [1240 820]})

(hl.window_rule
 {:name "imv-float"
  :match {:class "^(imv)$"}
  :float true :center true :size "monitor_w*0.7 monitor_h*0.7"})

(hl.window_rule
 {:name "satty-float"
  :match {:class "^(com\\.gabm\\.satty)$"}
  :float true :center true :size [1200 800]})

(hl.window_rule
 {:name "shell-terminal"
  :match {:class "^(impasto-packages|impasto-update)$"}
  :float true :center true :size [1000 620]})

;; Original Hyprland-run placement.
(hl.window_rule
 {:name "move-hyprland-run"
  :match {:class "hyprland-run"}
  :move "20 monitor_h-120"
  :float true})

(hl.window_rule
 {:name "xlispg-floater"
  :match {:class "^Xlispg$"}
  :float true
  :center true})

(hl.window_rule
 {:name "chromium-touchpad-scroll"
  :match {:class "^(google-chrome|chrome-.*|discord|code)$"}
  :scroll_touchpad 0.19})

(hl.window_rule
 {:name "matlab-main-tiling"
  :match {:class "^MATLAB R2025b Update.*$"
          :initial_title "^MATLAB$"}
  :tile true})

(hl.window_rule
 {:name "matlab-figures-float"
  :match {:class "^MATLAB R2025b Update.*$" :title "^Figures$"}
  :float true :center true})

(hl.window_rule
 {:name "matlab-opening-fix"
  :match {:class "^MATLAB R2025b Update.*$"
          :initial_title "^Opening...$"}
  :float true :center true})

(hl.window_rule
 {:name "matlab-addons-float"
  :match {:class "^MATLAB R2025b Update.*$"
          :title "^Add-On Explorer$"}
  :float true :center true :size [1000 800]})

(hl.window_rule
 {:name "aa-practices-float"
  :match {:class "^practice[0-9]+-Main$"
          :title "^Practice [0-9]+.*$"}
  :float true :center true})

(hl.layer_rule
 {:name "impasto-desktop-blur"
  :match {:namespace "^(impasto-desktop)$"}
  :blur true
  :ignore_alpha 0.12})
