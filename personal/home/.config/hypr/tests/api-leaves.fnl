(import-macros {:api-leaves api-leaves
                :show-api-leaves show-api-leaves}
               :lisp/hyprlisp.api)

;; The macro must walk public functions and namespace tables, sort them, and
;; stop cleanly on cycles.
(local tree
       {:m "text"
        :z {:b 2 :a true}
        :empty {}})

(local paths (api-leaves tree "tree"))
(assert (= (type paths) "table"))
(assert (= (# paths) 4))
(assert (= (. paths 1) "tree.empty {}"))
(assert (= (. paths 2) "tree.m <string>"))
(assert (= (. paths 3) "tree.z.a <boolean>"))
(assert (= (. paths 4) "tree.z.b <number>"))

(local cyclic {:name "root"})
(tset cyclic :self cyclic)
(local cycle-paths (api-leaves cyclic "cyclic"))
(assert (= (# cycle-paths) 2))
(assert (= (. cycle-paths 1) "cyclic.name <string>"))
(assert (= (. cycle-paths 2) "cyclic.self <cycle>"))

(local subtree (api-leaves tree.z "sub"))
(assert (= (# subtree) 2))
(assert (= (. subtree 1) "sub.a <boolean>"))
(assert (= (. subtree 2) "sub.b <number>"))

(show-api-leaves {:only 1} "fake")

;; Verify the live inventory sees the running compositor's own API, including
;; namespaces nested below `hl.dsp`.
(local pipe (io.popen "fennel scripts/hl-leaves.fnl" "r"))
(assert pipe "could not run scripts/hl-leaves.fnl")
(local output (pipe:read "*a"))
(local ok (pipe:close))
(assert ok (.. "scripts/hl-leaves.fnl failed:\n" output))
(each [_ leaf
       (ipairs ["hl.monitor <function>"
                "hl.get_devices <function>"
                "hl.dsp.window.move <function>"
                "hl.layout.register <function>"
                "hl.notification.create <function>"])]
  (assert (string.find output leaf 1 true)
          (.. "live API inventory is missing " leaf)))

(print "Hyprland API leaf inventory validation passed")
