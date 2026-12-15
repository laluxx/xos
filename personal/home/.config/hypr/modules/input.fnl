;; ╭──────────────────────────────────────────────────────────────────────────╮
;; │                                                                          │
;; │   I N P U T                                                              │
;; │   keyboard, mouse and touchpad                                           │
;; │                                                                          │
;; │   github.com/andreumassanet/impasto                                      │
;; │                                                                          │
;; ╰──────────────────────────────────────────────────────────────────────────╯

;; Keep the original keyboard repeat, touchpad direction, and plugin tuning.
(import-macros {:plugin-settings plugin-settings} :lisp/hyprlisp)

(hl.config
 {:input {:kb_layout "us"
          :kb_variant ""
          :kb_model ""
          :kb_options ""
          :kb_rules ""
          :follow_mouse 1
          :sensitivity 0
          :repeat_rate 60
          :repeat_delay 160
          :touchpad {:natural_scroll false
                     :scroll_factor 1.0}
          :accel_profile "flat"}
  :cursor {:inactive_timeout 5}})

(plugin-settings :hyprscrolling
 {:column_width 0.5
  :fullscreen_on_one_column false
  :focus_fit_method 0})

;; Rotate continuously with cursor movement; shake-to-find is a separate effect.
(plugin-settings :dynamic_cursors
 {:enabled true
  :mode "rotate"
  :threshold 0
  :rotate {:length 20
           :offset 20.0}
  :tilt {:limit 5000
         :activation "negative_quadratic"
         :window 100}
  :stretch {:limit 3000
            :activation "quadratic"
            :window 100}
  :shake {:enabled false
          :threshold 6.0
          :base 4.0
          :speed 4.0
          :influence 0.0
          :limit 0.0
          :timeout 2000
          :effects false
          :ipc false}
  :hyprcursor {:nearest 1
               :enabled true
               :resolution -1
               :fallback "clientside"}})

;; Shape rules are a plugin API call, not a dynamic_cursors config key.
(when (and (. hl.plugin :dynamic_cursors)
           (. (. hl.plugin :dynamic_cursors) :shape_rule))
  (hl.plugin.dynamic_cursors.shape_rule
   {:shape "text" :rotate {:offset 90.0}}))

(hl.gesture {:fingers 3 :direction "horizontal" :action "workspace"})
(hl.device {:name "epic-mouse-v1" :sensitivity -0.5})
