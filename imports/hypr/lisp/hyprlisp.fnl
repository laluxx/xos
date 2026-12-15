;; -*- mode: fennel; -*-
;; Package: hyprlisp
;; HyprLisp is a small compile-time language over Quickshell's Hyprland API.
;; Public macros are collected in the export table at the end of this module.
;; Keep the dispatcher escape hatch so new Hyprland actions need no new macro.
;; `bind-handle` returns a managed single-stroke bind; `register-layout`
;; exposes Hyprland's custom layout provider interface.
;; `exec` accepts an optional command-rules map; `plugin-load` and
;; `object-call` expose Lua APIs whose native signatures are intentionally open.
(fn defun [name args & body]
  (assert (next body) "defun needs a body")
  `(fn ,name ,args ,(unpack body)))

(fn defconst [name value]
  `(local ,name ,value))

(fn monitor [settings]
  `(hl.monitor ,settings))

(fn settings [options]
  `(hl.config ,options))

(fn env [name value]
  `(hl.env ,name ,value))

(fn on [event callback]
  `(hl.on ,event ,callback))

(fn autostart [& commands]
  (assert (next commands) "autostart needs at least one command")
  (local body [])
  (each [_ command (ipairs commands)]
    (table.insert body `(hl.exec_cmd ,command)))
  `(hl.on "hyprland.start" (fn [] ,(unpack body))))

(fn exec [command & rules]
  (assert (<= (# rules) 1)
          "exec accepts at most one command-rules map")
  (if (next rules)
      `(hl.exec_cmd ,command ,(unpack rules))
      `(hl.exec_cmd ,command)))

(fn plugin-settings [name options]
  `(when (. hl.plugin ,name)
     (hl.config {:plugin {,name ,options}})))

(fn bezier-point? [point]
  (and (= (type point) "table")
       (= (# point) 2)
       (= (type (. point 1)) "number")
       (= (type (. point 2)) "number")))

(local animation-option-names
       {:enabled true :speed true :bezier true :style true})

(local animation-leaf-names
       {:global true
        :windows true
        :windowsIn true
        :windowsOut true
        :windowsMove true
        :layers true
        :layersIn true
        :layersOut true
        :fade true
        :fadeIn true
        :fadeOut true
        :fadeSwitch true
        :fadeShadow true
        :fadeGlow true
        :fadeDim true
        :fadeLayers true
        :fadeLayersIn true
        :fadeLayersOut true
        :fadePopups true
        :fadePopupsIn true
        :fadePopupsOut true
        :fadeDpms true
        :border true
        :borderangle true
        :shadowangle true
        :glowangle true
        :workspaces true
        :workspacesIn true
        :workspacesOut true
        :specialWorkspace true
        :specialWorkspaceIn true
        :specialWorkspaceOut true
        :zoomFactor true
        :monitorAdded true})

;; `:curves` maps names to two Bezier points; `:defaults` is merged with each
;; `:leaves` entry. Disabled leaves may omit timing fields.
(fn animation-name? [name]
  (and (= (type name) "string")
       (string.match name "^[%a][%w_-]*$")))

(fn animation-map-keys [value context]
  (local keys [])
  (each [key _ (pairs value)]
    (assert (= (type key) "string")
            (.. context " names must be strings"))
    (table.insert keys key))
  (table.sort keys)
  keys)

(fn validate-animation-options [options context]
  (assert (= (type options) "table")
          (.. context " must be an options map"))
  (each [key value (pairs options)]
    (assert (. animation-option-names key)
            (.. "unknown " context " option: " (tostring key)))
    (if (= key "enabled")
        (assert (= (type value) "boolean")
                (.. context " :enabled must be boolean"))
        (if (= key "speed")
            (assert (and (= (type value) "number") (>= value 0))
                    (.. context " :speed must be a non-negative number"))
            (assert (= (type value) "string")
                    (.. "animation " key " must be a string")))))
  options)

(fn animation-forms [spec]
  (assert (= (type spec) "table") "animations expects an options map")
  ;; Leaf names follow Hyprland 0.57's documented animation tree.
  (local allowed-fields {:curves true :defaults true :leaves true})
  (each [key _ (pairs spec)]
    (assert (and (= (type key) "string") (. allowed-fields key))
            (.. "unknown animations field: " (tostring key))))
  (local raw-curves (. spec :curves))
  (local curves (if (= raw-curves nil) {} raw-curves))
  (assert (= (type curves) "table")
          "animations :curves must be a name-to-points map")
  (local raw-defaults (. spec :defaults))
  (local supplied-defaults (if (= raw-defaults nil) {} raw-defaults))
  (validate-animation-options supplied-defaults "animation defaults")
  (local defaults {:enabled true})
  (each [key value (pairs supplied-defaults)]
    (tset defaults key value))
  (local leaves (. spec :leaves))
  (assert (and (= (type leaves) "table") (next leaves))
          "animations needs a non-empty :leaves map")
  (local forms [])
  (local curve-names {})
  (each [_ name (ipairs (animation-map-keys curves "curve"))]
    (local points (. curves name))
    (assert (and (animation-name? name)
                 (not (= name "default"))
                 (= (type points) "table")
                 (= (# points) 2)
                 (bezier-point? (. points 1))
                 (bezier-point? (. points 2)))
            (.. "curve " name " must map to two [x y] points"))
    (tset curve-names name true)
    (table.insert
     forms
     `(hl.curve ,name
                {:type "bezier"
                 :points [,(. points 1) ,(. points 2)]})))
  (each [_ leaf (ipairs (animation-map-keys leaves "animation leaf"))]
    (assert (and (animation-name? leaf) (. animation-leaf-names leaf))
            (.. "unknown or invalid animation leaf: " leaf))
    (local leaf-options
           (validate-animation-options (. leaves leaf)
                                       (.. "animation " leaf)))
    (local options {})
    (each [key value (pairs defaults)]
      (tset options key value))
    (each [key value (pairs leaf-options)]
      (tset options key value))
    (local enabled (. options :enabled))
    (local speed (. options :speed))
    (local bezier (. options :bezier))
    (local style (. options :style))
    (assert (= (type enabled) "boolean")
            (.. "animation " leaf " needs a boolean :enabled"))
    (if (= enabled false)
        (assert (or (and (= speed nil) (= bezier nil) (= style nil))
                    (and (= (type speed) "number")
                         (= (type bezier) "string")))
                (.. "disabled animation " leaf
                    " may omit timing, otherwise needs :speed and :bezier"))
        (assert (and (= (type speed) "number")
                     (= (type bezier) "string"))
                (.. "animation " leaf " needs :speed and :bezier")))
    (when speed
      (assert (>= speed 0)
              (.. "animation " leaf " :speed must be non-negative")))
    (when bezier
      (assert (or (= bezier "default") (. curve-names bezier))
              (.. "animation references an undeclared curve: " bezier)))
    (when style
      (assert (= (type style) "string")
              (.. "animation " leaf " :style must be a string")))
    (table.insert
     forms
     (if style
         `(hl.animation
           {:leaf ,leaf
            :enabled ,enabled
            :speed ,speed
            :bezier ,bezier
            :style ,style})
         (if speed
             `(hl.animation
               {:leaf ,leaf
                :enabled ,enabled
                :speed ,speed
                :bezier ,bezier})
             `(hl.animation {:leaf ,leaf :enabled ,enabled})))))
  forms)

(fn animations [spec]
  `(do ,(unpack (animation-forms spec))))

(fn animations-valid? [spec]
  (local valid (pcall (fn [] (animation-forms spec))))
  valid)

(fn gesture [fingers direction action]
  `(hl.gesture
    {:fingers ,fingers :direction ,direction :action ,action}))

(fn device [options]
  `(hl.device ,options))

(fn rule [options]
  `(hl.window_rule ,options))

(fn layer-rule [options]
  `(hl.layer_rule ,options))

(fn workspace-rule [options]
  `(hl.workspace_rule ,options))

(fn permission [options]
  `(hl.permission ,options))

(fn register-layout [name provider]
  `(hl.layout.register ,name ,provider))

(fn clear-crashed-lockscreen []
  `(hl.clear_crashed_lockscreen))

;; #[...] is lowered by hyprlisp-reader.fnl into a sequence of structured
;; strokes. A keymap prefix applies to the first stroke only.
(local modifier-names
       {:super "SUPER"
        :shift "SHIFT"
        :ctrl "CTRL"
        :alt "ALT"
        :mod3 "MOD3"})

(local key-aliases
       {:RET "return"
        :SPC "space"
        :ESC "escape"
        :mouse-272 "mouse:272"
        :mouse-273 "mouse:273"
        :mouse-down "mouse_down"
        :mouse-up "mouse_up"
        :audio-raise-volume "XF86AudioRaiseVolume"
        :audio-lower-volume "XF86AudioLowerVolume"
        :audio-mute "XF86AudioMute"
        :audio-mic-mute "XF86AudioMicMute"
        :monitor-brightness-up "XF86MonBrightnessUp"
        :monitor-brightness-down "XF86MonBrightnessDown"
        :audio-next "XF86AudioNext"
        :audio-pause "XF86AudioPause"
        :audio-play "XF86AudioPlay"
        :audio-previous "XF86AudioPrev"})

(fn key-token [token]
  (assert (= (type token) "string")
          "key tokens must be literal key names")
  (local key (or (. key-aliases token) token))
  (local byte (if (= (# key) 1) (string.byte key)))
  (assert
   (or (and byte (<= 32 byte 126))
       (string.match key "^[%a][%w_-]*$")
       (string.match key "^<[%w_-]+>$")
       (string.match key "^mouse:%d+$"))
   (.. "invalid Hyprland key token: " token))
  key)

;; With hyprlisp-reader.fnl active, #[...] arrives as a hyprlisp-key-sequence
;; form. Plain Fennel parses it as (hashfn [tokens]); accept that shape too so
;; the configuration can be checked without the reader plugin.
(local shorthand-modifier-codes
       {:A "alt"
        :C "ctrl"
        :H "mod3"
        :M "alt"
        :S "shift"
        :s "super"})

(fn shorthand-token [token]
  (if (= (type token) "string")
      token
      (if (and (= (type token) "table")
               (sym? token))
          (tostring token)
          nil)))

(fn shorthand-stroke [token]
  (local key (shorthand-token token))
  (when key
    (local modifiers [])
    (var remaining key)
    (var reading-modifiers true)
    (while reading-modifiers
      (local code (string.sub remaining 1 1))
      (if (and (= (string.sub remaining 2 2) "-")
               (. shorthand-modifier-codes code))
          (do
            (table.insert modifiers (. shorthand-modifier-codes code))
            (set remaining (string.sub remaining 3)))
          (set reading-modifiers false)))
    (table.insert modifiers remaining)
    modifiers))

(fn shorthand-form? [form]
  (and (= (type form) "table")
       (= (tostring (. form 1)) "hashfn")
       (= (type (. form 2)) "table")))

(fn shorthand-strokes [form]
  (local tokens (. form 2))
  (local strokes [])
  (var valid (> (# tokens) 0))
  (each [_ token (ipairs tokens)]
    (local stroke (shorthand-stroke token))
    (if stroke
        (table.insert strokes stroke)
        (set valid false)))
  (if valid strokes nil))

(fn key-sequence-literal? [key-sequence]
  (or (and (= (type key-sequence) "table")
           (= (tostring (. key-sequence 1)) "hyprlisp-key-sequence")
           (= (type (. key-sequence 2)) "table"))
      (shorthand-form? key-sequence)))

(fn key-sequence-strokes [key-sequence]
  (if (shorthand-form? key-sequence)
      (do
        (local strokes (shorthand-strokes key-sequence))
        (assert strokes "key bindings must use #[key ...] literals")
        strokes)
      (do
        (assert (key-sequence-literal? key-sequence)
                "key bindings must use #[key ...] reader literals")
        (local strokes (. key-sequence 2))
        (assert (> (# strokes) 0) "a key sequence needs at least one stroke")
        strokes)))

(fn key-prefix-modifiers [prefix]
  (if (= prefix "global")
      []
      (if (= (type prefix) "table")
          prefix
          [prefix])))

(fn canonical-stroke [prefix-modifiers stroke]
  (assert (= (type stroke) "table")
          "each key sequence stroke must contain modifier and key tokens")
  (assert (> (# stroke) 0) "each key sequence stroke needs a key token")
  (local modifiers [])
  (local seen {})
  (each [_ modifier (ipairs (key-prefix-modifiers prefix-modifiers))]
    (local rendered (. modifier-names modifier))
    (assert rendered (.. "unknown key modifier: " (tostring modifier)))
    (assert (not (. seen modifier))
            (.. "duplicate key modifier: " (tostring modifier)))
    (tset seen modifier true)
    (table.insert modifiers rendered))
  (each [index modifier (ipairs stroke)]
    (if (< index (# stroke))
        (do
          (local rendered (. modifier-names modifier))
          (assert rendered (.. "unknown key modifier: " (tostring modifier)))
          (assert (not (. seen modifier))
                  (.. "duplicate key modifier: " (tostring modifier)))
          (tset seen modifier true)
          (table.insert modifiers rendered))))
  (local key-token-value (. stroke (# stroke)))
  (assert (not (. modifier-names key-token-value))
          "a key sequence stroke must end with a non-modifier key")
  (table.insert modifiers (key-token key-token-value))
  (table.concat modifiers " + "))

(fn canonical-key [prefix chord]
  (canonical-stroke prefix chord))

(fn canonical-sequence [prefix key-sequence]
  (local result [])
  (each [index stroke (ipairs (key-sequence-strokes key-sequence))]
    (table.insert
     result
     (canonical-stroke
      (if (= index 1) prefix [])
      stroke)))
  result)

(fn single-key [key-sequence context]
  (local keys (canonical-sequence "global" key-sequence))
  (assert (= (# keys) 1)
          (.. context " requires a single-stroke #[key] literal"))
  (. keys 1))

(fn bind-handle [key-sequence callback & options]
  (local key (single-key key-sequence "bind-handle"))
  (assert (not (= callback nil)) "bind-handle needs a callback or dispatcher")
  (assert (<= (# options) 1)
          "bind-handle accepts at most one bind-options map")
  (local binding-options (. options 1))
  (when binding-options
    (assert (= (type binding-options) "table")
            "bind-handle options must be a map"))
  (if binding-options
      `(hl.bind ,key ,callback ,binding-options)
      `(hl.bind ,key ,callback)))

(fn unbind-key [key-sequence]
  (local key (single-key key-sequence "unbind-key"))
  `(hl.unbind ,key))

(fn keybind-enable! [keybind enabled]
  `(: ,keybind :set_enabled ,enabled))

(fn keybind-enabled? [keybind]
  `(: ,keybind :is_enabled))

(fn keybind-remove! [keybind]
  `(: ,keybind :remove))

(fn keybind-unbind! [keybind]
  `(: ,keybind :unbind))

(fn rule-enable! [rule enabled]
  `(: ,rule :set_enabled ,enabled))

(fn rule-enabled? [rule]
  `(: ,rule :is_enabled))

(fn key-valid? [key-sequence]
  (local valid (pcall (fn [] (canonical-sequence "global" key-sequence))))
  valid)

(fn keymap-node []
  {:children {} :order []})

;; A keymap is a flat sequence of #[key ...] action pairs. An optional
;; Hyprland bind-options map follows its action.
(fn keymap-arguments [arguments]
  (assert (next arguments) "keymap needs at least one key/action pair")
  (local entries [])
  (var index 1)
  (while (<= index (# arguments))
    (local key-sequence (. arguments index))
    (assert (key-sequence-literal? key-sequence)
            "keymap expects alternating #[key ...] and action arguments")
    (assert (<= (+ index 1) (# arguments))
            "keymap key literal is missing its action")
    (local action (. arguments (+ index 1)))
    (set index (+ index 2))
    (var options nil)
    (when (and (<= index (# arguments))
               (not (key-sequence-literal? (. arguments index))))
      (local candidate (. arguments index))
      (assert (= (type candidate) "table")
              "keymap options must be a map after the action")
      (set options candidate)
      (set index (+ index 1)))
    (table.insert entries
                  {:sequence key-sequence
                   :action action
                   :options options}))
  entries)

(fn keymap-plan [prefix bindings]
  (local entries [])
  (local root (keymap-node))
  (each [_ binding (ipairs (keymap-arguments bindings))]
    (local keys (canonical-sequence prefix (. binding :sequence)))
    (local entry
           {:keys keys
            :notation (table.concat keys ", ")
            :action (. binding :action)
            :options (. binding :options)})
    (var node root)
    (each [index key (ipairs keys)]
      (assert (not (. node :entry))
              (.. "keymap sequence extends an existing binding: "
                  (. entry :notation)))
      (var child (. (. node :children) key))
      (when (not child)
        (set child (keymap-node))
        (tset child :key key)
        (tset node :children key child)
        (table.insert (. node :order) key))
      (set node child)
      (when (= index (# keys))
        (assert (not (. node :entry))
                (.. "duplicate keymap binding: " (. entry :notation)))
        (assert (not (next (. node :children)))
                (.. "keymap binding is a prefix of another sequence: "
                    (. entry :notation)))
        (tset node :entry entry)))
    (table.insert entries entry))
  {:entries entries :root root})

;; `defvar-keymap` mirrors Emacs global-map syntax. Hyprland exposes a single
;; binding namespace here; reject local maps instead of pretending to activate
;; them without buffer/window context.
(fn global-keymap-prefix [name]
  (assert (= (tostring name) "global-map")
          "this Hyprland backend currently supports only global-map")
  "global")

(fn defvar-keymap-valid? [name & bindings]
  (local valid
         (pcall
          (fn []
            (global-keymap-prefix name)
            (keymap-plan "global" bindings))))
  valid)

(fn defvar-keymap-bindings [name & bindings]
  (global-keymap-prefix name)
  (local entries (. (keymap-plan "global" bindings) :entries))
  (local rows [])
  (each [_ entry (ipairs entries)]
    (table.insert rows
                  `[,(. entry :notation)
                    ,(. entry :action)
                    ,(. entry :options)]))
  `[,(unpack rows)])

(var keymap-submap-counter 0)

(fn keymap-submaps [root]
  (local pending [root])
  (local submaps [])
  (while (next pending)
    (local node (table.remove pending))
    (each [_ key (ipairs (. node :order))]
      (local child (. (. node :children) key))
      (when (next (. child :children))
        (set keymap-submap-counter (+ keymap-submap-counter 1))
        (tset child :submap
              (.. "hyprlisp-key-sequence-" (tostring keymap-submap-counter)))
        (table.insert submaps child)
        (table.insert pending child))))
  submaps)

(fn keymap-node-bindings [node in-submap]
  (local forms [])
  (each [_ key (ipairs (. node :order))]
    (local child (. (. node :children) key))
    (local submap (. child :submap))
    (if submap
        (table.insert forms `(hl.bind ,key (hl.dsp.submap ,submap)))
        (do
          (local entry (. child :entry))
          (local action (. entry :action))
          (local options (. entry :options))
          (if in-submap
              (do
                (local callback
                       `(fn []
                          (local dispatcher# ,action)
                          (hl.dispatch (hl.dsp.submap "reset"))
                          (if (= (type dispatcher#) "function")
                              (dispatcher#)
                              (hl.dispatch dispatcher#))))
                (table.insert
                 forms
                 (if options
                     `(hl.bind ,key ,callback ,options)
                     `(hl.bind ,key ,callback))))
              (table.insert
               forms
               (if options
                   `(hl.bind ,key ,action ,options)
                   `(hl.bind ,key ,action)))))))
  (when (and in-submap (not (. (. node :children) "escape")))
    (table.insert forms `(hl.bind "escape" (hl.dsp.submap "reset"))))
  forms)

(fn compile-keymap [prefix & bindings]
  (local plan (keymap-plan prefix bindings))
  (local root (. plan :root))
  (local submaps (keymap-submaps root))
  (local forms (keymap-node-bindings root false))
  (each [_ node (ipairs submaps)]
    (local bindings (keymap-node-bindings node true))
    (table.insert
     forms
     `(hl.define_submap
       ,(. node :submap)
       (fn [] ,(unpack bindings)))))
  `(do ,(unpack forms)))

(fn defvar-keymap [name & bindings]
  (global-keymap-prefix name)
  (compile-keymap "global" (unpack bindings)))

(fn numbered-workspaces [count]
  (assert (and (= (type count) "number") (<= 1 count 10))
          "numbered-workspaces supports counts from 1 through 10")
  (local forms [])
  (for [workspace 1 count]
    (local digit (if (= workspace 10) "0" (tostring workspace)))
    (table.insert
     forms
     `(hl.bind ,(canonical-key "global" ["super" digit])
               (fn []
                 (hl.dispatch
                  (hl.dsp.focus {:workspace ,workspace :on_current_monitor true})))))
    (table.insert
     forms
     `(hl.bind ,(canonical-key "global" ["super" "shift" digit])
               (hl.dsp.window.move {:workspace ,workspace}))))
  `(do ,(unpack forms)))

;; One declaration owns plugin setup, named workspaces, and every navigation
;; chord; the runtime helper keeps native-workspace fallbacks in one place.
(fn shell-quote [value]
  (assert (= (type value) "string") "shell-quote expects a string")
  (local escaped (string.gsub value "'" (.. "'" "\\" "'" "'")))
  (.. "'" escaped "'"))

(fn shell-value [value]
  (local kind (type value))
  (assert (or (= kind "string")
              (= kind "number")
              (= kind "boolean"))
          "virtual-desktop settings must be scalar values")
  (shell-quote (tostring value)))

(fn virtual-desktop-setup [library names settings]
  (local numbered-names [])
  (each [workspace name (ipairs names)]
    (table.insert numbered-names (.. (tostring workspace) ":" name)))
  (local lines
         ["if ! hyprctl plugin list | grep -Fq 'virtual-desktops'; then"
          (.. "    hyprctl plugin load " (shell-quote library))
          "fi"
          (.. "hyprctl keyword plugin:virtual-desktops:names "
              (shell-quote (table.concat numbered-names ", ")))])
  (each [_ setting (ipairs settings)]
    (table.insert
     lines
     (.. "hyprctl keyword plugin:virtual-desktops:"
         (. setting 1) " " (shell-value (. setting 2)))))
  (table.concat lines "\n"))

(local virtual-navigation
       [[:last "lastdesk" :focus "previous"]
        [:previous "prevdesk" :focus "previous-numbered"]
        [:next "nextdesk" :focus "+1"]
        [:move-last "movetolastdesk" :move "previous"]
        [:move-previous "movetoprevdesk" :move "previous"]
        [:move-next "movetonextdesk" :move "+1"]
        [:cycle-previous "backcyclevdesks" :focus "previous"]
        [:cycle-next "cyclevdesks" :focus "+1"]
        [:reset "vdeskreset" nil nil]])

(fn virtual-desktop-fallback [kind workspace]
  (if (= kind "focus")
      (if (= workspace "previous-numbered")
          `(fn []
             (hl.dsp.focus
              {:workspace
               (math.max 1
                         (- (or (. (hl.get_active_workspace) :id) 2) 1))
               :on_current_monitor true}))
          `(hl.dsp.focus {:workspace ,workspace :on_current_monitor true}))
      (if (= kind "move")
          `(hl.dsp.window.move {:workspace ,workspace})
          nil)))

(fn add-virtual-binding [forms seen key action]
  (assert (not (. seen key)) (.. "duplicate virtual-desktop key: " key))
  (tset seen key true)
  (table.insert forms `(hl.bind ,key ,action)))

(fn add-virtual-sequence-binding [forms seen key-sequence action]
  (local keys (canonical-sequence "global" key-sequence))
  (assert (= (# keys) 1)
          "virtual-desktop shortcuts must be single-stroke #[...] literals")
  (add-virtual-binding forms seen (. keys 1) action))

(fn virtual-desktop-plan [spec]
  (assert (= (type spec) "table")
          "virtual-desktops expects an options map")
  (local library (. spec :library))
  (assert (and (= (type library) "string") (> (# library) 0))
          "virtual-desktops needs a plugin library path")
  (local names (. spec :names))
  (assert (and (= (type names) "table") (<= 1 (# names) 10))
          "virtual-desktops needs from 1 through 10 names")
  (local seen-names {})
  (each [_ name (ipairs names)]
    (assert (and (= (type name) "string")
                 (string.match name "^[%w_-]+$"))
            "workspace names must contain only letters, digits, _ or -")
    (assert (not (. seen-names name)) (.. "duplicate workspace name: " name))
    (tset seen-names name true))
  (local settings (. spec :settings))
  (assert (= (type settings) "table")
          "virtual-desktop settings must be a vector of [name value] pairs")
  (local seen-settings {})
  (each [_ setting (ipairs settings)]
    (assert (and (= (type setting) "table")
                 (= (# setting) 2)
                 (= (type (. setting 1)) "string")
                 (string.match (. setting 1) "^[%a][%w_-]*$"))
            "virtual-desktop settings must be [name value] pairs")
    (assert (not (. seen-settings (. setting 1)))
            (.. "duplicate virtual-desktop setting: " (. setting 1)))
    (tset seen-settings (. setting 1) true)
    (shell-value (. setting 2)))
  (local switch-prefix (. spec :switch-prefix))
  (assert (and (= (type switch-prefix) "table") (> (# switch-prefix) 0))
          "virtual-desktops needs a switch-prefix modifier vector")
  (local prefix-check [])
  (each [_ modifier (ipairs switch-prefix)]
    (table.insert prefix-check modifier))
  (table.insert prefix-check "1")
  (canonical-key "global" prefix-check)
  (local shortcuts (. spec :keys))
  (assert (= (type shortcuts) "table")
          "virtual-desktops needs a :keys map")
  (local allowed-shortcuts {})
  (each [_ navigation (ipairs virtual-navigation)]
    (tset allowed-shortcuts (. navigation 1) true))
  (each [name _ (pairs shortcuts)]
    (assert (. allowed-shortcuts name)
            (.. "unknown virtual-desktop shortcut: " (tostring name))))
  (local forms [])
  (local seen-keys {})
  (each [workspace name (ipairs names)]
    (local chord [])
    (each [_ modifier (ipairs switch-prefix)]
      (table.insert chord modifier))
    (table.insert chord (if (= workspace 10) "0" (tostring workspace)))
    (add-virtual-binding
     forms
     seen-keys
     (canonical-key "global" chord)
     `(with-virtual-desktops
       "vdesk"
       [,name]
       (hl.dsp.focus {:workspace ,workspace :on_current_monitor true}))))
  (each [_ navigation (ipairs virtual-navigation)]
    (local shortcut (. navigation 1))
    (local key-sequence (. shortcuts shortcut))
    (assert key-sequence
            (.. "virtual-desktops is missing shortcut: " (tostring shortcut)))
    (local method (. navigation 2))
    (local fallback
           (virtual-desktop-fallback (. navigation 3) (. navigation 4)))
    (add-virtual-sequence-binding
     forms
     seen-keys
     key-sequence
     `(with-virtual-desktops ,method [] ,fallback)))
  {:setup (virtual-desktop-setup library names settings)
   :bindings forms})

(fn virtual-desktops [spec]
  (local plan (virtual-desktop-plan spec))
  `(do
     (hl.on "hyprland.start"
            (fn [] (hl.exec_cmd ,(. plan :setup))))
     (hl.on "config.reloaded"
            (fn [] (hl.exec_cmd ,(. plan :setup))))
     ,(unpack (. plan :bindings))))

(fn virtual-desktops-valid? [spec]
  (local valid (pcall (fn [] (virtual-desktop-plan spec))))
  valid)

(fn virtual-desktops-script [spec]
  (. (virtual-desktop-plan spec) :setup))

(fn dispatcher-call [path args]
  (local target (sym (.. "hl.dsp." path)))
  (if (next args)
      (list target (unpack args))
      (list target)))

(fn dsp [path & args]
  (dispatcher-call (tostring path) args))

(fn run [command]
  (dispatcher-call "exec_cmd" [command]))

(fn close-window []
  (dispatcher-call "window.close" []))

(fn float-window [action]
  (dispatcher-call "window.float" [`{:action ,action}]))

(fn cycle-window [direction]
  (assert (or (= direction "next") (= direction "previous"))
          "cycle-window direction must be :next or :previous")
  (dispatcher-call "window.cycle_next"
                   [`{:next ,(= direction "next")}]))

(fn fake-fullscreen []
  (dispatcher-call "window.fullscreen_state"
                   [`{:action "toggle" :internal 0 :client 2}]))

(fn layout [message]
  (dispatcher-call "layout" [message]))

(fn focus-direction [direction]
  (dispatcher-call "focus" [`{:direction ,direction}]))

(fn switch-workspace [workspace]
  (dispatcher-call "focus" [`{:workspace ,workspace}]))

(fn move-window [workspace]
  (dispatcher-call "window.move" [`{:workspace ,workspace}]))

(fn toggle-special [name]
  (dispatcher-call "workspace.toggle_special" [name]))

(fn drag-window []
  (dispatcher-call "window.drag" []))

(fn resize-window []
  (dispatcher-call "window.resize" []))

;; Fennel modules expose their public macros through the returned table;
;; import-macros resolves only the names listed here.
{:defun defun
 :defconst defconst
 :layer-rule layer-rule
 :workspace-rule workspace-rule
 :permission permission
 :register-layout register-layout
 :clear-crashed-lockscreen clear-crashed-lockscreen
 :monitor monitor
 :settings settings
 :env env
 :on on
 :autostart autostart
 :exec exec
 :plugin-settings plugin-settings
 :animations animations
 :animations-valid? animations-valid?
 :gesture gesture
 :device device
 :rule rule
 :defvar-keymap defvar-keymap
 :defvar-keymap-bindings defvar-keymap-bindings
 :defvar-keymap-valid? defvar-keymap-valid?
 :bind-handle bind-handle
 :unbind-key unbind-key
 :keybind-enable! keybind-enable!
 :keybind-enabled? keybind-enabled?
 :keybind-remove! keybind-remove!
 :keybind-unbind! keybind-unbind!
 :rule-enable! rule-enable!
 :rule-enabled? rule-enabled?
 :key-valid? key-valid?
 :numbered-workspaces numbered-workspaces
 :virtual-desktops virtual-desktops
 :virtual-desktops-valid? virtual-desktops-valid?
 :virtual-desktops-script virtual-desktops-script
 :dsp dsp
 :run run
 :close-window close-window
 :float-window float-window
 :cycle-window cycle-window
 :fake-fullscreen fake-fullscreen
 :layout layout
 :focus-direction focus-direction
 :switch-workspace switch-workspace
 :move-window move-window
 :toggle-special toggle-special
 :drag-window drag-window
 :resize-window resize-window}
