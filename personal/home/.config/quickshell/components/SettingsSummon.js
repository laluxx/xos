// Resolve the live window inside Hyprland, not from a stale cached client list.
// A single synchronous compositor evaluation performs both move and focus.
function request(pid, toggle) {
    if (!Number.isSafeInteger(pid) || pid <= 0) return "";
    return `local target = nil
local workspace = hl.get_active_workspace()
assert(workspace and workspace.id > 0, "No normal active workspace")
for _, window in ipairs(hl.get_windows()) do
    if window.mapped and window.pid == ${pid} and window.title == "Settings" then
        assert(not target, "Ambiguous settings window")
        target = window
    end
end
assert(target, "Settings window is not mapped")
if ${toggle === true ? "true" : "false"} and target.workspace and target.workspace.id == workspace.id then
    hl.dispatch(hl.dsp.window.close({ window = target }))
    return
end
if not target.workspace or target.workspace.id ~= workspace.id then
    hl.dispatch(hl.dsp.window.move({ workspace = workspace, window = target, follow = false }))
end
hl.dispatch(hl.dsp.focus({ window = target }))`;
}
