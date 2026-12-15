;; ╭──────────────────────────────────────────────────────────────────────────╮
;; │                                                                          │
;; │   M O N I T O R S                                                        │
;; │   displays · resolution and layout                                       │
;; │                                                                          │
;; │   github.com/andreumassanet/impasto                                      │
;; │                                                                          │
;; ╰──────────────────────────────────────────────────────────────────────────╯

;; https://wiki.hypr.land/Configuring/Basics/Monitors/
;; Keep the original DP-2 profile rather than Impasto's automatic monitor.
(hl.monitor
 {:output "DP-2"
  :mode "2560x1440@144"
  ;; :mode "5120x1440@144"
  :position "0x0"
  :scale 1})
