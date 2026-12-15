(import-macros {:virtual-desktops-script virtual-desktops-script
                :virtual-desktops-valid? virtual-desktops-valid?}
               :hyprlisp)

(local setup
       (virtual-desktops-script
        {:library "/tmp/plugin's path.so"
         :names ["main" "web"]
         :settings [[:cycleworkspaces 0]
                    [:rememberlayout :size]]
         :switch-prefix [:super :ctrl]
         :keys
         {:last #[s-TAB]
          :previous #[C-M-left]
          :next #[C-M-right]
          :move-last #[s-S-TAB]
          :move-previous #[s-C-left]
          :move-next #[s-C-right]
          :cycle-previous #[s-mouse-down]
          :cycle-next #[s-mouse-up]
          :reset #[s-C-R]}}))

(assert (string.find setup "plugin load '/tmp/plugin'\\''s path.so'" 1 true))
(assert (string.find setup "names '1:main, 2:web'" 1 true))
(assert (string.find setup "rememberlayout 'size'" 1 true))

(assert
 (not
  (virtual-desktops-valid?
   {:library "/tmp/virtual-desktops.so"
    :names ["main" "main"]})))

(assert
 (not
  (virtual-desktops-valid?
   {:library "/tmp/virtual-desktops.so"
    :names ["main"]
    :settings []
    :switch-prefix [:left]
    :keys {}})))

(assert
 (not
  (virtual-desktops-valid?
   {:library "/tmp/virtual-desktops.so"
    :names ["main"]
    :settings []
    :switch-prefix [:super]
    :keys {:last #[s-TAB]
           :previous #[s-TAB]}})))

(print "virtual desktop setup and navigation validation passed")
