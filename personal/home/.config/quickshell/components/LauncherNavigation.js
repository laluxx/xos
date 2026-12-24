// Preserve the existing wrap policy for a linear menu; grid movement never
// wraps to an unrelated row. An empty list has no selectable entry.
function next(index, delta, count, grid) {
    if (count <= 0)
        return -1;
    if (index < 0 || index >= count)
        return delta < 0 ? count - 1 : 0;
    const target = index + delta;
    if (grid)
        return target < 0 || target >= count ? index : target;
    return ((target % count) + count) % count;
}

function pointerMoved(previous, x, y, moving) {
    const changed = previous === null || Math.abs(previous.x - x) + Math.abs(previous.y - y) > 0.5;
    return { point: { x: x, y: y }, select: changed && !moving };
}

// Caelestia used @<field> plus a space. The active shell uses @ for
// windows; keep normal window searches and only reserve the exact tokens.
function qualifier(query, modes, enabled) {
    if (!enabled || modes.some(mode => mode.prefix === "@" && mode.id !== "windows"))
        return "";
    const match = /^@([icdewgkt]) /.exec(query);
    return match ? match[1] : "";
}

// The legacy action prefix was changed by the user from > to /. Keep the
// primary configured prefix authoritative, including another mode claiming /.
function modeFor(query, modes, legacyActions, legacyFilters, globalDefault = false) {
    if (qualifier(query, modes, legacyFilters))
        return modes[modes.length - 1];
    for (const mode of modes) {
        if (mode.prefix !== "" && query.startsWith(mode.prefix))
            return mode;
    }
    if (legacyActions && query.startsWith("/")) {
        const desk = modes.find(mode => mode.id === "desk");
        if (desk)
            return desk;
    }
    if (globalDefault) {
        const universal = modes.find(mode => mode.id === "universal");
        if (universal) return Object.assign({}, universal, {prefix:""});
    }
    return modes[modes.length - 1];
}

function termFor(query, modes, legacyActions, legacyFilters, globalDefault = false) {
    if (qualifier(query, modes, legacyFilters))
        return query.slice(3).trim();
    const mode = modeFor(query, modes, legacyActions, legacyFilters, globalDefault);
    return query.slice(mode.prefix.length).trim();
}

// The old launcher uses literal, case-insensitive matching by default.
// Keep that preference and include the name as a secondary match, as its
// Searcher does. A terminal query is a filter, not a search for its command.
function matches(app, term, field) {
    const name = String(app.name || "").toLowerCase();
    const has = value => String(value || "").toLowerCase().includes(term);
    if (field === "t")
        return app.terminal === true && name.includes(term);
    if (field === "")
        return name.includes(term) || has(app.keywords);
    const values = { i: app.id, c: app.categories, d: app.comment,
        e: app.exec, w: app.wmclass, g: app.genericName, k: app.desktopKeywords };
    return name.includes(term) || has(values[field]);
}

// Identity is scoped to result kind; different modes may use the same id.
// Do not infer stable identity for anonymous calculation/timer rows.
function resultKey(entry) {
    return entry && typeof entry.kind === "string" && typeof entry.id === "string" && entry.id !== ""
        ? JSON.stringify([entry.kind, entry.id]) : "";
}

function restoreIndex(entries, previousQuery, query, key) {
    if (!entries || !entries.length) return -1;
    if (previousQuery !== query || !key) return 0;
    const matches = [];
    for (let i = 0; i < entries.length; i++)
        if (resultKey(entries[i]) === key) matches.push(i);
    return matches.length === 1 ? matches[0] : 0;
}

// Context commands are valid only for a selected desktop entry. They use
// DockService's existing authoritative pin state; never infer it from ranking.
function pinTarget(entry) {
    return entry && entry.kind === "app" && typeof entry.id === "string"
        && entry.id.trim() !== "" ? entry.id : "";
}

function command(event, qt, composing) {
    if (composing || event.modifiers !== qt.ControlModifier) return "";
    if (event.key === qt.Key_K) return "activate";
    if (event.key === qt.Key_O) return "pin";
    return "";
}
