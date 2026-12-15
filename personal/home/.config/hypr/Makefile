FENNEL ?= fennel
FENNEL_FLAGS ?= --plugin './lisp/hyprlisp-reader.fnl' --add-macro-path './lisp/?.fnl'
CXX ?= c++
HYPRLAND_CFLAGS ?= $(shell pkg-config --cflags hyprland lua)
LUA_LIBS ?= $(shell pkg-config --libs lua)

.PHONY: compile test native-plugin leaves animation-leaves

MODULES = monitors autostart env look animations input keybinds windowrules programs
MODULE_LUA = $(addprefix modules/,$(addsuffix .lua,$(MODULES)))

compile: hyprland.lua $(MODULE_LUA)

hyprland.lua: hyprland.fnl $(MODULE_LUA) lisp/hyprlisp.fnl lisp/hyprlisp/api.fnl lisp/hyprlisp/native.fnl lisp/hyprlisp-reader.fnl
	$(FENNEL) $(FENNEL_FLAGS) --compile $< > $@.tmp && mv $@.tmp $@

modules/%.lua: modules/%.fnl lisp/hyprlisp.fnl lisp/hyprlisp-reader.fnl
	$(FENNEL) $(FENNEL_FLAGS) --compile $< > $@.tmp && mv $@.tmp $@

native-plugin: build/hyprlisp-native.so

build/hyprlisp-native.so: native/hyprlisp_native.cpp
	mkdir -p $(@D)
	$(CXX) -std=c++23 -fPIC -shared $(HYPRLAND_CFLAGS) $< $(LUA_LIBS) -o $@

leaves:
	$(FENNEL) scripts/hl-leaves.fnl

animation-leaves:
	hyprctl animations -j | jq -r '.[0][] | .name' | sort

test: hyprland.lua
	hyprctl reload
	$(FENNEL) $(FENNEL_FLAGS) tests/keymap-syntax.fnl
	$(FENNEL) $(FENNEL_FLAGS) tests/animations-syntax.fnl
	$(FENNEL) $(FENNEL_FLAGS) tests/virtual-desktops-syntax.fnl
	$(FENNEL) $(FENNEL_FLAGS) tests/hyprland-api.fnl
	$(FENNEL) $(FENNEL_FLAGS) tests/api-leaves.fnl
	$(FENNEL) $(FENNEL_FLAGS) tests/native-api-syntax.fnl
	$(FENNEL) tests/workspace-hotkeys.fnl
