(import-macros {:query-valid? query-valid?
                :event-name event-name
                :event-name-valid? event-name-valid?
                :timer-valid? timer-valid?
                :object-call-valid? object-call-valid?}
               :hyprlisp.api)

;; Query arities reject malformed config-time calls but preserve selector inputs.
(assert (query-valid? :active-window))
(assert (query-valid? :window {:address "0x123"}))
(assert (query-valid? :windows {:class "firefox"}))
(assert (query-valid? :monitors))
(assert (query-valid? :monitors {:all true}))
(assert (query-valid? :active-workspace "DP-2"))
(assert (query-valid? :active-special-workspace "DP-2"))
(assert (query-valid? :last-workspace "DP-2"))
(assert (query-valid? :layers {:namespace "quickshell"}))
(assert (query-valid? :monitor-at 100 100))
(assert (query-valid? :devices))
(assert (query-valid? :key-down "a"))
(assert (not (query-valid? :window)))
(assert (not (query-valid? :devices nil)))
(assert (not (query-valid? :monitors {} {})))
(assert (not (query-valid? :monitor-at 1 2 3)))
(assert (not (query-valid? :layers {} {})))
(assert (not (query-valid? :unknown-endpoint)))

;; Timer modes follow the installed HL.TimerOptions stub; literal timeouts
;; must be positive while computed timeout expressions remain available.
(assert (timer-valid? :repeat 1000))
(assert (timer-valid? :oneshot 50))
(assert (timer-valid? :repeat (* 60 1000)))
(assert (not (timer-valid? :timeout 50)))
(assert (not (timer-valid? :once 1000)))
(assert (not (timer-valid? :repeat 0)))
(assert (not (timer-valid? :timeout -1)))
(assert (not (timer-valid? :repeat "1000")))

;; Object methods use namespaced Lisp keywords, validate known arities, and
;; retain variable arity only where the Hyprland stubs do not specify one.
(assert (object-call-valid? :notification/set-text "changed"))
(assert (object-call-valid? :notification/get-elapsed))
(assert (object-call-valid? :timer/set-timeout 1000))
(assert (object-call-valid? :group/add {} 1))
(assert (object-call-valid? :monitor/set-workspace "DP-2"))
(assert (not (object-call-valid? :notification/set-text)))
(assert (not (object-call-valid? :notification/get-text "extra")))
(assert (not (object-call-valid? :not-a-method)))

;; Namespaced Fennel keywords map Emacs-like event words to Hyprland's event IDs.
(assert (= (event-name :config/unload) "config.unload"))
(assert (= (event-name :window/minimize) "window.minimize"))
(assert (= (event-name :window/update-state) "window.update_state"))
(assert (= (event-name :input/keyboard/key) "input.keyboard.key"))
(assert (= (event-name "plugin.custom-event") "plugin.custom-event"))
(assert (event-name-valid? :window/update-state))
(assert (not (event-name-valid? "window//minimize")))
(assert (not (event-name-valid? "window/")))

(print "Hyprland Lua API syntax validation passed")
