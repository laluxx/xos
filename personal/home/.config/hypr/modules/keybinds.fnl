;; ╭──────────────────────────────────────────────────────────────────────────╮
;; │                                                                          │
;; │   K E Y B I N D S                                                        │
;; │   keyboard and mouse bindings                                            │
;; │                                                                          │
;; │   github.com/andreumassanet/impasto                                      │
;; │                                                                          │
;; ╰──────────────────────────────────────────────────────────────────────────╯

;; This is the user's original keymap, not Impasto's Quickshell keymap. The
;; original session runs Caelestia and its shortcuts are intentionally kept.
(import-macros {:defun defun
                :defvar-keymap defvar-keymap
                :numbered-workspaces numbered-workspaces
                :virtual-desktops virtual-desktops
                :run run
                :close-window close-window
                :float-window float-window
                :cycle-window cycle-window
                :fake-fullscreen fake-fullscreen
                :layout layout
                :focus-direction focus-direction
                :move-window move-window
                :toggle-special toggle-special
                :drag-window drag-window
                :resize-window resize-window
                :dsp dsp}
               :lisp/hyprlisp)

(local apps (require :modules.programs))

(defun with-virtual-desktops [method arguments fallback]
  (fn []
    (local api (. hl.plugin :virtual_desktops))
    (if api
        (do
          (local action (. api method))
          (if action
              (action (table.unpack arguments))
              (error (.. "virtual-desktops plugin method is missing: " method))))
        (if fallback
            (do
              (local action
                     (if (= (type fallback) "function")
                         (fallback)
                         fallback))
              (if action
                  (hl.dispatch action)
                  (error "virtual-desktops fallback returned no action")))
            (error "virtual-desktops plugin is not loaded")))))

(virtual-desktops
 {:library "/home/l/.local/lib/hypr/virtual-desktops.so"
  :names ["main" "web" "code" "chat" "media"]
  :settings
  [[:cycleworkspaces 0]
   [:cycle_populated_only 0]
   [:rememberlayout :size]
   [:notifyinit 0]
   [:verbose_logging 0]]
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
   :reset #[s-C-R]}})

(defvar-keymap global-map
  ;; Applications
  #[s-return] (run (. apps :terminal))
  #[s-Q] (close-window)
  #[s-E] (run "emacsclient --create-frame --no-wait --alternate-editor=''")
        {:description "Emacs · Open or start a client frame"}
  #[s-slash] (run "emacsclient --create-frame --no-wait --alternate-editor='' --eval '(laluxx/global-search)'")
              {:description "Emacs · Search file contents"}
  #[s-S-E] (run "emacsclient --create-frame --no-wait --alternate-editor='' --eval '(call-interactively (quote consult-recent-file))'")
           {:description "Emacs · Recent files in a new frame"}
  #[s-A-E] (run "emacsclient --reuse-frame --no-wait --alternate-editor='' --eval '(call-interactively (quote consult-buffer))'")
           {:description "Emacs · Switch buffer or recent file"}
  #[s-C-E] (run "emacsclient --reuse-frame --no-wait --alternate-editor='' --eval '(laluxx/global-file-search)'")
           {:description "Emacs · Search file names"}
  #[s-C-S-E] (run "emacsclient --reuse-frame --no-wait --alternate-editor='' --eval '(call-interactively (quote execute-extended-command))'")
             {:description "Emacs · Run a command"}
  #[s-C] (run "hyprpicker --autocopy")
  #[s-V] (float-window :toggle)
  #[s-X] (run "caelestia shell drawers toggle launcher")
  #[s-P] (dsp window.pseudo)
  #[s-A-K] (cycle-window :next)
  #[s-J] (cycle-window :previous)
  #[s-W] (run "qs ipc call wallpaper favourite")
  #[F11] (fake-fullscreen)

  ;; Screenshots and clipboard
  #[s-grave] (run "~/.config/hypr/scripts/screenshot.sh")
  #[s-A] (run "wayscriber -a")
  #[s-escape] (run "~/.config/hypr/scripts/clip.sh")
  #[s-F1] (run "~/.config/hypr/scripts/clip.sh -v")
  #[s-F2] (run "~/.config/hypr/scripts/clip.sh")
          {:description "Clips · Save the last 2 minutes without opening"}

  ;; Scrolling layout and focus
  #[s-F] (layout "move +col")
  #[s-B] (layout "move -col")
  #[s-S-F] (layout "movewindowto r")
  #[s-S-B] (layout "movewindowto l")
  #[s-S-up] (layout "movewindowto u")
  #[s-S-down] (layout "movewindowto d")
  #[s-left] (focus-direction :left)
  #[s-right] (focus-direction :right)
  #[s-up] (focus-direction :up)
  #[s-down] (focus-direction :down)

  ;; Special workspace
  #[s-S] (toggle-special "magic")
  #[s-S-S] (move-window "special:magic")

  ;; Move and resize
  #[s-mouse-272] (drag-window) {:mouse true}
  #[s-mouse-273] (resize-window) {:mouse true}

  ;; Volume, microphone, brightness, and media
  #[audio-raise-volume] (run "wpctl set-volume -l 1 @DEFAULT_AUDIO_SINK@ 5%+") {:locked true :repeating true}
  #[audio-lower-volume] (run "wpctl set-volume @DEFAULT_AUDIO_SINK@ 5%-") {:locked true :repeating true}
  #[audio-mute] (run "wpctl set-mute @DEFAULT_AUDIO_SINK@ toggle") {:locked true :repeating true}
  #[audio-mic-mute] (run "wpctl set-mute @DEFAULT_AUDIO_SOURCE@ toggle") {:locked true :repeating true}
  #[monitor-brightness-up] (run "brightnessctl -e4 -n2 set 5%+") {:locked true :repeating true}
  #[monitor-brightness-down] (run "brightnessctl -e4 -n2 set 5%-") {:locked true :repeating true}
  #[audio-next] (run "playerctl next") {:locked true}
  #[audio-pause] (run "playerctl play-pause") {:locked true}
  #[audio-play] (run "playerctl play-pause") {:locked true}
  #[audio-previous] (run "playerctl previous") {:locked true})

(numbered-workspaces 10)

;; Impasto's bindings are additive: the original keymap above owns its
;; combinations, while every unused Impasto fallback remains available.
;;
;; `workspace_back_and_forth` is deliberately not enabled: with it on, a
;; second focus of the workspace that is already current toggles back to the
;; previous one, so a newly created empty workspace is immediately abandoned.
;; The number keys are absolute switches.

(local occupied {})
(fn normalize-key [key]
  (string.gsub (string.upper key) "%s+" ""))
(fn reserve-key [key]
  (tset occupied (normalize-key key) true))

(local profile-keys {})
(local profile-taken {})
(local state (or (os.getenv "XDG_STATE_HOME")
                 (.. (os.getenv "HOME") "/.local/state")))
(local profile-file (io.open (.. state "/quickshell/keys.tsv")))
(when profile-file
  (local contents (: profile-file :read "*a"))
  (: profile-file :close)
  (each [line (string.gmatch contents "[^\n]+")]
    (each [description combination
           (string.gmatch line "^([^#\t][^\t]*)\t(.*)$")]
      (tset profile-keys description combination)
      (when (not= combination "")
        (tset profile-taken (normalize-key combination) true)))))

(fn bind-if-free [key action options]
  (local fallback (if (= key "") "" key))
  (local description (. options :description))
  (var chosen (. profile-keys description))
  (when (= chosen nil)
    (set chosen
         (if (or (= fallback "")
                 (. profile-taken (normalize-key fallback)))
             ""
             fallback)))
  (local normalized (normalize-key chosen))
  (when (and (not= chosen "")
             (not (. occupied normalized)))
    (tset occupied normalized true)
    (hl.bind chosen action options)))

;; The user's global map and the virtual-desktop/workspace macros own these.
(each [_ key
       (ipairs
        ["SUPER + RETURN" "SUPER + Q" "SUPER + E" "SUPER + C" "SUPER + V"
         "SUPER + X" "SUPER + P" "SUPER + ALT + K" "SUPER + J" "SUPER + W" "F11"
         "SUPER + GRAVE" "SUPER + A" "SUPER + ESCAPE" "SUPER + F1" "SUPER + F2"
         "SUPER + F" "SUPER + B" "SUPER + SHIFT + F" "SUPER + SHIFT + B"
         "SUPER + SHIFT + UP" "SUPER + SHIFT + DOWN" "SUPER + LEFT"
         "SUPER + RIGHT" "SUPER + UP" "SUPER + DOWN" "SUPER + S"
         "SUPER + SHIFT + S" "SUPER + MOUSE:272" "SUPER + MOUSE:273"
         "XF86AUDIO RAISEVOLUME" "XF86AUDIO LOWERVOLUME" "XF86AUDIO MUTE"
         "XF86AUDIO MICMUTE" "XF86MONBRIGHTNESSUP" "XF86MONBRIGHTNESSDOWN"
         "XF86AUDIONEXT" "XF86AUDIOPAUSE" "XF86AUDIOPLAY" "XF86AUDIOPREVIOUS"
         "SUPER + TAB" "SUPER + SHIFT + TAB" "SUPER + CTRL + LEFT"
         "SUPER + CTRL + RIGHT" "SUPER + MOUSE_DOWN" "SUPER + MOUSE_UP"
         "SUPER + CTRL + R" "CTRL + ALT + LEFT" "CTRL + ALT + RIGHT"])]
  (reserve-key key))

(each [_ key (ipairs ["SUPER + SLASH" "SUPER + SHIFT + E" "SUPER + ALT + E"
                      "SUPER + CTRL + E" "SUPER + CTRL + SHIFT + E"])]
  (reserve-key key))

(for [i 1 10]
  (local digit (if (= i 10) "0" (tostring i)))
  (reserve-key (.. "SUPER + " digit))
  (reserve-key (.. "SUPER + SHIFT + " digit))
  (reserve-key (.. "SUPER + CTRL + " digit)))

;; Applications
(bind-if-free "SUPER + ALT + B"
              (hl.dsp.exec_cmd (. apps :browser))
              {:description "Applications · Open the browser"})

;; Windows
(bind-if-free "SUPER + SHIFT + Q"
              (hl.dsp.window.kill)
              {:description "Windows · Kill the focused window"})
(bind-if-free "SUPER + SHIFT + SPACE"
              (fn []
                (local window (hl.get_active_window))
                (when window
                  (local was-floating (. window :floating))
                  (hl.dispatch (hl.dsp.window.float {:action "toggle"}))
                  (when (not was-floating)
                    (local monitor (hl.get_active_monitor))
                    (when monitor
                      (local scale (or (. monitor :scale) 1))
                      (hl.dispatch
                       (hl.dsp.window.resize
                        {:x (math.floor (* (/ (. monitor :width) scale) 0.6))
                         :y (math.floor (* (/ (. monitor :height) scale) 0.6))
                         :exact true}))
                      (hl.dispatch (hl.dsp.window.center))))))
              {:description "Windows · Float or tile the window"})
(bind-if-free "SUPER + SHIFT + J"
              (fn []
                (local workspace (hl.get_active_workspace))
                (local layout-name (and workspace (. workspace :tiled_layout)))
                (when (= layout-name "dwindle")
                  (hl.dispatch (hl.dsp.layout "togglesplit")))
                (when (= layout-name "master")
                  (hl.dispatch (hl.dsp.layout "orientationnext"))))
              {:description "Windows · Flip the split direction"})
(bind-if-free "SUPER + SHIFT + L"
              (hl.dsp.global "quickshell:layout")
              {:description "Windows · Cycle the layout"})
(bind-if-free "ALT + TAB"
              (hl.dsp.window.cycle_next)
              {:repeating true :description "Windows · Next window"})
(bind-if-free "ALT + SHIFT + TAB"
              (hl.dsp.window.cycle_next {:next false})
              {:repeating true :description "Windows · Previous window"})
(bind-if-free "SUPER + SHIFT + LEFT"
              (hl.dsp.window.move {:direction "l"})
              {:description "Windows · Move the window left"})
(bind-if-free "SUPER + SHIFT + RIGHT"
              (hl.dsp.window.move {:direction "r"})
              {:description "Windows · Move the window right"})
(bind-if-free "SUPER + SHIFT + mouse:272"
              (hl.dsp.window.drag)
              {:mouse true :description "Windows · Drag the window"})
(bind-if-free "SUPER + SHIFT + mouse:273"
              (hl.dsp.window.resize)
              {:mouse true :description "Windows · Resize the window"})

;; Per-screen workspace history and numbering. The original Super+number map
;; remains untouched; Alt adds the Impasto move-window action.
(local before {})
(local showing {})
(each [_ monitor (ipairs (or (hl.get_monitors) []))]
  (local active (. monitor :active_workspace))
  (when active
    (tset showing (. monitor :name) (. active :id))))

(hl.on
 "workspace.active"
 (fn [workspace]
   (local monitor (and workspace (. workspace :monitor)))
   (when monitor
     (local name (. monitor :name))
     (when (and (. showing name)
                (not= (. showing name) (. workspace :id)))
       (tset before name (. showing name)))
     (tset showing name (. workspace :id)))))

(fn screen-order []
  (local state (or (os.getenv "XDG_STATE_HOME")
                   (.. (os.getenv "HOME") "/.local/state")))
  (local file (io.open (.. state "/quickshell/workspaces")))
  (if (not file)
      nil
      (do
        (local content (: file :read "*a"))
        (: file :close)
        (local lines [])
        (each [line (string.gmatch content "[^\n]+")]
          (when (and (not= line "")
                     (not= (string.sub line 1 1) "#"))
            (table.insert lines line)))
        (if (not= (. lines 1) "screen")
            nil
            (let [order []]
              (each [index name (ipairs lines)]
                (when (> index 1)
                  (table.insert order name)))
              order)))))

(fn screen-base [monitor]
  (local order (and monitor (screen-order)))
  (var base 0)
  (each [index name (ipairs (or order []))]
    (when (= name (. monitor :name))
      (set base (* (- index 1) 10))))
  base)

(fn trade-workspace [direction]
  (fn []
    (local here (hl.get_active_monitor))
    (when here
      (hl.dispatch (hl.dsp.focus {:monitor direction}))
      (local there (hl.get_active_monitor))
      (when (and there (not= (. there :name) (. here :name)))
        (local order (screen-order))
        (if (not order)
            (hl.dispatch
             (hl.dsp.workspace.swap_monitors
              {:monitor1 (. here :name) :monitor2 (. there :name)}))
            (do
              (local from (. here :active_workspace))
              (local to (. there :active_workspace))
              (when (and from to)
                (local leaving (or (hl.get_workspace_windows (. from :id)) []))
                (local arriving (or (hl.get_workspace_windows (. to :id)) []))
                (each [_ window (ipairs leaving)]
                  (hl.dispatch
                   (hl.dsp.window.move
                    {:workspace (. to :id)
                     :window (.. "address:" (. window :address))
                     :follow false})))
                (each [_ window (ipairs arriving)]
                  (hl.dispatch
                   (hl.dsp.window.move
                    {:workspace (. from :id)
                     :window (.. "address:" (. window :address))
                     :follow false}))))))))))

(fn move-to-workspace [index]
  (fn []
    (local monitor (hl.get_active_monitor))
    (hl.dispatch
     (hl.dsp.window.move
      {:workspace (+ (screen-base monitor) index)}))))

(for [i 1 10]
  (local digit (if (= i 10) "0" (tostring i)))
  (bind-if-free (.. "SUPER + ALT + " digit)
                (move-to-workspace i)
                {:description (.. "Workspaces · Move the window to workspace " i)}))

(local scratchpad "special:scratchpad")
(fn send-to-scratchpad []
  (local window (hl.get_active_window))
  (when window
    (if (and (. window :workspace)
             (= (. (. window :workspace) :name) scratchpad))
        (do
          (local monitor (hl.get_active_monitor))
          (when (and monitor (. monitor :active_workspace))
            (hl.dispatch
             (hl.dsp.window.move
              {:workspace (. (. monitor :active_workspace) :id)}))))
        (hl.dispatch
         (hl.dsp.window.move {:workspace scratchpad :follow false})))))

(bind-if-free "SUPER + Z"
              (hl.dsp.workspace.toggle_special "scratchpad")
              {:description "Workspaces · Show or hide the scratchpad"})
(bind-if-free "SUPER + SHIFT + Z"
              send-to-scratchpad
              {:description "Workspaces · Send the window to or from the scratchpad"})

;; Screen focus and window migration.
(bind-if-free "SUPER + ALT + left"
              (hl.dsp.window.move {:monitor "l"})
              {:description "Screens · Send the window to the screen left"})
(bind-if-free "SUPER + ALT + right"
              (hl.dsp.window.move {:monitor "r"})
              {:description "Screens · Send the window to the screen right"})
(bind-if-free "SUPER + ALT + SHIFT + left"
              (trade-workspace "l")
              {:description "Screens · Take the workspace to the screen left"})
(bind-if-free "SUPER + ALT + SHIFT + right"
              (trade-workspace "r")
              {:description "Screens · Take the workspace to the screen right"})

;; Media shortcuts not already claimed by the original keymap.
(bind-if-free "XF86Launch6"
              (hl.dsp.exec_cmd "wpctl set-mute @DEFAULT_AUDIO_SOURCE@ toggle")
              {:locked true :description "Media · Mute microphone (Acer)"})
(bind-if-free "Caps_Lock"
              (hl.dsp.global "quickshell:capsLock")
              {:ignore_mods true
               :non_consuming true
               :description "Shell · Report Caps Lock"})

;; Session, utilities, and Impasto shell panels.
(bind-if-free "CTRL + ALT + Delete"
              (hl.dsp.global "quickshell:session")
              {:description "Session · Session menu"})
(bind-if-free "XF86PowerOff"
              (hl.dsp.global "quickshell:session")
              {:description "Session · Session menu from power button"})
(bind-if-free "SUPER + L"
              (hl.dsp.global "quickshell:lock")
              {:description "Session · Lock the screen"})
(bind-if-free "SUPER + SHIFT + E"
              (hl.dsp.exec_cmd
               "command -v hyprshutdown >/dev/null 2>&1 && hyprshutdown || hyprctl dispatch 'hl.dsp.exit()'")
              {:description "Session · Exit Hyprland"})
(bind-if-free "SUPER + SHIFT + D"
              (hl.dsp.dpms)
              {:locked true :description "Utilities · Turn the screen off or back on"})

(bind-if-free "SUPER + SPACE"
              (hl.dsp.global "quickshell:launcher")
              {:description "Shell · Open the launcher"})
(when (not (. occupied "SUPER_L"))
  (tset occupied "SUPER_L" true)
  (hl.bind "SUPER_L" (hl.dsp.global "quickshell:superTap")
           {:release true :ignore_mods true
            :description "Shell · Open launcher when Super is tapped"})
  (hl.bind "SUPER_L" (hl.dsp.global "quickshell:workspaceNumber")
           {:ignore_mods true :non_consuming true
            :description "Shell · Show workspace numbers while Super is held"}))
(bind-if-free "SUPER + SHIFT + A"
              (hl.dsp.global "quickshell:controls")
              {:description "Shell · Open the control centre"})
(bind-if-free "SUPER + ALT + TAB"
              (hl.dsp.global "quickshell:overview")
              {:description "Shell · Open the workspace overview"})
(bind-if-free "SUPER + comma"
              (hl.dsp.global "quickshell:settings")
              {:description "Shell · Open settings"})
(bind-if-free "SUPER + T"
              (hl.dsp.global "quickshell:appearance")
              {:description "Shell · Open appearance"})
(bind-if-free "SUPER + SHIFT + T"
              (hl.dsp.global "quickshell:palette")
              {:description "Shell · Open the palette"})
(bind-if-free "SUPER + U"
              (hl.dsp.global "quickshell:stats")
              {:description "Shell · Open system statistics"})
(bind-if-free "SUPER + SHIFT + P"
              (hl.dsp.global "quickshell:pet")
              {:description "Shell · Open the pet"})
(bind-if-free "SUPER + G"
              (hl.dsp.global "quickshell:games")
              {:description "Shell · Open games"})
(bind-if-free "SUPER + ALT + S"
              (hl.dsp.global "quickshell:notes")
              {:description "Shell · Open notes"})
;; Super+K is Impasto's board shortcut. Preserve the personal cycle-window
;; action on Super+Alt+K; Shift+K remains an alternate board shortcut.
(bind-if-free "SUPER + K"
              (hl.dsp.global "quickshell:board")
              {:description "Shell · Open the task board"})
(bind-if-free "SUPER + SHIFT + K"
              (hl.dsp.global "quickshell:board")
              {:description "Shell · Open the task board (alternate)"})
(bind-if-free "SUPER + H"
              (hl.dsp.global "quickshell:keys")
              {:description "Shell · Show every key"})
(bind-if-free "SUPER + SHIFT + H"
              (hl.dsp.global "quickshell:cheatsheetWindow")
              {:description "Shell · Open the cheatsheet in a window"})
(bind-if-free "SUPER + CTRL + B"
              (hl.dsp.global "quickshell:zen")
              {:description "Shell · Hide or show the bar"})
(bind-if-free "SUPER + CTRL + W"
              (hl.dsp.global "quickshell:widgets")
              {:description "Shell · Hide or show desktop widgets"})
(bind-if-free "SUPER + SHIFT + G"
              (hl.dsp.global "quickshell:game")
              {:description "Shell · Turn game mode on or off"})
(bind-if-free "SUPER + I"
              (hl.dsp.global "quickshell:packages")
              {:description "Shell · Open packages"})
(bind-if-free "SUPER + SHIFT + M"
              (hl.dsp.global "quickshell:machines")
              {:description "Shell · Open virtual machines"})
(bind-if-free "SUPER + O"
              (hl.dsp.global "quickshell:servers")
              {:description "Shell · Open development servers"})
(bind-if-free "SUPER + Y"
              (hl.dsp.global "quickshell:screentime")
              {:description "Shell · Open screen time"})
(bind-if-free "SUPER + SHIFT + W"
              (hl.dsp.global "quickshell:camera")
              {:description "Shell · Open camera effects"})
(bind-if-free "SUPER + SHIFT + V"
              (hl.dsp.global "quickshell:clipboard")
              {:description "Shell · Open the clipboard history"})
(bind-if-free "SUPER + period"
              (hl.dsp.global "quickshell:emoji")
              {:description "Shell · Pick an emoji"})
(bind-if-free "SUPER + SHIFT + C"
              (hl.dsp.global "quickshell:picker")
              {:description "Shell · Pick a colour off the screen"})
(bind-if-free "Print"
              (hl.dsp.global "quickshell:capture")
              {:description "Shell · Open capture surface from Print"})
(bind-if-free "SUPER + SHIFT + R"
              (hl.dsp.global "quickshell:record")
              {:description "Shell · Start or stop recording the screen"})

;; Profile-configurable actions with no default key. Empty fallbacks remain
;; unbound unless keys.tsv assigns them a combination.
(bind-if-free "" (hl.dsp.global "quickshell:osk")
              {:description "Shell · Show or hide the on-screen keyboard"})
(bind-if-free "" (hl.dsp.global "quickshell:capture")
              {:description "Shell · Open the capture surface"})
(bind-if-free "" (hl.dsp.global "quickshell:captureRegion")
              {:description "Shell · Capture a region"})
(bind-if-free "" (hl.dsp.global "quickshell:captureWindow")
              {:description "Shell · Capture a window"})
(bind-if-free "" (hl.dsp.global "quickshell:captureScreen")
              {:description "Shell · Capture the whole screen"})
(bind-if-free "" (hl.dsp.global "quickshell:captureEdit")
              {:description "Shell · Capture a region and annotate it"})
(bind-if-free "" (hl.dsp.global "quickshell:captureText")
              {:description "Shell · Read a region as text"})
(bind-if-free "" (hl.dsp.global "quickshell:widgetsEdit")
              {:description "Shell · Arrange the desktop widgets"})
(bind-if-free "" (hl.dsp.global "quickshell:media")
              {:description "Shell · Open the media panel"})
(bind-if-free "" (hl.dsp.global "quickshell:connectivity")
              {:description "Shell · Open Wi-Fi, Bluetooth and Sound"})
(bind-if-free "" (hl.dsp.global "quickshell:dismissNotification")
              {:description "Shell · Dismiss the notification"})

;; Scratchpad definitions are written by Impasto's settings panel. Never
;; unbind a user-owned combination.
(fn start-line [command]
  (local escaped (string.gsub command "'" "'\\''"))
  (.. "sh -c 'if command -v uwsm-app >/dev/null; then exec uwsm-app -- sh -c \"$1\"; "
      "else exec sh -c \"$1\"; fi' _ '" escaped "'"))

(fn toggle-scratchpad [name command]
  (local target (.. "special:" name))
  (local workspace (hl.get_workspace target))
  (when (and (not= command "")
             (or (not workspace) (= (. workspace :windows) 0)))
    (hl.dispatch
     (hl.dsp.exec_cmd (start-line command) {:workspace target})))
  (hl.dispatch (hl.dsp.workspace.toggle_special name)))

(local scratchpad-file (io.open (.. state "/quickshell/scratchpads.tsv")))
(when scratchpad-file
  (local contents (: scratchpad-file :read "*a"))
  (: scratchpad-file :close)
  (each [line (string.gmatch contents "[^\n]+")]
    (each [name combination label command
           (string.gmatch line "^([^#\t][^\t]*)\t([^\t]*)\t([^\t]*)\t?(.*)$")]
      (local normalized (normalize-key combination))
      (when (and (not= combination "")
                 (not (. occupied normalized)))
        (tset occupied normalized true)
        (hl.bind combination
                 (fn [] (toggle-scratchpad name command))
                 {:description
                  (.. "Workspaces · Scratchpad "
                      (if (= label "") name label))})))))

;; Lid keys are safe to register outside the monitor declaration file.
(hl.bind "switch:on:Lid Switch"
         (hl.dsp.global "quickshell:lidClosed")
         {:locked true :description "Session · Laptop lid closed"})
(hl.bind "switch:off:Lid Switch"
         (hl.dsp.global "quickshell:lidOpened")
         {:locked true :description "Session · Laptop lid opened"})
