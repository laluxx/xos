;; ╭──────────────────────────────────────────────────────────────────────────╮
;; │                                                                          │
;; │   L O O K                                                                │
;; │   appearance · gaps, borders, blur, layouts                              │
;; │                                                                          │
;; │   github.com/andreumassanet/impasto                                      │
;; │                                                                          │
;; ╰──────────────────────────────────────────────────────────────────────────╯

;; Personal values win where the original configuration and Impasto differ.
(hl.config
 {:general
  {:gaps_in 5
   :gaps_out 20
   :border_size 0
   :col
   {:active_border {:colors ["rgba(77CFF3ee)" "rgba(EAA7F7ee)"]
                    :angle 180}
    :inactive_border "rgba(595959aa)"}
   :resize_on_border false
   :allow_tearing false
   :layout "dwindle"
   :snap {:enabled true
          :window_gap 14
          :monitor_gap 18
          :border_overlap false}}

  :render {:cm_auto_hdr 0}

  :decoration
  {:rounding 10
   :rounding_power 2
   :active_opacity 1.0
   :inactive_opacity 1.0
   :shadow
   {:enabled true
    :range 4
    :render_power 3
    :color "rgba(1a1a1aee)"}
   :blur {:enabled true
          :size 3
          :passes 1
          :vibrancy 0.1696
          :ignore_opacity true
          :new_optimizations true
          :xray true}}

  :dwindle {:preserve_split true}
  :master {:new_status "master"}
  :scrolling {:fullscreen_on_one_column true}
  :misc {:force_default_wallpaper -1
         :disable_hyprland_logo false
         :focus_on_activate true}
  :layers {:allow_new_top_layers_over_existing_fullscreen true}
  :ecosystem {:no_update_news true
              :no_donation_nag true}})

;; The optional refractive plugin is ignored until it has loaded.
(when (. hl.plugin :hyprglass)
  (hl.plugin.hyprglass.config
   {:enabled false
    :blur_strength 0.7
    :refraction_strength 1.0
    :chromatic_aberration 0.6
    :fresnel_strength 1.0
    :specular_strength 1.0
    :edge_thickness 0.10
    :lens_distortion 0.3
    :tint_color 0x8899aa11
    :dark {:brightness 1.0
           :contrast 1.0
           :saturation 0.9
           :adaptive_dim 0.0}}))
