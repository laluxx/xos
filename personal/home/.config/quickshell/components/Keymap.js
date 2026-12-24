// Local semantic keymaps. The same descriptors drive dispatch and discovery.
// A descriptor never invokes a service; the owning surface decides how to
// perform a command, preserving its target validation and confirmation policy.
function bind(id, key, modifier, label, group, repeat = false, gate = "") {
    return {id, key, modifier, label, group, repeat, gate};
}
function common(horizontal = true) {
    const rows = [bind("help", "H", "C", "Keyboard help", "Navigation"),
        bind("cancel", "G", "C", "Back / dismiss", "Navigation"),
        bind("cancel", "Escape", "", "Back / dismiss", "Navigation"),
        bind("down", "N", "C", "Next", "Navigation", true),
        bind("up", "P", "C", "Previous", "Navigation", true),
        bind("activate", "K", "C", "Activate selected item", "Actions")];
    if (horizontal) rows.push(bind("right", "F", "C", "Forward", "Navigation", true),
        bind("left", "B", "C", "Backward", "Navigation", true));
    return rows;
}
function layout(scope, state = {}) {
    if (scope === "help") return [bind("help", "H", "C", "Close keyboard help", "Navigation"),
        bind("cancel", "G", "C", "Close keyboard help", "Navigation"),
        bind("cancel", "Escape", "", "Close keyboard help", "Navigation"),
        bind("down", "N", "C", "Scroll down", "Navigation", true),
        bind("up", "P", "C", "Scroll up", "Navigation", true),
        bind("down", "Down", "", "Scroll down", "Navigation", true),
        bind("up", "Up", "", "Scroll up", "Navigation", true),
        bind("page-down", "PageDown", "", "Next page", "Navigation", true),
        bind("page-down", "V", "C", "Next page", "Navigation", true),
        bind("page-up", "PageUp", "", "Previous page", "Navigation", true),
        bind("page-up", "V", "M", "Previous page", "Navigation", true)];
    const rows = common(!["keys", "settings-search"].includes(scope));
    if (scope === "settings-search" || scope === "settings") {
        const activation = rows.find(row => row.id === "activate");
        activation.gate = "searching";
        rows.push(bind("refine", "L", "C", "Select search text", "Search"));
    }
    if (scope === "launcher") {
        rows.push(bind("refine", "L", "C", "Select search text", "Navigation"),
            bind("files", "E", "C", "Open Files workspace", "Actions"),
            bind("global", "Space", "C", "Search all sources", "Search"),
            bind("annotation", "X", "M", "Open screen annotation", "Actions", false, "directAnnotation"),
            bind("clear-query", "U", "C", "Clear current search", "Search"),
            bind("first-result", "Home", "C", "First result", "Navigation"),
            bind("last-result", "End", "C", "Last result", "Navigation"),
            bind("page-up", "PageUp", "", "Previous page", "Navigation", true),
            bind("page-down", "PageDown", "", "Next page", "Navigation", true),
            bind("terminal", "T", "C", "Open Terminal workspace", "Actions"),
            bind("keys", "J", "C", "Open keyboard workspace", "Actions"),
            bind("context", "Period", "C", "Contextual actions", "Actions", false, "context"),
            bind("preview", "I", "M", "Toggle result preview", "Actions", false, "preview"),
            bind("pin", "O", "C", "Pin / unpin application", "Actions", false, "pin"),
            bind("source", "S", "C", "Cycle search source", "Search", false, "universal"),
            bind("recent", "R", "C", "Recent actions", "Search"),
            bind("next-group", "N", "M", "Next result group", "Search", true, "universal"),
            bind("previous-group", "P", "M", "Previous result group", "Search", true, "universal"));
        for (const [key, mode, name] of [["A","apps","Applications"],["D","desk","Desktop commands"],
            ["W","windows","Windows"],["C","clipboard","Clipboard"],["E","emoji","Emoji"],
            ["T","timer","Timer"],["M","calculate","Calculator"],["U","universal","Universal search"]])
            rows.push(bind("mode:"+mode,key,"M",name,"Modes",false,mode === "clipboard" ? "clipboard" : ""));
    }
    if (scope === "context") rows.push(bind("context", "Period", "C", "Back to results", "Actions"));
    if (scope === "context" || scope === "dock" || scope === "session") {
        const count = Math.min(9, Math.max(0, Math.floor(Number(state.count) || 0)));
        for (let i=0; i<count; ++i) rows.push(bind("number:"+i, String(i+1), scope === "session" ? "" : "M",
            "Activate action " + (i+1), "Direct actions"));
    }
    if (scope === "keys") rows.push(bind("page-up","PageUp","","Previous page","Navigation",true),
        bind("page-down","PageDown","","Next page","Navigation",true), bind("refine","L","C","Select search text","Search"));
    // Qt's dedicated arrow/Return handlers stay in control where appropriate.
    // These descriptors only supplement the actual local dispatch path.
    return rows.filter(row => !row.gate || state[row.gate]);
}
function modifiers(name, qt) {
    return name === "C" ? qt.ControlModifier : name === "M" ? qt.AltModifier : qt.NoModifier;
}
function match(rows, event, qt, composing = false) {
    if (composing || !event) return null;
    for (const row of rows) {
        if (event.key === qt["Key_"+row.key] && typeof event.key === "number" && event.modifiers === modifiers(row.modifier, qt))
            return {id:row.id, run:!event.isAutoRepeat || row.repeat};
    }
    return null;
}
function chordLabel(row) {
    const key = ({Period:".", Escape:"Esc", PageUp:"PgUp", PageDown:"PgDn"})[row.key] || row.key.toLowerCase();
    return row.modifier ? row.modifier + "-" + key : key;
}
function hints(rows) {
    // Combine alternate chords for the same semantic action, but keep direct
    // numeric actions compact. The guide is intentionally not an action menu.
    const out = [];
    const seen = {};
    for (const row of rows) {
        const id = row.id.startsWith("number:") ? "number" : row.id;
        const chord = chordLabel(row);
        if (seen[id] !== undefined) { out[seen[id]].keys += " / " + chord; continue; }
        seen[id] = out.length;
        out.push({id, keys:chord, label:id === "number" ? "Activate numbered action" : row.label, group:row.group});
    }
    const direct = out.find(row => row.id === "number");
    if (direct) {
        const keys = direct.keys.split(" / ");
        if (keys.length > 2) direct.keys = keys[0] + " … " + keys[keys.length-1];
    }
    const groups = ["Navigation", "Actions", "Search", "Modes", "Direct actions"];
    return out.sort((a,b) => groups.indexOf(a.group) - groups.indexOf(b.group));
}

function guideRows(rows) {
    const output = [];
    let group = "";
    for (const row of hints(rows)) {
        if (row.group !== group) {
            group = row.group;
            output.push({id:"group:"+group, heading:true, label:group, keys:""});
        }
        output.push(row);
    }
    return output;
}

// The help guide is a read-only list: skip group headings and clamp at both ends.
function guideStep(rows, current, delta) {
    if (!rows.length || !delta) return current;
    const step = delta > 0 ? 1 : -1;
    let index = current < 0 ? (step > 0 ? 0 : rows.length - 1) : current + step;
    while (index >= 0 && index < rows.length && rows[index].heading) index += step;
    return index >= 0 && index < rows.length ? index : current;
}
