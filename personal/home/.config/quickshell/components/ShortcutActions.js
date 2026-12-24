// An executable row retains its exact binding. Never reconstruct an action
// from a folded label or synthesize keyboard input into the user's desktop.
const direct = {
    "Quickshell · Applications (direct IPC)": "launcher",
    "Quickshell · Open applications (direct IPC)": "launcherOpen",
    "Quickshell · Session (direct IPC)": "session",
    "Quickshell · Desktop focus (direct IPC)": "desktopFocus"
};

const extraDirect = {
    "Quickshell · Power keys · Application usage history": {action:"screentime", suffix:"ipc call panel open screentime"},
    "Quickshell · System overview (direct IPC)": {action:"overview", suffix:"ipc call panel toggle overview"},
    "Quickshell · Appearance workspace (direct IPC)": {action:"appearance", suffix:"ipc call panel toggle appearance"},
    "Quickshell · Emoji search (direct IPC)": {action:"search-emoji", suffix:"ipc call panel search emoji"},
    "Quickshell · Timer search (direct IPC)": {action:"search-timer", suffix:"ipc call panel search timer"},
    "Quickshell · Clipboard search (direct IPC)": {action:"search-clipboard", suffix:"ipc call panel search clipboard"},
    "Quickshell · Calculator search (direct IPC)": {action:"search-calculate", suffix:"ipc call panel search calculate"},
    "Quickshell · Desktop actions (direct IPC)": {action:"search-desk", suffix:"ipc call panel search desk"},
    "Quickshell · Previous track (direct IPC)": {action:"media-previous-track", suffix:"ipc call panel mediaAction media-previous-track"},
    "Quickshell · Play or pause (direct IPC)": {action:"media-play-pause", suffix:"ipc call panel mediaAction media-play-pause"},
    "Quickshell · Next track (direct IPC)": {action:"media-next-track", suffix:"ipc call panel mediaAction media-next-track"},
    "Quickshell · Media workspace (direct IPC)": {action:"media", suffix:"ipc call panel toggle player"},
    "Quickshell · System statistics (direct IPC)": {action:"stats", suffix:"ipc call panel toggle stats"},
    "Quickshell · Launcher search (direct IPC)": {action:"launcherOpen", suffix:"ipc call panel launch"},
    "Quickshell · File workspace (direct IPC)": {action:"islandFiles", suffix:"ipc call panel open files"},
    "Quickshell · Keyboard workspace (direct IPC)": {action:"keys", suffix:"ipc call panel toggle keys"},
    "Quickshell · Board workspace (direct IPC)": {action:"board", suffix:"ipc call panel toggle board"},
    "Quickshell · Notes workspace (direct IPC)": {action:"notes", suffix:"ipc call panel toggle notes"},
    "Quickshell · Pomodoro workspace (direct IPC)": {action:"pomodoro", suffix:"ipc call panel open pomodoro"},
    "Quickshell · Control workspace (direct IPC)": {action:"controls", suffix:"ipc call panel toggle controls"},
    "Quickshell · Universal search (direct IPC)": {action:"search-universal", suffix:"ipc call panel search universal"},
    "Quickshell · Window search (direct IPC)": {action:"search-windows", suffix:"ipc call panel search windows"},
    "Quickshell · Island terminal (direct IPC)": {action:"islandTerminal", suffix:"ipc call panel open terminal"},
    "Quickshell · Island files (direct IPC)": {action:"islandFiles", suffix:"ipc call panel open files"},
    "Quickshell · Changelog (direct IPC)": {action:"changelog", suffix:"ipc call panel open changelog"},
    "Quickshell · Annotation (direct IPC)": {action:"annotation", suffix:"ipc call panel annotation"},
    "Quickshell · Pomodoro (direct IPC)": {action:"pomodoro", suffix:"ipc call panel open pomodoro"},
    "Quickshell · Shell command (direct IPC)": {action:"shellCommand", suffix:"ipc call panel command"},
    "Quickshell · Extra A (direct IPC)": {action:"appearance", suffix:"ipc call panel toggle appearance"},
    "Quickshell · Extra B (direct IPC)": {action:"board", suffix:"ipc call panel toggle board"},
    "Quickshell · Extra D (direct IPC)": {action:"search-desk", suffix:"ipc call panel search desk"},
    "Quickshell · Extra E (direct IPC)": {action:"search-emoji", suffix:"ipc call panel search emoji"},
    "Quickshell · Extra F (direct IPC)": {action:"search-windows", suffix:"ipc call panel search windows"},
    "Quickshell · Extra I (direct IPC)": {action:"controls", suffix:"ipc call panel toggle controls"},
    "Quickshell · Extra K (direct IPC)": {action:"keys", suffix:"ipc call panel toggle keys"},
    "Quickshell · Extra M (direct IPC)": {action:"media", suffix:"ipc call panel toggle player"},
    "Quickshell · Extra N (direct IPC)": {action:"notes", suffix:"ipc call panel toggle notes"},
    "Quickshell · Extra O (direct IPC)": {action:"overview", suffix:"ipc call panel toggle overview"},
    "Quickshell · Extra P (direct IPC)": {action:"palette", suffix:"ipc call panel toggle palette"},
    "Quickshell · Extra S (direct IPC)": {action:"stats", suffix:"ipc call panel toggle stats"},
    "Quickshell · Extra T (direct IPC)": {action:"search-timer", suffix:"ipc call panel search timer"},
    "Quickshell · Extra U (direct IPC)": {action:"search-universal", suffix:"ipc call panel search universal"},
    "Quickshell · Extra V (direct IPC)": {action:"search-clipboard", suffix:"ipc call panel search clipboard"},
    "Quickshell · Extra Y (direct IPC)": {action:"search-calculate", suffix:"ipc call panel search calculate"},
    "Quickshell · Extra W (direct IPC)": {action:"connectivity", suffix:"ipc call panel toggle wifi"},
    "Quickshell · Extra C (direct IPC)": {action:"visualizer-toggle", suffix:"ipc call panel visualizer toggle"},
    "Quickshell · Extra G (direct IPC)": {action:"visualizer-glow", suffix:"ipc call panel visualizer glow"},
    "Quickshell · Extra H (direct IPC)": {action:"visualizer-settings", suffix:"ipc call panel visualizer settings"},
    "Quickshell · Extra J (direct IPC)": {action:"visualizer-composition", suffix:"ipc call panel visualizer composition"},
    "Quickshell · Extra L (direct IPC)": {action:"visualizer-style", suffix:"ipc call panel visualizer style"},
    "Quickshell · Extra Q (direct IPC)": {action:"visualizer-palette", suffix:"ipc call panel visualizer palette"},
    "Quickshell · Extra R (direct IPC)": {action:"visualizer-motion", suffix:"ipc call panel visualizer motion"},
    "Quickshell · Extra X (direct IPC)": {action:"visualizer-gain-up", suffix:"ipc call panel visualizer gain-up"},
    "Quickshell · Extra Z (direct IPC)": {action:"visualizer-gain-down", suffix:"ipc call panel visualizer gain-down"}
};
// Optional Super+Alt digit bank, distinct from the existing letter bank.
Object.assign(extraDirect, {
    "Quickshell · Visualizer 1 (direct IPC)": {action:"visualizer-contour-style", suffix:"ipc call panel visualizer contour-style"},
    "Quickshell · Visualizer 2 (direct IPC)": {action:"visualizer-contour-halo", suffix:"ipc call panel visualizer contour-halo"},
    "Quickshell · Visualizer 3 (direct IPC)": {action:"visualizer-contour-fill", suffix:"ipc call panel visualizer contour-fill"},
    "Quickshell · Visualizer 4 (direct IPC)": {action:"visualizer-contour-depth-up", suffix:"ipc call panel visualizer contour-depth-up"},
    "Quickshell · Visualizer 5 (direct IPC)": {action:"visualizer-contour-depth-down", suffix:"ipc call panel visualizer contour-depth-down"},
    "Quickshell · Visualizer 6 (direct IPC)": {action:"visualizer-contour-width-up", suffix:"ipc call panel visualizer contour-width-up"},
    "Quickshell · Visualizer 7 (direct IPC)": {action:"visualizer-contour-width-down", suffix:"ipc call panel visualizer contour-width-down"},
    "Quickshell · Visualizer 8 (direct IPC)": {action:"visualizer-contour-phase", suffix:"ipc call panel visualizer contour-phase"},
    "Quickshell · Visualizer 9 (direct IPC)": {action:"visualizer-contour-mapping", suffix:"ipc call panel visualizer contour-mapping"},
    "Quickshell · Visualizer F1 (direct IPC)": {action:"visualizer-profile-aurora", suffix:"ipc call panel visualizer profile-aurora"},
    "Quickshell · Visualizer F2 (direct IPC)": {action:"visualizer-profile-minimal", suffix:"ipc call panel visualizer profile-minimal"},
    "Quickshell · Visualizer F3 (direct IPC)": {action:"visualizer-profile-pulse", suffix:"ipc call panel visualizer profile-pulse"},
    "Quickshell · Visualizer F4 (direct IPC)": {action:"visualizer-profile-ambient", suffix:"ipc call panel visualizer profile-ambient"},
    "Quickshell · Visualizer F5 (direct IPC)": {action:"visualizer-profile-classic", suffix:"ipc call panel visualizer profile-classic"},
    "Quickshell · Visualizer F6 (direct IPC)": {action:"visualizer-profile-economy", suffix:"ipc call panel visualizer profile-economy"},
    "Quickshell · Visualizer F7 (direct IPC)": {action:"visualizer-profile-next", suffix:"ipc call panel visualizer profile-next"},
    "Quickshell · Visualizer F8 (direct IPC)": {action:"visualizer-profile-previous", suffix:"ipc call panel visualizer profile-previous"},
    "Quickshell · Visualizer F9 (direct IPC)": {action:"visualizer-profile-undo", suffix:"ipc call panel visualizer profile-undo"},
    "Quickshell · Visualizer F10 (direct IPC)": {action:"visualizer-audio-adaptive", suffix:"ipc call panel visualizer audio-adaptive"},
    "Quickshell · Visualizer F11 (direct IPC)": {action:"visualizer-audio-transient", suffix:"ipc call panel visualizer audio-transient"},
    "Quickshell · Visualizer 0 (direct IPC)": {action:"visualizer-contour-rate", suffix:"ipc call panel visualizer contour-rate"}
});
const excluded = ["superTap", "workspaceNumber", "capture", "captureRegion",
    "captureWindow", "captureScreen", "captureEdit", "captureText", "record", "picker"];

function identity(bind) {
    return JSON.stringify([bind.description || "", bind.key || "", bind.keycode || 0,
        bind.modmask || 0, bind.submap || "", bind.dispatcher || "", bind.arg || "",
        !!bind.release, !!bind.mouse, !!bind.longPress, !!bind.long_press, !!bind.click,
        !!bind.drag, !!bind.non_consuming, bind.device || ""]);
}

function plan(bind, catalogue, all) {
    if (!bind || all.filter(other => identity(other) === identity(bind)).length !== 1)
        return { reason: "Ambiguous binding" };
    if (bind.submap && bind.submap !== "default") return { reason: "Requires its keymap" };
    if (bind.release || bind.mouse || bind.longPress || bind.long_press || bind.click || bind.drag
            || bind.device || /^(mouse|switch:)/i.test(bind.key || ""))
        return { reason: "Requires physical input" };
    const desc = bind.description || "";
    const registered = / \[qs-action:([A-Za-z0-9_-]{1,64})\]$/.exec(desc);
    if (bind.dispatcher === "__lua" && registered) {
        if (all.filter(other => (other.description || "").endsWith(registered[0])).length !== 1)
            return { reason: "Ambiguous registered action" };
        // Only a restricted identifier crosses the Lua boundary; the callback
        // was installed explicitly by the user's compositor configuration.
        return { kind: "registered", args: ["hyprctl", "eval",
            `assert(_G.quickshell_actions, "action registry missing").run("${registered[1]}")`], confirm: true };
    }
    const extra = Object.prototype.hasOwnProperty.call(extraDirect, desc) ? extraDirect[desc] : null;
    if (extra) {
        if (bind.dispatcher !== "__lua" && (bind.dispatcher !== "exec" || !String(bind.arg || "").endsWith(extra.suffix)))
            return { reason: "Different command" };
        if (all.filter(other => other.description === desc).length !== 1)
            return { reason: "Ambiguous shell action" };
        return { kind: "shell", action: extra.action };
    }
    const known = catalogue.find(item => item.description === desc);
    const action = Object.prototype.hasOwnProperty.call(direct, desc) ? direct[desc] : known?.name;
    // The modern compositor exposes its Lua callbacks as opaque __lua entries.
    // Only the shell's own stable description contract is understood here.
    if (action && (bind.dispatcher === "__lua" || bind.dispatcher === "global"
            || (Object.prototype.hasOwnProperty.call(direct, desc) && bind.dispatcher === "exec"))) {
        if (excluded.includes(action)) return { reason: "Use the original shortcut" };
        if (all.filter(other => other.description === desc).length !== 1)
            return { reason: "Ambiguous shell action" };
        if (bind.dispatcher === "global" && !String(bind.arg || "").endsWith(":" + action))
            return { reason: "Different global action" };
        if (bind.dispatcher === "exec" && !String(bind.arg || "").endsWith(action === "launcher" ? "ipc call panel apps" : action === "launcherOpen" ? "ipc call panel launch" : action === "desktopFocus" ? "ipc call panel desktop" : "ipc call panel toggle session"))
            return { reason: "Different command" };
        return { kind: "shell", action: action };
    }
    // Legacy dispatch syntax is deliberately restricted to context-independent
    // workspace selection and explicit user-configured exec commands. The latter
    // require confirmation; no shell interpolation or parsing happens here.
    if (bind.dispatcher === "exec" && typeof bind.arg === "string" && bind.arg.trim())
        return { kind: "legacy", args: ["hyprctl", "dispatch", "exec", bind.arg], confirm: true };
    if (bind.dispatcher === "workspace" && /^\d+$/.test(String(bind.arg)))
        return { kind: "legacy", args: ["hyprctl", "dispatch", "workspace", String(bind.arg)] };
    return { reason: bind.dispatcher === "__lua" ? "Lua callback is not exposed" : "Requires the original shortcut" };
}

function select(entries, previous, reset) {
    const rows = entries.filter(row => !row.heading);
    if (!rows.length) return "";
    if (!reset && rows.some(row => row.id === previous)) return previous;
    return rows[0].id;
}

function step(entries, current, delta) {
    const rows = entries.filter(row => !row.heading);
    if (!rows.length) return "";
    const i = rows.findIndex(row => row.id === current);
    if (i < 0) return rows[delta < 0 ? rows.length - 1 : 0].id;
    return rows[((i + delta) % rows.length + rows.length) % rows.length].id;
}

function activation(event, qt) {
    return (event.key === qt.Key_K && event.modifiers === qt.ControlModifier)
        || ((event.key === qt.Key_Return || event.key === qt.Key_Enter)
            && (event.modifiers === qt.NoModifier || event.modifiers === qt.KeypadModifier));
}
