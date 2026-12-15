;; -*- mode: fennel; -*-
;; Package: hyprland-config
;; Source of truth for the generated Hyprland Lua entry point.

;; Hyprland provides `hl` inside its Lua runtime. Outside Hyprland, compile the
;; Fennel sources instead of trying to execute compositor API calls.
(local hl _G.hl)
(when (not= (type hl) "table")
  (os.exit (if (os.execute "make -s compile") 0 1)))

;; Keep Impasto's per-module custom override hook; only generated Lua is
;; installed for the managed modules.
(fn load-module [name]
  (require (.. "modules." name))
  (local custom (.. "custom." name))
  (when (package.searchpath custom package.path)
    (require custom)))

(load-module "monitors")
(load-module "autostart")
(load-module "env")
(load-module "look")
(load-module "animations")
(load-module "input")
(load-module "keybinds")
(load-module "windowrules")
