(import-macros {:animations animations
                :animations-valid? animations-valid?}
               :hyprlisp)

(assert
 (animations-valid?
  {:curves {:ease [[0.2 0.3] [0.8 1]]}
   :defaults {:enabled true :speed 6 :bezier :ease}
   :leaves {:global {:speed 10 :bezier :default}
            :windows {}
            :windowsIn {:speed 4 :style "popin 80%"}}}))

(assert
 (animations-valid?
  {:leaves {:fade {:enabled false}}}))

(assert
 (not
  (animations-valid?
   {:curves {:ease [[0.2 0.3] [0.8 1]]}
    :leaves {:windows {:speed 5 :bezier :missing}}})))

(assert
 (not
  (animations-valid?
   {:curves {:ease [[0.2] [0.8 1]]}
    :leaves {:windows {:speed 5 :bezier :ease}}})))

(assert
 (not
  (animations-valid?
   {:leaves {"bad leaf" {:speed 5 :bezier :default}}})))

(assert
 (not
  (animations-valid?
   {:leaves {:madeUpLeaf {:speed 5 :bezier :default}}})))

(assert
 (not
  (animations-valid?
   {:leaves {:windows {:speed -1 :bezier :default}}})))

(assert
 (not
  (animations-valid?
   {:leaves {:windows {:speed 5 :bezier :default :curve :default}}})))

(local curves [])
(local leaves [])
(local hl
       {:curve (fn [name settings]
                 (table.insert curves {:name name :settings settings}))
        :animation (fn [settings]
                     (table.insert leaves settings))})

(animations
 {:curves {:ease [[0.2 0.3] [0.8 1]]}
  :defaults {:enabled true :speed 6 :bezier :ease}
  :leaves {:global {:speed 10 :bezier :default}
           :windows {}
           :windowsIn {:speed 4 :style "popin 80%"}}})

(animations {:leaves {:fade {:enabled false}}})

(assert (= (# curves) 1))
(assert (= (. (. curves 1) :name) "ease"))
(local curve-settings (. (. curves 1) :settings))
(assert (= (. curve-settings :type) "bezier"))
(local ease-start (. (. curve-settings :points) 1))
(assert (= (. ease-start 1) 0.2))
(assert (= (. ease-start 2) 0.3))
(local ease-end (. (. curve-settings :points) 2))
(assert (= (. ease-end 1) 0.8))
(assert (= (. ease-end 2) 1))

(assert (= (# leaves) 4))
(local global-settings (. leaves 1))
(assert (= (. global-settings :leaf) "global"))
(assert (= (. global-settings :enabled) true))
(assert (= (. global-settings :speed) 10))
(assert (= (. global-settings :bezier) "default"))

(local windows (. leaves 2))
(assert (= (. windows :leaf) "windows"))
(assert (= (. windows :speed) 6))
(assert (= (. windows :bezier) "ease"))

(local windows-in (. leaves 3))
(assert (= (. windows-in :leaf) "windowsIn"))
(assert (= (. windows-in :speed) 4))
(assert (= (. windows-in :bezier) "ease"))
(assert (= (. windows-in :style) "popin 80%"))

(local disabled (. leaves 4))
(assert (= (. disabled :leaf) "fade"))
(assert (= (. disabled :enabled) false))
(assert (= (. disabled :speed) nil))
(assert (= (. disabled :bezier) nil))

(print "animation blocks, defaults, curve references, and validation passed")
