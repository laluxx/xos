(import-macros {:defvar-keymap-bindings defvar-keymap-bindings
                :defvar-keymap defvar-keymap
                :defvar-keymap-valid? defvar-keymap-valid?
                :key-valid? key-valid?}
               :hyprlisp)

(local bindings
       (defvar-keymap-bindings global-map
         #[s-RET] (fn [] :terminal)
         #[s-S-F] (fn [] :next-column) {:locked true}
         #[C-M-left] (fn [] :previous-desktop)
         #[H-a] (fn [] :hyper)
         #[M-x] (fn [] :meta)
         #[C-x C-r] (fn [] :reload)))

(assert (= (# bindings) 6))
(assert (= (. (. bindings 1) 1) "SUPER + return"))
(assert (= (. (. bindings 2) 1) "SUPER + SHIFT + F"))
(assert (= (. (. bindings 3) 1) "CTRL + ALT + left"))
(assert (= (. (. bindings 4) 1) "MOD3 + a"))
(assert (= (. (. bindings 5) 1) "ALT + x"))
(assert (= (. (. bindings 6) 1) "CTRL + x, CTRL + r"))
(assert (. (. (. bindings 2) 3) :locked))

(local terminal-action (. (. bindings 1) 2))
(assert (= (terminal-action) :terminal))

(local global-bindings
       (defvar-keymap-bindings global-map
         #[audio-mute] (fn [] :mute)
         #[s-mouse-272] (fn [] :drag)))
(assert (= (. (. global-bindings 1) 1) "XF86AudioMute"))
(assert (= (. (. global-bindings 2) 1) "SUPER + mouse:272"))

(assert (key-valid? #[s-S-left]))
(assert (key-valid? #[C-x C-r]))
(assert (not (key-valid? #[s-s-left])))
(assert (key-valid? #[H-a]))
(assert (key-valid? #[M-x]))
(assert (not (key-valid? #["bad key"])))

(assert (defvar-keymap-valid? global-map
                               #[left] (fn [] :left)
                               #[right] (fn [] :right)
                               #[C-x C-r] (fn [] :reload)
                               #[C-x C-s] (fn [] :save)))
(assert (not (defvar-keymap-valid? global-map
                                      #[C-x] (fn [] :prefix)
                                      #[C-x C-r] (fn [] :nested))))
(assert (not (defvar-keymap-valid? global-map
                                      #[C-x C-r] (fn [] :first)
                                      #[C-x C-r] (fn [] :duplicate))))
(assert (not (defvar-keymap-valid? window-map
                                      #[C-x] (fn [] :local))))

(local binding-calls [])
(local submap-definitions {})
(local dispatched [])
(local actions [])
(local hl
       {:bind (fn [key dispatcher options]
                (table.insert binding-calls
                              {:key key
                               :dispatcher dispatcher
                               :options options}))
        :define_submap (fn [name callback]
                         (tset submap-definitions name callback))
        :dispatch (fn [dispatcher]
                    (table.insert dispatched dispatcher))
        :dsp {:submap (fn [name] {:submap name})}})

(defvar-keymap global-map
  #[C-x C-r] (fn [] (table.insert actions :reload)) {:locked true}
  #[C-x C-s] (fn [] (table.insert actions :save)))

(assert (= (# binding-calls) 1))
(assert (= (. (. binding-calls 1) :key) "CTRL + x"))
(local prefix-dispatcher (. (. binding-calls 1) :dispatcher))
(local submap (. submap-definitions (. prefix-dispatcher :submap)))
(assert submap)
(submap)
(assert (= (# binding-calls) 4))
(assert (= (. (. binding-calls 2) :key) "CTRL + r"))
(assert (. (. (. binding-calls 2) :options) :locked))
(assert (= (. (. binding-calls 3) :key) "CTRL + s"))
(assert (= (. (. binding-calls 4) :key) "escape"))

(local reload-handler (. (. binding-calls 2) :dispatcher))
(local save-handler (. (. binding-calls 3) :dispatcher))
(reload-handler)
(save-handler)
(assert (= (# actions) 2))
(assert (= (. actions 1) :reload))
(assert (= (. actions 2) :save))
(assert (= (# dispatched) 2))
(assert (= (. (. dispatched 1) :submap) "reset"))
(assert (= (. (. dispatched 2) :submap) "reset"))

(local increment #(+ $ 1))
(assert (= (increment 3) 4))

(print "key reader, keymap validation, sequences, and submap lowering passed")
