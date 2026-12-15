// Unified search is a projection of existing service entries, never an
// independent command database. Every returned row retains its dispatch ID.
const sources = ["apps", "windows", "settings", "commands", "workspaces", "media", "clipboard", "recent", "notifications"];
const aliases = {app:"apps", apps:"apps", win:"windows", windows:"windows", setting:"settings", settings:"settings",
    cmd:"commands", command:"commands", commands:"commands", ws:"workspaces", workspace:"workspaces", workspaces:"workspaces",
    music:"media", media:"media", clip:"clipboard", clipboard:"clipboard", recent:"recent", notifications:"notifications", notification:"notifications", notif:"notifications", all:"all"};
const publicSources = sources.filter(s => s !== "clipboard" && s !== "recent" && s !== "notifications");

function parse(text) {
    let term = String(text || "").trim(), source = "all";
    const match = /^([a-z]+):\s*/i.exec(term);
    if (match && Object.prototype.hasOwnProperty.call(aliases, match[1].toLowerCase())) {
        source = aliases[match[1].toLowerCase()];
        term = term.slice(match[0].length).trim();
    }
    const fuzzy = term.startsWith("~");
    return {source, fuzzy, term: fuzzy ? term.slice(1).trim() : term};
}

function format(source, term, fuzzy) {
    return (source === "all" ? "" : source + ": ") + (fuzzy ? "~" : "") + term;
}

function cycle(source, clipboardAvailable) {
    const choices = ["all"].concat(sources.filter(s => s !== "notifications" && (s !== "clipboard" || clipboardAvailable)));
    return choices[(choices.indexOf(source) + 1) % choices.length];
}

function normalize(value) {
    return String(value ?? "").normalize("NFD").replace(/[\u0300-\u036f]/g, "").toLowerCase();
}

// Tight subsequences outrank scattered ones; literal matches always win.
// No regular expressions are compiled from arbitrary user input.
function subsequence(word, text) {
    let cursor = 0, first = -1, last = -1;
    for (const character of word) {
        const index = text.indexOf(character, cursor);
        if (index < 0) return -1;
        if (first < 0) first = index;
        last = index;
        cursor = index + 1;
    }
    return Math.max(1, 12 - (last - first + 1 - word.length) - Math.min(5, first));
}

function prepare(term, fuzzy) {
    const words = normalize(term).split(/\s+/).filter(Boolean);
    return {words, whole: words.join(" "), fuzzy};
}

function scorePrepared(row, query) {
    if (!query.words.length) return 0;
    const name = normalize(row.name), words = query.words;
    let details = null, parts = null, points = 0;
    function metadata() {
        if (details === null)
            details = normalize([row.subtitle, row.id, row.searchText, row.keywords, row.genericName, row.comment].filter(Boolean).join(" "));
        return details;
    }
    for (const word of words) {
        if (name === word) points += 100;
        else if (name.startsWith(word)) points += 65;
        else if ((parts || (parts = name.split(/[\s_.:/-]+/))).some(part => part.startsWith(word))) points += 45;
        else if (name.includes(word)) points += 30;
        else if (metadata().includes(word)) points += 15;
        else if (query.fuzzy) {
            const partial = subsequence(word, name);
            if (partial < 0) return -1;
            points += partial;
        } else return -1;
    }
    if (name === query.whole) points += 100;
    return points;
}

function score(row, term, fuzzy) {
    return scorePrepared(row, prepare(term, fuzzy));
}

function identity(row) {
    return row && typeof row.kind === "string" && typeof row.id === "string" && row.id.trim()
        ? JSON.stringify([row.kind, row.id]) : "";
}

// Recent actions contain only stable public object IDs; never search terms,
// clipboard text, window titles, song metadata, or arbitrary shell commands.
function recentKey(row) {
    return row && ["app", "setting", "panel", "workspace", "toggle"].includes(row.kind)
        && row.id !== "now-playing" ? identity(row) : "";
}

// Stored entries are untrusted. Accept only canonical identities in known
// public kinds, and cap both storage and input traversal. Never persist raw
// result objects, queries, notification bodies or clipboard values.
function cleanRecent(entries, limit = 40) {
    if (!Array.isArray(entries)) return [];
    const out = [], seen = new Set();
    for (const key of entries.slice(0, 256)) {
        if (typeof key !== "string" || key.length > 512 || seen.has(key)) continue;
        try {
            const parsed = JSON.parse(key);
            if (!Array.isArray(parsed) || parsed.length !== 2 || typeof parsed[1] !== "string"
                    || !parsed[1].trim() || /[\u0000-\u001f]/.test(parsed[1])) continue;
            if (recentKey({kind:parsed[0], id:parsed[1]}) !== key) continue;
            seen.add(key);
            out.push(key);
            if (out.length >= limit) break;
        } catch (_) { /* invalid persisted data */ }
    }
    return out;
}

function remember(previous, row, limit = 40) {
    const key = recentKey(row);
    return key && previous[0] !== key ? [key].concat(previous.filter(item => item !== key)).slice(0, limit) : previous;
}

function selectedSources(source) {
    return source === "all" ? publicSources : source === "recent" ? publicSources
        : sources.includes(source) ? [source] : [];
}

// An aggregate view is bounded per source, not globally dominated by apps.
// In a narrowed source, the caller can request a larger limit. Exact duplicate
// identities are discarded, so context actions can resolve a unique target.
function collect(catalogues, request, recent, perGroup = 8, singleLimit = 256) {
    const scoped = selectedSources(request.source);
    const seen = new Set(), output = [], query = prepare(request.term, request.fuzzy);
    const recentSet = request.source === "recent" ? new Set(recent) : null;
    for (const source of scoped) {
        const ranked = (catalogues[source] || []).map((row, index) => ({row, index,
                score: recentSet && !recentSet.has(recentKey(row)) ? -1 : scorePrepared(row, query)}))
            .filter(item => item.score >= 0 && identity(item.row))
            .sort((a,b) => b.score - a.score || a.index - b.index);
        let count = 0;
        for (const item of ranked) {
            const key = identity(item.row);
            if (seen.has(key)) continue;
            seen.add(key);
            output.push(Object.assign({}, item.row, {source}));
            if (++count >= (request.source === "all" ? perGroup : singleLimit)) break;
        }
    }
    if (request.source === "recent") output.sort((a,b) => recent.indexOf(recentKey(a)) - recent.indexOf(recentKey(b)));
    return output;
}

function groupStep(rows, index, delta) {
    if (!rows.length) return -1;
    const groups = [0];
    for (let i=1; i<rows.length; ++i) if (rows[i].source !== rows[i-1].source) groups.push(i);
    if (index < 0 || index >= rows.length) return delta < 0 ? groups[groups.length-1] : 0;
    const at = groups.findIndex((start,i) => index >= start && (i+1 === groups.length || index < groups[i+1]));
    return groups[(at + (delta < 0 ? -1 : 1) + groups.length) % groups.length];
}

function chord(event, qt, composing) {
    if (composing) return "";
    if (event.modifiers === qt.ControlModifier) {
        if (event.key === qt.Key_S) return "source";
        if (event.key === qt.Key_R) return "recent";
    }
    if (event.modifiers === qt.AltModifier) {
        if (event.key === qt.Key_N) return "next-group";
        if (event.key === qt.Key_P) return "previous-group";
    }
    return "";
}
