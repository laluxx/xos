;; ╭──────────────────────────────────────────────────────────────────────────╮
;; │                                                                          │
;; │   A N I M A T I O N S                                                    │
;; │   animations · personal curves and durations                             │
;; │                                                                          │
;; │   github.com/andreumassanet/impasto                                      │
;; │                                                                          │
;; ╰──────────────────────────────────────────────────────────────────────────╯

;; The config owns the default animation preset. CompositorService only pushes
;; a shell preset when one is picked in the settings, so startup and reload
;; leave these values alone instead of racing them with a one-second timer.
(import-macros {:animations animations} :lisp/hyprlisp)

(animations
 {:curves
  {:easeOutQuint [[0.23 1] [0.32 1]]
   :easeInOutCubic [[0.65 0.05] [0.36 1]]
   :linear [[0 0] [1 1]]
   :almostLinear [[0.5 0.5] [0.75 1]]
   :quick [[0.15 0] [0.1 1]]}
  :defaults {:enabled true}
  :leaves
  {:global {:speed 10 :bezier :default}
   :border {:speed 5.39 :bezier :easeOutQuint}
   :windows {:speed 4.79 :bezier :easeOutQuint}
   :windowsIn {:speed 4.1 :bezier :easeOutQuint :style "popin 87%"}
   :windowsOut {:speed 1.49 :bezier :linear :style "popin 87%"}
   :fadeIn {:speed 1.73 :bezier :almostLinear}
   :fadeOut {:speed 1.46 :bezier :almostLinear}
   :fade {:speed 3.03 :bezier :quick}
   :layers {:speed 3.81 :bezier :easeOutQuint}
   :layersIn {:speed 4 :bezier :easeOutQuint :style "fade"}
   :layersOut {:speed 1.5 :bezier :linear :style "fade"}
   :fadeLayersIn {:speed 1.79 :bezier :almostLinear}
   :fadeLayersOut {:speed 1.39 :bezier :almostLinear}
   :workspaces {:speed 6 :bezier :easeOutQuint :style "slidevert"}
   :workspacesIn {:speed 6 :bezier :easeOutQuint :style "slidevert"}
   :workspacesOut {:speed 6 :bezier :easeOutQuint :style "slidevert"}
   :zoomFactor {:speed 7 :bezier :quick}}})
