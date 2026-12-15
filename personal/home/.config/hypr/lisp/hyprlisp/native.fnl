;; -*- mode: fennel; -*-
;; Package: hyprlisp.native
;; Compile-time wrappers for the optional HyprLisp native plugin.
;; Native calls are available under hl.plugin.hyprlisp_native after loading
;; build/hyprlisp-native.so with hl.plugin.load.
;;
;; (native-hyprland-version)
;; (native-functions "CCompositor")
;; (native-hyprctl "activeworkspace" "" "j")

(fn native-hyprctl-spec [command argument-count]
  (assert (and (= (type command) "string") (> (# command) 0))
          "native-hyprctl needs a non-empty command string")
  (assert (<= argument-count 2)
          "native-hyprctl accepts optional args and format strings")
  true)

(fn native-hyprctl [command & arguments]
  (native-hyprctl-spec command (# arguments))
  (local target (sym "hl.plugin.hyprlisp_native.invoke_hyprctl"))
  (if (next arguments)
      (list target command (unpack arguments))
      (list target command)))

(fn native-hyprctl-valid? [command & arguments]
  (local valid
         (pcall (fn [] (native-hyprctl-spec command (# arguments)))))
  valid)

(fn native-functions [name]
  (assert (and (= (type name) "string") (> (# name) 0))
          "native-functions needs a non-empty symbol name")
  (local target (sym "hl.plugin.hyprlisp_native.find_functions"))
  (list target name))

(fn native-functions-valid? [name]
  (and (= (type name) "string") (> (# name) 0)))

(fn native-hyprland-version []
  `(hl.plugin.hyprlisp_native.version))

{:native-hyprctl native-hyprctl
 :native-hyprctl-valid? native-hyprctl-valid?
 :native-functions native-functions
 :native-functions-valid? native-functions-valid?
 :native-hyprland-version native-hyprland-version}
