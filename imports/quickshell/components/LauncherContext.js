// Context targets are snapshots of intent, not delegate indexes. Model
// refreshes may reorder entries, but an ambiguous or vanished target must
// never turn into an action on a different row.
function identity(entry) {
    if (!entry) return "";
    if (entry.kind === "calculation" && typeof entry.name === "string")
        return JSON.stringify([entry.kind, entry.name, entry.subtitle]);
    if (!["app", "window", "clip", "emoji", "setting", "panel", "mode", "action", "toggle", "workspace", "notification"].includes(entry.kind)
            || typeof entry.id !== "string" || !entry.id.trim()) return "";
    return JSON.stringify([entry.kind, entry.id]);
}

function resolve(entries, key) {
    if (!key) return null;
    const matches = entries.filter(entry => identity(entry) === key);
    return matches.length === 1 ? matches[0] : null;
}

// The UI translates labels and chooses its existing service implementations.
// Only capabilities that are meaningful for the current entry are offered.
function actions(entry, pinned) {
    if (!identity(entry)) return [];
    switch (entry.kind) {
    case "app": return [
        {id:"primary", label:"Launch application", icon:"󰀻"},
        {id:"pin", label:pinned ? "Unpin from dock" : "Pin to dock", icon:pinned ? "󰐃" : "󰐅"},
        {id:"copy-name", label:"Copy application name", icon:"󰅍"},
        {id:"copy-id", label:"Copy desktop entry ID", icon:"󰈔"}];
    case "workspace": return [
        {id:"primary", label:"Focus workspace", icon:"󰕰"},
        ...(entry.canMove ? [{id:"move-window", label:"Move focused window here", icon:"󰁔", target:entry.moveAddress}] : []),
        {id:"overview", label:"Open workspace overview", icon:"󰕰"},
        {id:"copy-id", label:"Copy workspace ID", icon:"󰅍"}];
    case "window": return [
        {id:"primary", label:entry.minimized ? "Restore window" : "Focus window", icon:"󰖯"},
        {id:"copy-name", label:"Copy window title", icon:"󰅍"},
        ...(entry.windowActions ? [
            {id:entry.minimized ? "restore-window" : "minimize-window", label:entry.minimized ? "Restore window" : "Minimize window", icon:"󰖰"},
            ...(!entry.minimized ? [{id:"float-window", label:"Toggle floating", icon:"󰖯"}] : []),
            {id:"close-window", label:"Close window", icon:"󰅖", destructive:true}] : [])];
    case "clip": return [
        {id:"primary", label:"Copy again", icon:"󰅍"},
        ...(entry.file ? [{id:"open-image", label:"Open image", icon:"󰋩"}] : []),
        {id:"forget", label:"Forget clipboard entry", icon:"󰆴", destructive:true}];
    case "emoji": return [
        {id:"primary", label:"Copy emoji", icon:"󰇲"},
        {id:"copy-name", label:"Copy emoji name", icon:"󰅍"}];
    case "setting": return [
        {id:"primary", label:"Go to setting", icon:"󰒓"},
        {id:"copy-id", label:"Copy setting ID", icon:"󰅍"}];
    case "panel": return [
        {id:"primary", label:"Open panel", icon:"󰕰"},
        ...(entry.id === "now-playing" && entry.mediaKey ? [
            ...(entry.canToggle ? [{id:"media-toggle", label:entry.playing ? "Pause" : "Play", icon:"󰐊"}] : []),
            ...(entry.canPrevious ? [{id:"media-previous", label:"Previous track", icon:"󰒮"}] : []),
            ...(entry.canNext ? [{id:"media-next", label:"Next track", icon:"󰒭"}] : []),
            {id:"media-copy", label:"Copy track and artist", icon:"󰅍"}] : []),
        {id:"copy-name", label:"Copy panel name", icon:"󰅍"}];
    case "mode": return [
        {id:"primary", label:"Switch launcher mode", icon:"󰍉"},
        {id:"copy-sigil", label:"Copy mode prefix", icon:"󰅍"}];
    case "action": return [
        {id:"primary", label:"Run action", icon:"󰐊", destructive:entry.id === "clearClipboard"},
        {id:"copy-name", label:"Copy action name", icon:"󰅍"}];
    case "toggle": return [
        {id:"primary", label:entry.active ? "Toggle off / change" : "Toggle on / change", icon:entry.icon},
        ...(entry.panel ? [{id:"details", label:"Open details", icon:"󰒓"}] : []),
        {id:"copy-name", label:"Copy control name", icon:"󰅍"}];
    case "notification": return [
        ...(entry.opens ? [{id:"primary", label:"Open notification", icon:"󰂚"}] : []),
        {id:"notification-copy", label:"Copy notification text", icon:"󰅍"},
        {id:"notification-forget", label:"Remove from history", icon:"󰅖", destructive:true}];
    case "calculation": return [
        {id:"primary", label:"Copy result", icon:"󰅍"}];
    default: return [];
    }
}

function step(rows, index, delta) {
    if (!rows.length) return -1;
    if (!Number.isInteger(index) || index < 0 || index >= rows.length)
        return delta < 0 ? rows.length - 1 : 0;
    return ((index + delta) % rows.length + rows.length) % rows.length;
}

// No action can be dispatched by a stale delegate or an unsupported ID.
function choose(entries, key, id, pinned) {
    const entry = resolve(entries, key);
    if (!entry) return null;
    const action = actions(entry, pinned).find(row => row.id === id);
    return action ? {entry, action} : null;
}

function chord(event, qt, composing) {
    if (composing || event.modifiers !== qt.ControlModifier) return false;
    return event.key === qt.Key_Period;
}

// Alt+1..9 activates the exact visible action, never a stale row index.
function numberedAction(event, qt, composing, rows) {
    if (composing || event.modifiers !== qt.AltModifier || !rows) return -1;
    const index = event.key - qt.Key_1;
    return Number.isInteger(index) && index >= 0 && index < Math.min(9, rows.length) ? index : -1;
}

// Launcher mode chords are local, so they never steal system-wide Emacs keys.
function modeChord(event, qt, composing) {
    if (composing || event.modifiers !== qt.AltModifier) return "";
    const modes = [[qt.Key_A,"apps"],[qt.Key_D,"desk"],[qt.Key_W,"windows"],
        [qt.Key_C,"clipboard"],[qt.Key_E,"emoji"],[qt.Key_T,"timer"],[qt.Key_M,"calculate"],[qt.Key_U,"universal"]];
    return modes.find(pair => pair[0] === event.key)?.[1] || "";
}
