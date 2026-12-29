// Read-only inspector projection. No command execution, window capture, or
// filesystem access. Private entries require the explicit owning source.
function permitted(entry, mode, source) {
    if (!entry) return false;
    if (entry.kind === "clip") return mode === "clipboard" || (mode === "universal" && source === "clipboard");
    if (entry.kind === "notification") return mode === "universal" && source === "notifications";
    return true;
}

function requested(preference, override, mode, help, context) {
    if (help || context || mode === "emoji") return false;
    return override === 0 ? false : override === 1 ? true :
        preference === "always" || (preference === "universal" && mode === "universal");
}

// The destination viewport, not the animated island shell, determines layout.
function layout(width, height, enabled, gap = 12) {
    width = Number.isFinite(width) ? Math.max(0, width) : 0;
    height = Number.isFinite(height) ? Math.max(0, height) : 0;
    gap = Number.isFinite(gap) ? Math.max(0, Math.min(24, gap)) : 12;
    if (!enabled || width < 240 || height < 160) return {kind:"none", width:0, height:0, right:0, bottom:0};
    if (width >= 720) {
        const panel = Math.min(300, Math.round(width * .34));
        return {kind:"side", width:panel, height, right:panel+gap, bottom:0};
    }
    if (height < 200) return {kind:"none", width:0, height:0, right:0, bottom:0};
    const panel = Math.min(116, Math.max(94, Math.round(height * .3)));
    return {kind:"compact", width, height:panel, right:0, bottom:panel+gap};
}

// Small viewports can suppress a requested preview. Use the actual layout,
// keeping the left row icon available in that fallback too.
function showRowIcons(enabled, geometry) {
    return enabled && geometry.kind === "none";
}

function clean(value, limit = 400) {
    return String(value ?? "").replace(/[\u0000-\u0008\u000b\u000c\u000e-\u001f\u007f\u202a-\u202e\u2066-\u2069]/g, "").slice(0, limit);
}
function annotation(entry) {
    if (!entry) return "";
    if (entry.kind === "app" && entry.terminal) return "Terminal";
    if (entry.kind === "window" && entry.minimized) return "Minimized";
    if (entry.kind === "toggle") return entry.active ? "On" : "Off";
    if (entry.id === "now-playing") return entry.playing ? "Playing" : "Paused";
    return "";
}
function key(entry) {
    if (!entry) return "";
    return JSON.stringify([entry.kind, entry.id || entry.name, entry.mediaKey || ""]);
}
function model(entry, mode, source, extra = {}) {
    if (!permitted(entry, mode, source)) return null;
    const facts = [];
    function add(label, value) { const text = clean(value, 600); if (text) facts.push({label, text}); }
    const kind = entry.id === "now-playing" ? "media" : entry.kind;
    const headings = {app:"Application", window:"Window", workspace:"Workspace", media:"Now playing", setting:"Setting", clip:"Clipboard", notification:"Notification", toggle:"Quick control", panel:"Panel", action:"Command", mode:"Search mode", command:"Command", calculation:"Calculator", timer:"Timer"};
    if (kind === "app") {
        add("Desktop entry", entry.id);
        add("Type", entry.genericName);
        add("Category", Array.isArray(entry.categories) ? entry.categories.join(" · ") : "");
        add("Executable", entry.exec);
        add("Dock", extra.pinned ? "Pinned" : "Not pinned");
        add("Running windows", extra.windows);
    } else if (kind === "window") {
        add("Application", extra.application);
        add("Workspace", extra.workspace);
        add("State", entry.minimized ? "Minimized" : extra.windowState);
    } else if (kind === "workspace") {
        add("Applications", extra.applications);
        add("Windows", extra.windows);
    } else if (kind === "media") {
        add("Album", extra.album); add("Player", extra.player);
        add("Playback", entry.playing ? "Playing" : "Paused");
    } else if (kind === "setting") {
        add("Current value", extra.reading); add("Destination", entry.id);
        if (extra.disabled) add("Availability", "Enable music wallpaper first");
    } else if (kind === "clip") {
        add("Content", extra.body); add("Type", extra.mime);
    } else if (kind === "notification") {
        add("Message", entry.searchText); add("Application", entry.subtitle);
    } else if (kind === "toggle") {
        add("State", entry.active ? "On" : "Off");
    } else if (kind === "command") {
        // Display only the existing description, never infer an executable.
        add("Action", entry.subtitle);
    }
    return {key:key(entry), kind, heading:headings[kind] || "Result", title:clean(entry.name),
        subtitle:clean(entry.subtitle), icon:entry.icon || "󰍉", picture:extra.picture || "", facts};
}
