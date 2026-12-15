hl.config({input = {kb_layout = "us", kb_variant = "", kb_model = "", kb_options = "", kb_rules = "", follow_mouse = 1, sensitivity = 0, repeat_rate = 60, repeat_delay = 160, touchpad = {scroll_factor = 1.0, natural_scroll = false}, accel_profile = "flat"}, cursor = {inactive_timeout = 5}})
if hl.plugin.hyprscrolling then
  hl.config({plugin = {hyprscrolling = {column_width = 0.5, focus_fit_method = 0, fullscreen_on_one_column = false}}})
else
end
if hl.plugin.dynamic_cursors then
  hl.config({plugin = {dynamic_cursors = {enabled = true, mode = "rotate", threshold = 0, rotate = {length = 20, offset = 20.0}, tilt = {limit = 5000, activation = "negative_quadratic", window = 100}, stretch = {limit = 3000, activation = "quadratic", window = 100}, shake = {threshold = 6.0, base = 4.0, speed = 4.0, influence = 0.0, limit = 0.0, timeout = 2000, effects = false, enabled = false, ipc = false}, hyprcursor = {nearest = 1, enabled = true, resolution = -1, fallback = "clientside"}}}})
else
end
if (hl.plugin.dynamic_cursors and hl.plugin.dynamic_cursors.shape_rule) then
  hl.plugin.dynamic_cursors.shape_rule({shape = "text", rotate = {offset = 90.0}})
else
end
hl.gesture({fingers = 3, direction = "horizontal", action = "workspace"})
return hl.device({name = "epic-mouse-v1", sensitivity = -0.5})
