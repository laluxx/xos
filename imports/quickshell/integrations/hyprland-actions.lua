-- Optional integration for user-owned, context-independent Lua shortcuts.
-- Load once from the compositor config, then use actions.bind in place of
-- hl.bind for actions you explicitly want the Quickshell browser to invoke.
-- A callback and its actual physical binding share one implementation.
local actions = {}
local callbacks = {}
local function valid(id)
    return type(id) == "string" and #id <= 64 and id:match("^[%w_-]+$")
end

function actions.bind(id, keys, callback, flags)
    assert(valid(id), "invalid shortcut action identifier")
    assert(not callbacks[id], "duplicate shortcut action identifier")
    assert(type(callback) == "function", "pass an action function")
    flags = flags or {}
    for _, flag in ipairs({"release", "mouse", "click", "drag", "long_press", "device"}) do
        assert(not flags[flag], "physical/device-specific shortcut cannot be registered for replay")
    end
    assert(not keys:match("^switch:"), "switches cannot be replayed")
    local opts = {}
    for key, value in pairs(flags) do opts[key] = value end
    opts.description = (opts.description or id) .. " [qs-action:" .. id .. "]"
    local handle = hl.bind(keys, callback, opts)
    callbacks[id] = callback
    return handle
end

function actions.run(id)
    assert(valid(id) and callbacks[id], "unknown shortcut action")
    callbacks[id]()
end

_G.quickshell_actions = actions
return actions
