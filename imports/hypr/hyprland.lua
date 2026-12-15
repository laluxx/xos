local hl = _G.hl
if (type(hl) ~= "table") then
  local function _1_(...)
    if os.execute("make -s compile") then
      return 0
    else
      return 1
    end
  end
  os.exit(_1_(...))
else
end
local function load_module(name)
  require(("modules." .. name))
  local custom = ("custom." .. name)
  if package.searchpath(custom, package.path) then
    return require(custom)
  else
    return nil
  end
end
load_module("monitors")
load_module("autostart")
load_module("env")
load_module("look")
load_module("animations")
load_module("input")
load_module("keybinds")
return load_module("windowrules")
