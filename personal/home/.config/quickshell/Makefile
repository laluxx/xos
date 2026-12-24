QMLLINT ?= $(or $(firstword $(wildcard /usr/lib/qt6/bin/qmllint /usr/lib64/qt6/bin/qmllint)),qmllint)

.PHONY: check test doctor bind lint

check: preflight test native-if-available

test:
	@node --test tests/*.test.cjs
	@PYTHONDONTWRITEBYTECODE=1 python3 -m unittest discover -s tests -p 'test_*.py'

doctor:
	@printf '%s\n' 'Quickshell integration / Cycle 44'
	@command -v node || true
	@command -v python3 || true
	@command -v qs || command -v quickshell || true
	@command -v qmllint || true
	@python3 scripts/build_contour_shader.py --check-tool || true
	@python3 -c "import PIL" 2>/dev/null || printf "%s\n" "Pillow unavailable: artwork palette uses theme fallback; raster Quick Look disabled"
	@python3 scripts/terminal_dependencies.py || true
	@command -v cava || printf "%s\n" "Cava unavailable: install cava to enable live visualization"
	@printf 'WAYLAND_DISPLAY=%s\n' "$$WAYLAND_DISPLAY"
	@printf 'HYPRLAND_INSTANCE_SIGNATURE=%s\n' "$$HYPRLAND_INSTANCE_SIGNATURE"
	@python3 scripts/launcher_bindings.py
	@PYTHONDONTWRITEBYTECODE=1 python3 scripts/qml_audit.py

# Explicitly opt in to replacing only the three requested runtime binds.
bind:
	@python3 scripts/launcher_bindings.py --apply

# Run on the real Quickshell/Qt installation. Existing configuration warnings
# are not hidden and this is separate from the portable policy tests.
lint:
	@$(QMLLINT) -I . components/LauncherScrollBar.qml bar/island/LauncherPanel.qml services/LauncherService.qml shell.qml Commands.qml

.PHONY: verify-cycle lint-motion

verify-cycle:
	@python3 scripts/cycle_delta.py

# Focused native validation; run in the actual Quickshell environment.
lint-motion:
	@$(QMLLINT) -I . theme/Theme.qml theme/MotionNumber.qml theme/MotionColor.qml components/SelectionPlate.qml components/StateLayer.qml bar/widgets/DynamicIsland.qml bar/widgets/WorkspacesWidget.qml bar/island/SessionPanel.qml settings/AppearanceSection.qml

.PHONY: snapshot
snapshot:
	@python3 scripts/environment_snapshot.py

.PHONY: lint-visual
lint-visual:
	@$(QMLLINT) -I . theme/Theme.qml components/ActionSurface.qml components/StateLayer.qml components/IconButton.qml components/PillButton.qml components/ToggleSwitch.qml components/ValueSlider.qml components/SettingSlider.qml components/SegmentedControl.qml components/TabStrip.qml settings/VisualLanguageSettings.qml settings/AppearanceSection.qml

.PHONY: lint-interaction
lint-interaction:
	@$(QMLLINT) -I . components/PanelFocus.qml components/ActionSurface.qml components/QuickTile.qml bar/island/controls/TopButtons.qml bar/island/LauncherPanel.qml bar/island/SessionPanel.qml bar/island/ControlsPanel.qml bar/widgets/DynamicIsland.qml bar/Bar.qml settings/SettingsPanel.qml Commands.qml

.PHONY: lint-render
lint-render:
	@$(QMLLINT) -I . components/ArtworkBackdrop.qml components/AnimatedLabel.qml components/WorkspacePlate.qml components/StateLayer.qml components/CoverArt.qml bar/widgets/DynamicIsland.qml bar/widgets/WorkspacesWidget.qml bar/island/MediaPanel.qml desktop/Desktop.qml settings/MusicWallpaperSettings.qml settings/BarSection.qml

.PHONY: preflight verify-stack native-if-available check-native lint-startup

preflight:
	@PYTHONDONTWRITEBYTECODE=1 python3 scripts/qml_audit.py

verify-stack:
	@PYTHONDONTWRITEBYTECODE=1 python3 scripts/qml_audit.py --strict

native-if-available:
	@python3 scripts/native_check.py

# Explicit, mandatory native check; this does not start the live shell.
check-native: preflight
	@python3 scripts/native_check.py --required
	@$(MAKE) lint-startup lint-context lint-universal lint-surfaces lint-keymap lint-preview lint-desktop-focus lint-visualizer lint-artwork lint-motion lint-performance lint-command lint-wallpaper-pomodoro lint-cycle30 lint-annotation lint-utilities lint-navigation

lint-startup:
	@$(QMLLINT) -I . shell.qml bar/Bar.qml bar/widgets/DynamicIsland.qml components/PanelFocus.qml bar/island/KeysPanel.qml bar/island/KeysWindow.qml services/ShortcutService.qml

.PHONY: lint-keys
lint-keys:
	@$(QMLLINT) -I . bar/island/KeysPanel.qml bar/island/KeysWindow.qml services/ShortcutService.qml shell.qml

.PHONY: lint-settings
lint-settings:
	@$(QMLLINT) -I . settings/*.qml components/SettingField.qml components/SettingLabel.qml components/LauncherScrollBar.qml dock/Dock.qml bar/Bar.qml bar/island/IslandState.qml bar/island/OsdLayer.qml bar/widgets/DynamicIsland.qml Commands.qml shell.qml

# Recovery is deliberately separate from the incremental delta.
.PHONY: recovery-plan recovery-apply
recovery-plan:
	@test -n "$(BUNDLE)" || { echo 'Set BUNDLE=/path/to/quickshell-recovery-31.tar.gz'; exit 1; }
	@python3 scripts/install_release.py "$(BUNDLE)" --root .
recovery-apply:
	@test -n "$(BUNDLE)" || { echo 'Set BUNDLE=/path/to/quickshell-recovery-31.tar.gz'; exit 1; }
	@python3 scripts/install_release.py "$(BUNDLE)" --root . --apply

.PHONY: lint-context
lint-context:
	@$(QMLLINT) -I . bar/island/LauncherPanel.qml services/LauncherService.qml bar/widgets/DynamicIsland.qml settings/SettingsWindow.qml shell.qml

.PHONY: bind-plan bind-more
bind-plan:
	@python3 scripts/extended_bindings.py
bind-more:
	@python3 scripts/extended_bindings.py --apply

.PHONY: lint-universal
lint-universal:
	@$(QMLLINT) -I . services/LauncherService.qml services/SettingsService.qml bar/island/LauncherPanel.qml settings/LauncherSection.qml shell.qml

.PHONY: lint-surfaces
lint-surfaces:
	@$(QMLLINT) -I . dock/Dock.qml dock/DockMenu.qml bar/widgets/WorkspacesWidget.qml bar/island/controls/NotificationList.qml bar/island/MediaPanel.qml services/LauncherService.qml services/ModuleService.qml bar/Bar.qml bar/widgets/DynamicIsland.qml

.PHONY: lint-keymap
lint-keymap:
	@$(QMLLINT) -I . components/KeyGuide.qml bar/island/LauncherPanel.qml bar/island/KeysPanel.qml bar/island/SessionPanel.qml dock/DockMenu.qml settings/SettingsPanel.qml

.PHONY: lint-preview
lint-preview:
	@$(QMLLINT) -I . components/LauncherInspector.qml bar/island/LauncherPanel.qml services/LauncherService.qml services/SettingsService.qml settings/LauncherSection.qml bar/widgets/DynamicIsland.qml

.PHONY: lint-desktop-focus bench-launcher
lint-desktop-focus:
	@$(QMLLINT) -I . desktop/Desktop.qml services/DesktopService.qml services/WallpaperService.qml services/ControlsService.qml services/LauncherService.qml settings/LauncherSection.qml bar/island/LauncherPanel.qml shell.qml Commands.qml

bench-launcher:
	@node scripts/bench_launcher.cjs

.PHONY: lint-visualizer
lint-visualizer:
	@$(QMLLINT) -I . desktop/PerimeterSpectrum.qml desktop/SpectrumContour.qml desktop/ContourShader.qml theme/MotionScalar.qml desktop/SpectrumBars.qml desktop/Desktop.qml desktop/EdgeSpectrum.qml services/CavaService.qml services/SettingsService.qml settings/WidgetsSection.qml services/ControlsService.qml bar/island/LauncherPanel.qml Commands.qml

.PHONY: bench-spectrum
bench-spectrum:
	@node scripts/bench_spectrum.cjs

.PHONY: lint-artwork
lint-artwork:
	@$(QMLLINT) -I . services/ArtworkService.qml components/ArtworkBackdrop.qml settings/MusicWallpaperSettings.qml desktop/Desktop.qml desktop/PerimeterSpectrum.qml settings/WidgetsSection.qml bar/island/MediaPanel.qml Commands.qml

.PHONY: probe-spectrum
# Read-only measurement of a running shell; does not start or stop it.
probe-spectrum:
	@python3 scripts/probe_spectrum.py

.PHONY: build-contour-shader bind-visualizer-plan bind-visualizer
build-contour-shader:
	@python3 scripts/build_contour_shader.py

bind-visualizer-plan:
	@python3 scripts/extended_bindings.py --visualizer
bind-visualizer:
	@python3 scripts/extended_bindings.py --visualizer --apply

.PHONY: bench-contour
bench-contour:
	@node scripts/bench_contour.cjs

.PHONY: lint-performance performance-status
lint-performance:
	@$(QMLLINT) -I . bar/Bar.qml bar/BarReserve.qml bar/widgets/BarZone.qml bar/widgets/DynamicIsland.qml bar/island/IslandState.qml dock/Dock.qml desktop/Desktop.qml desktop/PerimeterSpectrum.qml desktop/SpectrumContour.qml deck/Deck.qml components/ArtworkBackdrop.qml services/StatsService.qml services/CavaService.qml services/ArtworkService.qml Commands.qml shell.qml

performance-status:
	@qs -p "$(CURDIR)/shell.qml" ipc call performance status

.PHONY: bind-command-plan bind-command profile-shell lint-command
bind-command-plan:
	@python3 scripts/bind_command.py
bind-command:
	@python3 scripts/bind_command.py --apply
profile-shell:
	@python3 scripts/profile_shell.py
lint-command:
	@$(QMLLINT) -I . bar/island/CommandPanel.qml services/CommandService.qml settings/SettingsWindow.qml Commands.qml shell.qml

.PHONY: bench-command
bench-command:
	@PYTHONDONTWRITEBYTECODE=1 python3 scripts/bench_command.py

.PHONY: profile-reload bench-reload-cache wallpaper-daemon wallpaper-daemon-args lint-wallpaper-pomodoro
# Explicit opt-in: this target reloads the current shell three times.
profile-reload:
	@python3 scripts/profile_reload.py --apply
bench-reload-cache:
	@PYTHONDONTWRITEBYTECODE=1 python3 scripts/bench_reload_cache.py --apply
wallpaper-daemon:
	@python3 scripts/awww_options.py start
wallpaper-daemon-args:
	@python3 scripts/awww_options.py args
lint-wallpaper-pomodoro:
	@$(QMLLINT) -I . settings/AppearanceSection.qml services/WallpaperService.qml services/TimerService.qml bar/island/PomodoroPanel.qml Commands.qml shell.qml

.PHONY: spotify-login spotify-logout bench-workspaces lint-cycle30 release-check
spotify-login:
	@python3 scripts/spotify_library.py login "$(CLIENT_ID)"
spotify-logout:
	@python3 scripts/spotify_library.py logout
bench-workspaces:
	@node scripts/bench_workspaces.cjs
lint-cycle30:
	@$(QMLLINT) -I . bar/widgets/WorkspacesWidget.qml bar/widgets/BarZone.qml bar/island/MediaPanel.qml components/SpotifyFavourite.qml services/SpotifyLibraryService.qml settings/WorkspaceStyles.qml settings/BarSection.qml
release-check: check verify-cycle verify-stack

.PHONY: bind-annotation-plan bind-annotation annotation-font lint-annotation bench-annotation
bind-annotation-plan:
	@python3 scripts/bind_annotation.py
bind-annotation:
	@python3 scripts/bind_annotation.py --apply
annotation-font:
	@python3 scripts/install_annotation_font.py
lint-annotation:
	@$(QMLLINT) -I . annotation/AnnotationController.qml annotation/AnnotationOverlay.qml settings/SettingsWindow.qml services/LauncherService.qml shell.qml Commands.qml
bench-annotation:
	@node scripts/bench_annotation.cjs

.PHONY: bind-utilities-plan bind-utilities lint-utilities
bind-utilities-plan:
	@python3 scripts/bind_utilities.py
bind-utilities:
	@python3 scripts/bind_utilities.py --apply
lint-utilities:
	@$(QMLLINT) -I . bar/island/TerminalPanel.qml bar/island/FilesPanel.qml bar/island/ChangelogPanel.qml services/IslandTerminalService.qml services/IslandFilesService.qml settings/IslandUtilitySettings.qml Commands.qml shell.qml

.PHONY: lint-navigation test-navigation release-generate release-pack release-verify
lint-navigation:
	@$(QMLLINT) -I . theme/MotionScalar.qml components/IslandPanelHeader.qml bar/island/MotionInspectorPanel.qml components/IslandReader.qml components/IslandFilePreview.qml bar/island/NotesPanel.qml services/IslandFilesService.qml bar/island/ReloadLogPanel.qml bar/island/CommandPanel.qml bar/island/IslandState.qml bar/widgets/DynamicIsland.qml bar/island/FilesPanel.qml bar/island/TerminalPanel.qml bar/island/ChangelogPanel.qml bar/island/LauncherPanel.qml services/IslandTerminalService.qml services/LauncherService.qml services/SettingsService.qml settings/IslandUtilitySettings.qml Commands.qml
test-navigation:
	@node --test tests/cycle35*.test.cjs tests/cycle36*.test.cjs tests/cycle37*.test.cjs tests/cycle38*.test.cjs tests/cycle39*.test.cjs tests/cycle40*.test.cjs
release-generate:
	@test -n "$(CYCLE)" && test -n "$(BASELINE)"
	@python3 scripts/release_cycle.py generate --cycle "$(CYCLE)" --baseline "$(BASELINE)" $(if $(RECOVERY_BASELINE),--recovery-baseline "$(RECOVERY_BASELINE)") $(if $(WRITE),--write)
release-pack:
	@test -n "$(CYCLE)" && test -n "$(ARCHIVE)"
	@python3 scripts/release_cycle.py pack --cycle "$(CYCLE)" --output "$(ARCHIVE)"
release-verify:
	@test -n "$(ARCHIVE)" && test -n "$(BASELINE)"
	@python3 scripts/release_cycle.py verify --archive "$(ARCHIVE)" --baseline "$(BASELINE)" --root .

.PHONY: bench-reader
bench-reader:
	@node scripts/bench_reader.cjs

.PHONY: bench-motion
bench-motion:
	@node scripts/bench_motion.cjs $(if $(BASELINE),"$(BASELINE)/theme/MorphGeometry.js")

.PHONY: check-reader-native
check-reader-native:
	@python3 tests/cycle36-reader-native.py

.PHONY: terminal-deps test-terminal bench-terminal
terminal-deps:
	@python3 scripts/terminal_dependencies.py --install
test-terminal:
	@PYTHONPATH="$(CURDIR)/.terminal-python$${PYTHONPATH:+:$$PYTHONPATH}" PYTHONDONTWRITEBYTECODE=1 python3 -m unittest discover -s tests -p 'test_terminal*.py'
	@node --test tests/cycle37-terminal.test.cjs tests/cycle35-actions.test.cjs
bench-terminal:
	@python3 scripts/bench_terminal.py

.PHONY: bind-workspace-plan bind-workspace test-files
bind-workspace-plan:
	@python3 scripts/bind_workspace.py
bind-workspace:
	@python3 scripts/bind_workspace.py --apply
test-files:
	@node --test tests/cycle38*.test.cjs tests/cycle39*.test.cjs tests/cycle40*.test.cjs
	@PYTHONDONTWRITEBYTECODE=1 python3 -m unittest discover -s tests -p "test_file*.py"

# Actual native configuration startup, in a disposable Wayland sandbox.
# This is intentionally mandatory when invoked; missing runtime fails the gate.
.PHONY: check-headless release-check-native
check-headless:
	@python3 scripts/headless_smoke.py

release-check-native: check-native check-headless verify-cycle


# Opt-in power keyboard bank; no shell or compositor reload.
.PHONY: bind-power-list bind-power-plan bind-power bind-usage check-keyguide-native
bind-power-list:
	@python3 scripts/bind_power.py --list
bind-power-plan:
	@python3 scripts/bind_power.py
bind-power:
	@python3 scripts/bind_power.py --apply
bind-usage:
	@python3 scripts/bind_power.py --apply --usage-only
check-keyguide-native:
	@python3 tests/cycle45-keyguide-native.py

# Global ranking includes actual dispatch rows and typo work, not just scoring.
.PHONY: bench-palette test-performance
bench-palette:
	@node scripts/bench_palette.cjs $(if $(BASELINE),"$(BASELINE)/components/UniversalSearch.js")
test-performance:
	@node --test tests/cycle46-performance.test.cjs tests/cycle36-motion.test.cjs tests/cycle42-palette.test.cjs
