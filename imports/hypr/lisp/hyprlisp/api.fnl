;; -*- mode: fennel; -*-
;; Package: hyprlisp.api
;; Fennel syntax for Hyprland's Lua query, event, timer, and dispatch APIs.
;; The native `hl` namespace remains available for APIs not listed here.
;;
;; (query :active-window)
;; (query :window selector)
;; (query :devices)
;; (on-event :window/update-state (fn [window state] ...))
;; (config-value "general.layout")
;; (config-set! "general.gaps_in" 0)
;; (timer :repeat 1000 (fn [] ...))
;; (notify {:text "Workspace changed" :timeout 3000})
;; (object-call :notification/set-text notice "Changed")
;; (plugin-load "/path/to/plugin.so")
;; (reload-config)
;; (api-leaves)            ; every live hl.* leaf, including plugin namespaces
;; (show-api-leaves)       ; print those leaf paths

(local query-endpoints
       {:config {:function "get_config" :min 1 :max 1}
        :active-window {:function "get_active_window" :min 0 :max 0}
        :windows {:function "get_windows" :min 0 :max 1}
        :window {:function "get_window" :min 1 :max 1}
        :urgent-window {:function "get_urgent_window" :min 0 :max 0}
        :workspaces {:function "get_workspaces" :min 0 :max 0}
        :workspace {:function "get_workspace" :min 1 :max 1}
        :active-workspace {:function "get_active_workspace" :min 0 :max 1}
        :active-special-workspace {:function "get_active_special_workspace" :min 0 :max 1}
        :monitors {:function "get_monitors" :min 0 :max 1}
        :monitor {:function "get_monitor" :min 1 :max 1}
        :active-monitor {:function "get_active_monitor" :min 0 :max 0}
        :monitor-at {:function "get_monitor_at" :min 1 :max 2}
        :monitor-at-cursor {:function "get_monitor_at_cursor" :min 0 :max 0}
        :cursor-position {:function "get_cursor_pos" :min 0 :max 0}
        :last-window {:function "get_last_window" :min 0 :max 0}
        :last-workspace {:function "get_last_workspace" :min 0 :max 1}
        :layers {:function "get_layers" :min 0 :max 1}
        :workspace-windows {:function "get_workspace_windows" :min 1 :max 1}
        :current-submap {:function "get_current_submap" :min 0 :max 0}
        :version {:function "version" :min 0 :max 0}
        :loaded-plugins {:function "get_loaded_plugins" :min 0 :max 0}
        :key-down {:function "is_key_down" :min 1 :max 1}
        ;; Added in Hyprland 0.57.
        :devices {:function "get_devices" :min 0 :max 0}})

(fn query-spec [endpoint argument-count]
  (assert (= (type endpoint) "string")
          "query endpoint must be a literal name")
  (local spec (. query-endpoints endpoint))
  (assert spec (.. "unknown Hyprland query: :" endpoint))
  (assert (<= (. spec :min) argument-count (. spec :max))
          (.. "query :" endpoint " expects "
              (if (= (. spec :min) (. spec :max))
                  (tostring (. spec :min))
                  (.. (tostring (. spec :min)) " or "
                      (tostring (. spec :max)))
                  )
              " argument(s), got " (tostring argument-count)))
  spec)

(fn query [endpoint & arguments]
  (local spec (query-spec endpoint (# arguments)))
  (local target (sym (.. "hl." (. spec :function))))
  (if (next arguments)
      (list target (unpack arguments))
      (list target)))

(fn query-valid? [endpoint & arguments]
  (local valid
         (pcall (fn [] (query-spec endpoint (# arguments)))))
  valid)

(fn config-value [option]
  (query :config option))

(fn config-set! [option value]
  (assert (= (type option) "string")
          "config-set! expects a literal config path string")
  `(do
     (local config-options# {})
     (tset config-options# ,option ,value)
     (hl.config config-options#)))

(local object-methods
       {:notification/dismiss {:field :dismiss :min 0 :max 0}
        :notification/get-color {:field :get_color :min 0 :max 0}
        :notification/get-elapsed {:field :get_elapsed :min 0 :max 0}
        :notification/get-elapsed-since-creation
        {:field :get_elapsed_since_creation :min 0 :max 0}
        :notification/get-font-size {:field :get_font_size :min 0 :max 0}
        :notification/get-icon {:field :get_icon :min 0 :max 0}
        :notification/get-text {:field :get_text :min 0 :max 0}
        :notification/get-timeout {:field :get_timeout :min 0 :max 0}
        :notification/is-alive {:field :is_alive :min 0 :max 0}
        :notification/is-paused {:field :is_paused :min 0 :max 0}
        :notification/pause {:field :pause :min 0 :max 0}
        :notification/resume {:field :resume :min 0 :max 0}
        :notification/set-color {:field :set_color :min 1 :max 1}
        :notification/set-font-size {:field :set_font_size :min 1 :max 1}
        :notification/set-icon {:field :set_icon :min 1 :max 1}
        :notification/set-paused {:field :set_paused :min 1 :max 1}
        :notification/set-text {:field :set_text :min 1 :max 1}
        :notification/set-timeout {:field :set_timeout :min 1 :max 1}
        :timer/is-enabled {:field :is_enabled :min 0 :max 0}
        :timer/set-enabled {:field :set_enabled :min 1 :max 1}
        :timer/set-timeout {:field :set_timeout :min 1 :max 1}
        :event-subscription/is-active {:field :is_active :min 0 :max 0}
        :event-subscription/remove {:field :remove :min 0 :max 0}
        :keybind/is-enabled {:field :is_enabled :min 0 :max 0}
        :keybind/set-enabled {:field :set_enabled :min 1 :max 1}
        :keybind/remove {:field :remove :min 0 :max 0}
        :keybind/unbind {:field :unbind :min 0 :max 0}
        :rule/is-enabled {:field :is_enabled :min 0 :max 0}
        :rule/set-enabled {:field :set_enabled :min 1 :max 1}
        :monitor/set-special-workspace {:field :set_special_workspace}
        :monitor/set-workspace {:field :set_workspace}
        :workspace/get-groups {:field :get_groups}
        :workspace/get-windows {:field :get_windows}
        :group/add {:field :add :min 1 :max 2}
        :group/remove {:field :remove :min 1 :max 1}
        :layout-target/place {:field :place :min 1 :max 1}
        :layout-target/set-box {:field :set_box :min 1 :max 1}
        :layout-context/grid-cell {:field :grid_cell :min 2 :max 3}
        :layout-context/column {:field :column :min 2 :max 2}
        :layout-context/row {:field :row :min 2 :max 2}
        :layout-context/split {:field :split :min 3 :max 3}})

(fn object-method-spec [method argument-count]
  (assert (= (type method) "string")
          "object-call needs a namespaced method keyword")
  (local spec (. object-methods method))
  (assert spec (.. "unknown Hyprland object method: :" method))
  (when (. spec :min)
    (assert (<= (. spec :min) argument-count (. spec :max))
            (.. ":" method " expects "
                (if (= (. spec :min) (. spec :max))
                    (tostring (. spec :min))
                    (.. (tostring (. spec :min)) " through "
                        (tostring (. spec :max)))
                    )
                " argument(s), got " (tostring argument-count))))
  spec)

(fn object-call [method object & arguments]
  (local spec (object-method-spec method (# arguments)))
  `(: ,object ,(. spec :field) ,(unpack arguments)))

(fn object-call-valid? [method & arguments]
  (local valid
         (pcall (fn [] (object-method-spec method (# arguments)))))
  valid)

(fn event-name [event]
  (assert (and (= (type event) "string") (> (# event) 0))
          "event name must be a non-empty string or namespaced keyword")
  (if (string.find event "/" 1 true)
      (do
        (assert (and (string.match event "^[%a][%w_-]*/[%w_/-]*$")
                     (not (string.match event "/$"))
                     (not (string.find event "//" 1 true)))
                (.. "invalid namespaced Hyprland event: " event))
        (local dotted (string.gsub event "/" "."))
        (local canonical (string.gsub dotted "-" "_"))
        (assert (not (string.find canonical ".." 1 true))
                (.. "invalid namespaced Hyprland event: " event))
        canonical)
      event))

(fn event-name-valid? [event]
  (local valid (pcall (fn [] (event-name event))))
  valid)

(fn on-event [event callback]
  `(hl.on ,(event-name event) ,callback))

(fn dispatch [action]
  `(hl.dispatch ,action))

(fn plugin-load [& arguments]
  (assert (next arguments) "plugin-load needs plugin.load arguments")
  (local target (sym "hl.plugin.load"))
  (list target (unpack arguments)))

(fn notify [& options]
  (assert (<= (# options) 1)
          "notify accepts at most one notification options map")
  (if (next options)
      `(hl.notification.create ,(unpack options))
      `(hl.notification.create)))

(fn notifications []
  `(hl.notification.get))

(fn notification-dismiss! [notification]
  (object-call :notification/dismiss notification))

(fn notification-alive? [notification]
  (object-call :notification/is-alive notification))

(fn notification-paused? [notification]
  (object-call :notification/is-paused notification))

(fn notification-pause! [notification paused]
  (object-call :notification/set-paused notification paused))

(fn notification-resume! [notification]
  (object-call :notification/resume notification))

(fn notification-text [notification]
  (object-call :notification/get-text notification))

(fn notification-set-text! [notification text]
  (object-call :notification/set-text notification text))

(fn event-subscription-active? [subscription]
  (object-call :event-subscription/is-active subscription))

(fn event-subscription-remove! [subscription]
  (object-call :event-subscription/remove subscription))

(local timer-types {:repeat true :oneshot true})

(fn timer-options [kind timeout]
  (assert (= (type kind) "string")
          "timer type must be :repeat or :oneshot")
  (local normalized (string.gsub kind "^:" ""))
  (assert (. timer-types normalized)
          "timer type must be :repeat or :oneshot")
  (assert (or (= (type timeout) "number")
              (= (type timeout) "table"))
          "timer timeout must be a numeric millisecond value or expression")
  (when (= (type timeout) "number")
    (assert (> timeout 0) "timer timeout must be positive"))
  normalized)

(fn timer [kind timeout callback]
  (assert (not (= callback nil)) "timer needs a callback")
  (local normalized (timer-options kind timeout))
  `(hl.timer ,callback {:timeout ,timeout :type ,normalized}))

(fn timer-valid? [kind timeout]
  (local valid (pcall (fn [] (timer-options kind timeout))))
  valid)

(fn timer-enable! [timer-handle enabled]
  (assert (or (= (type enabled) "boolean")
              (= (type enabled) "table"))
          "timer-enable! expects a boolean or expression")
  (object-call :timer/set-enabled timer-handle enabled))

(fn timer-set-timeout! [timer-handle timeout]
  (assert (or (= (type timeout) "number")
              (= (type timeout) "table"))
          "timer-set-timeout! expects a millisecond value or expression")
  (when (= (type timeout) "number")
    (assert (and (>= timeout 1) (= timeout (math.floor timeout)))
            "timer timeout must be a positive integer"))
  (object-call :timer/set-timeout timer-handle timeout))

(fn timer-enabled? [timer-handle]
  (object-call :timer/is-enabled timer-handle))

(fn reload-config []
  `(hl.reload_config))

(fn refresh-properties []
  `(hl.exec_scheduled_prop_refresh_immediately))

;; Enumerate every leaf under a live Hyprland API table. This keeps the whole
;; `hl` namespace introspectable from HyprLisp without hand-maintaining a
;; separate list of every function and plugin namespace.
;;
;; (api-leaves)            ; all hl.* leaf paths
;; (api-leaves hl.dsp)     ; only the dispatcher subtree
;; (show-api-leaves)       ; print all hl.* leaf paths
(fn leaf-walker [root prefix]
  `(let [out# []
         seen# {}]
     (var walk# nil)
     (set walk#
          (fn [path# value# depth#]
            (when (<= depth# 16)
              (if (= (type value#) "table")
                  (if (. seen# value#)
                      (table.insert out# (.. path# " <cycle>"))
                      (do
                        (tset seen# value# true)
                        (local keys# [])
                        (var key-count# 0)
                        (each [key# (pairs value#)]
                          (table.insert keys# key#)
                          (set key-count# (+ key-count# 1)))
                        (table.sort
                         keys#
                         (fn [left# right#]
                           (< (tostring left#) (tostring right#))))
                        (when (= key-count# 0)
                          (table.insert out# (.. path# " {}")))
                        (each [_# key# (ipairs keys#)]
                          (walk# (.. path# "." (tostring key#))
                                 (. value# key#)
                                 (+ depth# 1)))))
                  (table.insert out# (.. path# " <" (type value#) ">"))))))
     (walk# ,prefix ,root 0)
     out#))

(fn api-leaves [?root ?prefix]
  (leaf-walker (or ?root (sym "hl")) (or ?prefix "hl")))

(fn show-api-leaves [?root ?prefix]
  `(each [_# path# (ipairs ,(api-leaves ?root ?prefix))]
     (print path#)))

{:query query
 :query-valid? query-valid?
 :config-value config-value
 :config-set! config-set!
 :object-call object-call
 :object-call-valid? object-call-valid?
 :event-name event-name
 :event-name-valid? event-name-valid?
 :on-event on-event
 :dispatch dispatch
 :plugin-load plugin-load
 :notify notify
 :notifications notifications
 :notification-dismiss! notification-dismiss!
 :notification-alive? notification-alive?
 :notification-paused? notification-paused?
 :notification-pause! notification-pause!
 :notification-resume! notification-resume!
 :notification-text notification-text
 :notification-set-text! notification-set-text!
 :event-subscription-active? event-subscription-active?
 :event-subscription-remove! event-subscription-remove!
 :timer timer
 :timer-valid? timer-valid?
 :timer-enable! timer-enable!
 :timer-set-timeout! timer-set-timeout!
 :timer-enabled? timer-enabled?
 :reload-config reload-config
 :refresh-properties refresh-properties
 :api-leaves api-leaves
 :show-api-leaves show-api-leaves}
