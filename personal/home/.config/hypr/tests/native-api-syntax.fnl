(import-macros {:native-hyprctl-valid? native-hyprctl-valid?
                :native-functions-valid? native-functions-valid?}
               :hyprlisp.native)

(assert (native-hyprctl-valid? "version"))
(assert (native-hyprctl-valid? "activeworkspace" "" "j"))
(assert (not (native-hyprctl-valid? "")))
(assert (not (native-hyprctl-valid? "version" "" "" "extra")))
(assert (native-functions-valid? "CCompositor"))
(assert (not (native-functions-valid? "")))
(assert (not (native-functions-valid? 42)))

(print "HyprLisp native API syntax validation passed")
