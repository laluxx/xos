(fn run-command [command]
  (local pipe (assert (io.popen (.. command " 2>&1") "r")
                      (.. "Cannot run command: " command)))
  (local output (pipe:read "*a"))
  (local success (pipe:close))
  (assert success (.. command " failed:\n" output))
  output)

(fn active-workspace []
  (local output (run-command "hyprctl activeworkspace -j"))
  (local id (string.match output "\"id\"%s*:%s*(%d+)"))
  (assert id (.. "Cannot read active workspace from:\n" output))
  (tonumber id))

(fn press-super-digit [keycode]
  (run-command
   (.. "ydotool key --key-delay 50 125:1 "
       (tostring keycode) ":1 "
       (tostring keycode) ":0 125:0")))

(fn press-super-key [keycode]
  (run-command
   (.. "ydotool key --key-delay 50 125:1 "
       (tostring keycode) ":1 "
       (tostring keycode) ":0 125:0")))

(fn press-super-ctrl-digit [keycode]
  (run-command
   (.. "ydotool key --key-delay 50 125:1 29:1 "
       (tostring keycode) ":1 "
       (tostring keycode) ":0 29:0 125:0")))

(fn press-control-alt-arrow [keycode]
  (run-command
   (.. "ydotool key --key-delay 50 29:1 56:1 "
       (tostring keycode) ":1 "
       (tostring keycode) ":0 56:0 29:0")))

(fn press-key [keycode]
  (run-command
   (.. "ydotool key --key-delay 50 "
       (tostring keycode) ":1 "
       (tostring keycode) ":0")))

(fn workspace-keycode [workspace]
  (if (= workspace 10) 11 (+ workspace 1)))

(fn active-window-address []
  (string.match
   (run-command "hyprctl activewindow -j | jq -r '.address'")
   "([^\r\n]+)"))

(fn active-window-class []
  (string.match
   (run-command "hyprctl activewindow -j | jq -r '.class'")
   "([^\r\n]+)"))

(fn active-window-fullscreen-client []
  (tonumber
   (run-command "hyprctl activewindow -j | jq -r '.fullscreenClient'")))

(fn workspace-with-multiple-windows []
  (tonumber
   (run-command
    "hyprctl clients -j | jq -r '[group_by(.workspace.id)[] | select(length > 1 and .[0].workspace.id >= 1 and .[0].workspace.id <= 10) | .[0].workspace.id][0] // empty'")))

(local smoke-window-class
       (.. "hyprlisp-keymap-smoke-" (tostring (os.time))))
(var smoke-window-address nil)

(fn find-smoke-window-address []
  (string.match
   (run-command
    (.. "hyprctl clients -j | jq -r '[.[] | select(.class == \""
        smoke-window-class "\") | .address][0] // empty'"))
   "([^\r\n]+)"))

(fn wait-for-smoke-window []
  (var attempts 0)
  (var address (find-smoke-window-address))
  (while (and (< attempts 40) (not address))
    (os.execute "sleep 0.05")
    (set attempts (+ attempts 1))
    (set address (find-smoke-window-address)))
  (assert address "Could not create a temporary window for SUPER+J/K")
  address)

(fn firefox-workspace []
  (tonumber
   (run-command
    "hyprctl clients -j | jq -r '[.[] | select(.class == \"firefox\") | .workspace.id][0] // empty'")))

(fn wait-for-ydotoold []
  (var attempts 0)
  (var ready false)
  (while (and (< attempts 40) (not ready))
    (local result
           (table.pack
            (pcall
             (fn []
               (run-command "ydotool key --key-delay 1 125:0")
               (run-command
                "hyprctl devices -j | jq -e '.keyboards[] | select(.name == \"ydotoold-virtual-device\")' >/dev/null")))))
    (set ready (. result 1))
    (when (not ready)
      (os.execute "sleep 0.05"))
    (set attempts (+ attempts 1)))
  (assert ready "ydotoold did not become ready"))

(fn wait-for-workspace [expected digit]
  (var attempts 0)
  (var actual (active-workspace))
  (while (and (< attempts 20) (not (= actual expected)))
    (os.execute "sleep 0.05")
    (set attempts (+ attempts 1))
    (set actual (active-workspace)))
  (assert (= actual expected)
          (.. "SUPER + " digit " expected workspace " expected
              ", active workspace was " actual)))

(fn wait-for-window-change [previous]
  (var attempts 0)
  (var actual (active-window-address))
  (while (and (< attempts 40) (= actual previous))
    (os.execute "sleep 0.05")
    (set attempts (+ attempts 1))
    (set actual (active-window-address)))
  (assert (not (= actual previous))
          "SUPER + K did not focus another window"))

(fn wait-for-window [expected]
  (var attempts 0)
  (var actual (active-window-address))
  (while (and (< attempts 40) (not (= actual expected)))
    (os.execute "sleep 0.05")
    (set attempts (+ attempts 1))
    (set actual (active-window-address)))
  (assert (= actual expected)
          (.. "Window focus did not return to " expected)))

(fn wait-for-fullscreen-client [expected]
  (var attempts 0)
  (var actual (active-window-fullscreen-client))
  (while (and (< attempts 40) (not (= actual expected)))
    (os.execute "sleep 0.05")
    (set attempts (+ attempts 1))
    (set actual (active-window-fullscreen-client)))
  (assert (= actual expected)
          (.. "Expected fullscreenClient " expected
              ", got " actual)))

(local original-workspace (active-workspace))
(local original-window (active-window-address))
(assert (and (>= original-workspace 1) (<= original-workspace 10))
        "Run this test from workspaces 1 through 10 so it can restore the original workspace.")
(local daemon-was-active
       (= (os.execute "systemctl --user is-active --quiet ydotool.service") true))

(var browser-workspace nil)
(var browser-address nil)
(var browser-fullscreen-client nil)
(var fullscreen-test-active false)

(local test-result
       (table.pack
        (pcall
         (fn []
           (when (not daemon-was-active)
             (run-command "systemctl --user start ydotool.service"))
           (wait-for-ydotoold)
           (each [index test-case (ipairs [{:keycode 3 :digit 2 :workspace 2}
                                           {:keycode 11 :digit 0 :workspace 10}])]
             (local keycode (. test-case :keycode))
             (local digit (. test-case :digit))
             (local expected (. test-case :workspace))
             (press-super-digit keycode)
             (wait-for-workspace expected digit))
           (press-super-ctrl-digit 3)
           (wait-for-workspace 2 "SUPER + CTRL + 2")
           (press-control-alt-arrow 106)
           (wait-for-workspace 3 "CTRL + ALT + right")
           (press-control-alt-arrow 105)
           (wait-for-workspace 2 "CTRL + ALT + left")
           (var multi-window-workspace
                (workspace-with-multiple-windows))
           (when (not multi-window-workspace)
             (run-command
              (.. "setsid -f kitty --class "
                  smoke-window-class " --title " smoke-window-class
                  " </dev/null >/dev/null"))
             (set smoke-window-address (wait-for-smoke-window))
             (set multi-window-workspace
                  (workspace-with-multiple-windows)))
           (assert multi-window-workspace
                   "Need two windows on a numbered workspace to test SUPER+J/K")
           (press-super-digit (workspace-keycode multi-window-workspace))
           (wait-for-workspace multi-window-workspace
                               (tostring multi-window-workspace))
           (local initial-window (active-window-address))
           (press-super-key 37)
           (wait-for-window-change initial-window)
           (press-super-key 36)
           (wait-for-window initial-window)
           (set browser-workspace (firefox-workspace))
           (assert browser-workspace "Firefox window not found")
           (press-super-digit (workspace-keycode browser-workspace))
           (wait-for-workspace browser-workspace
                               (tostring browser-workspace))
           (assert (= (active-window-class) "firefox")
                   "Expected Firefox to be focused for the F11 test")
           (set browser-address (active-window-address))
           (set browser-fullscreen-client
                (active-window-fullscreen-client))
           (set fullscreen-test-active true)
           (press-key 87)
           (wait-for-fullscreen-client
            (if (= browser-fullscreen-client 2) 0 2))
           (press-key 87)
           (wait-for-fullscreen-client browser-fullscreen-client)
           (set fullscreen-test-active false)))))

(local test-ok (. test-result 1))
(local test-error (. test-result 2))

(local smoke-cleanup-result
       (table.pack
        (pcall
         (fn []
           (when smoke-window-address
             (run-command
              (.. "hyprctl dispatch 'hl.dsp.focus({window = \"address:"
                  smoke-window-address "\"})'"))
             (run-command
              "hyprctl dispatch 'hl.dsp.window.close()'"))))))

(local restore-result
       (table.pack
        (pcall
         (fn []
           (when (and fullscreen-test-active
                      browser-workspace
                      browser-address)
             (press-super-digit (workspace-keycode browser-workspace))
             (wait-for-workspace browser-workspace
                                 (tostring browser-workspace))
             (when (and (= (active-window-address) browser-address)
                        (not (= (active-window-fullscreen-client)
                                browser-fullscreen-client)))
               (press-key 87)
               (wait-for-fullscreen-client browser-fullscreen-client)))
           (local restore-digit
                  (if (= original-workspace 10)
                    11
                    (+ original-workspace 1)))
           (press-super-digit restore-digit)
           (wait-for-workspace original-workspace
                               (if (= original-workspace 10)
                                 "0"
                                 (tostring original-workspace)))
           (run-command
            (.. "hyprctl dispatch 'hl.dsp.focus({window = \"address:"
                original-window "\"})'"))
           (wait-for-window original-window)))))

(local stop-result
       (table.pack
        (pcall
         (fn []
           (when (not daemon-was-active)
             (run-command "systemctl --user stop ydotool.service"))))))

(local restore-ok (. restore-result 1))
(local restore-error (. restore-result 2))
(local smoke-cleanup-ok (. smoke-cleanup-result 1))
(local smoke-cleanup-error (. smoke-cleanup-result 2))

(local stop-ok (. stop-result 1))
(local stop-error (. stop-result 2))

(assert stop-ok stop-error)
(assert smoke-cleanup-ok smoke-cleanup-error)
(assert restore-ok restore-error)
(assert test-ok test-error)
(print "Workspace and virtual-desktop hotkeys, SUPER+J/K, and F11 fake fullscreen passed.")
