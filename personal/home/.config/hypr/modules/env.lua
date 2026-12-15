hl.env("XCURSOR_SIZE", "24")
hl.env("HYPRCURSOR_SIZE", "44")
hl.env("HYPRCURSOR_THEME", "impasto-cursor")
hl.env("XCURSOR_THEME", "Bibata-Modern-Classic")
hl.env("QT_QPA_PLATFORMTHEME", "qt6ct")
local home = os.getenv("HOME")
local config = (os.getenv("XDG_CONFIG_HOME") or (home .. "/.config"))
local function user_dirs()
  local dirs = {}
  local file = io.open((config .. "/user-dirs.dirs"))
  if file then
    local contents = file:read("*a")
    file:close()
    for line in string.gmatch(contents, "[^\n]+") do
      for name, value in string.gmatch(line, "^XDG_(%u+)_DIR=\"(.*)\"$") do
        local function _1_(rest)
          return (home .. rest)
        end
        dirs[name] = string.gsub(string.gsub(value, "^%$HOME(.*)$", _1_), "\\\\(.)", "%1")
      end
    end
  else
  end
  return dirs
end
local dirs = user_dirs()
local captures = (dirs.SCREENSHOTS or ((dirs.PICTURES or home) .. "/Screenshots"))
local recordings = (dirs.SCREENCASTS or ((dirs.VIDEOS or home) .. "/Screencasts"))
local camera = (dirs.CAMERA or ((dirs.PICTURES or home) .. "/Camera"))
hl.env("IMPASTO_CAPTURES", captures)
hl.env("HYPRSHOT_DIR", captures)
hl.env("IMPASTO_RECORDINGS", recordings)
return hl.env("IMPASTO_CAMERA", camera)
