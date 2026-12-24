// Unified search is a projection of existing service entries, never an
// independent command database. Every returned row retains its dispatch ID.
const sources = ["apps", "windows", "settings", "commands", "workspaces", "media", "files", "clipboard", "recent", "notifications"];
const aliases = {app:"apps", apps:"apps", win:"windows", windows:"windows", setting:"settings", settings:"settings",
    cmd:"commands", command:"commands", commands:"commands", ws:"workspaces", workspace:"workspaces", workspaces:"workspaces",
    music:"media", media:"media", file:"files", files:"files", folders:"files", clip:"clipboard", clipboard:"clipboard", recent:"recent", notifications:"notifications", notification:"notifications", notif:"notifications", all:"all"};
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

// Lazily normalize details only if a name match is insufficient. Reuse this
// scratch record for the literal and per-word typo pass of the same row.
function rowText(row) {
    return {name:normalize(row.name),details:null,parts:null};
}
function scorePrepared(row, query, scratch) {
    if (!query.words.length) return 0;
    const text = scratch || rowText(row), name=text.name, words=query.words;
    let points=0;
    for (const word of words) {
        if (name === word) points += 100;
        else if (name.startsWith(word)) points += 65;
        else if ((text.parts || (text.parts = name.split(/[\s_.:/-]+/))).some(part => part.startsWith(word))) points += 45;
        else if (name.includes(word)) points += 30;
        else {
            if (text.details === null)
                text.details = normalize([row.subtitle, row.id, row.searchText, row.keywords, row.genericName, row.comment].filter(Boolean).join(" "));
            if (text.details.includes(word)) points += 15;
            else if (query.fuzzy) {
                const partial = subsequence(word, name);
                if (partial < 0) return -1;
                points += partial;
            } else return -1;
        }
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

// A command palette should prioritize intent across catalogues rather than
// force users through app-first groups. Keep the existing scoped collector
// for browsing and privacy-sensitive sources.
const preferredCommands = ["annotation", "files", "terminal", "settings", "notes", "board", "command", "keys", "player", "overview", "appearance", "changelog"];
const commandKeywords = {
        annotation: "annotation annotate annotator draw markup sketch pen screen overlay whiteboard",
        annotate: "screenshot editor satty region capture image markup",
        screenshot: "screenshot screen capture snip print screen region",
        picker: "color colour picker eyedropper hex rgb",
        record: "record screen screencast video capture",
        text: "ocr read text screenshot recognition",
        desktopFocus: "show desktop hide windows focus wallpaper",
        files: "file manager explorer browse folders documents downloads directory",
        terminal: "console shell cli command line prompt tty",
        command: "execute run shell command runner terminal script",
        keys: "shortcuts keybinds keyboard hotkeys bindings help",
        board: "tasks kanban to do todo projects productivity",
        notes: "notepad scratchpad memo write text",
        player: "music audio playback songs spotify media now playing",
        controls: "quick settings control center centre toggles",
        appearance: "theme colors colours style wallpaper oled design",
        overview: "desktops workspaces windows overview",
        settings: "preferences configuration customize customise options",
        changelog: "release notes changes version updates",
        stats: "system monitor cpu ram memory performance resources",
        pomodoro: "focus timer productivity countdown break",
        wifi: "wireless internet network connection",
        sound: "audio speaker volume output",
        nightlight: "night light blue filter warmth temperature",
        brightness: "screen display backlight dim",
        power: "battery energy performance profile",
        screentime: "screen time usage statistics app application activity history daily weekly monthly foreground"
};
function actionKeywords(id) {
    return Object.prototype.hasOwnProperty.call(commandKeywords,id) ? commandKeywords[id] : "";
}

// Bounded optimal-string-alignment distance, including adjacent transposition.
// This is only used for a short token against names and explicit aliases;
// never scan large document bodies, clipboard text, or arbitrary shell code.
function typoDistance(a, b, limit = 2) {
    if (a.length > 32 || b.length > 32 || Math.abs(a.length-b.length) > limit) return limit+1;
    let previous = Array.from({length:b.length+1}, (_,i)=>i), older = null;
    for (let i=1; i<=a.length; i++) {
        const current = [i];
        for (let j=1; j<=b.length; j++) {
            current[j] = Math.min(previous[j]+1, current[j-1]+1, previous[j-1]+(a[i-1]===b[j-1]?0:1));
            if (older && j>1 && a[i-1]===b[j-2] && a[i-2]===b[j-1])
                current[j] = Math.min(current[j], older[j-2]+1);
        }
        older=previous; previous=current;
    }
    return previous[b.length];
}
// The palette only needs to know whether a distance falls inside its
// tolerance. An edit path costing <= limit never leaves the diagonal band.
// Keep the full-distance helper above for callers that require exact scores.
function boundedTypoDistance(a,b,limit) {
    const cap=limit+1;
    if (a.length>32 || b.length>32 || Math.abs(a.length-b.length)>limit) return cap;
    if (a===b) return 0;
    const n=b.length;
    let older=new Array(n+1).fill(cap), previous=new Array(n+1).fill(cap), current=new Array(n+1).fill(cap);
    for (let j=0;j<=Math.min(n,limit);++j) previous[j]=j;
    for (let i=1;i<=a.length;++i) {
        const lo=Math.max(1,i-limit), hi=Math.min(n,i+limit);
        current[lo-1]=lo===1 ? Math.min(i,cap) : cap;
        if (hi<n) current[hi+1]=cap;
        for (let j=lo;j<=hi;++j) {
            let distance=Math.min(cap,previous[j]+1,current[j-1]+1,previous[j-1]+(a[i-1]===b[j-1]?0:1));
            if (i>1 && j>1 && a[i-1]===b[j-2] && a[i-2]===b[j-1])
                distance=Math.min(distance,older[j-2]+1);
            current[j]=distance;
        }
        const spare=older; older=previous; previous=current; current=spare;
    }
    return previous[n];
}

// A query-local memo only: repeated catalogue tokens share edit-distance
// work, but changes to names, locales and service entries are always visible.
// Bound storage even for large or unusual catalogues.
function paletteQuery(term, fuzzy) {
    const query = prepare(term, fuzzy);
    return {query, words: query.words.map(word => prepare(word, false)), distances: new Map()};
}

function memoDistance(a, b, limit, memo) {
    if (!memo) return boundedTypoDistance(a,b,limit);
    let tokens = memo.get(a);
    if (!tokens) {
        if (memo.size >= 6) return boundedTypoDistance(a,b,limit);
        tokens = new Map(); memo.set(a,tokens);
    }
    if (tokens.has(b)) return tokens.get(b);
    const distance = boundedTypoDistance(a,b,limit);
    if (tokens.size < 512) tokens.set(b,distance);
    return distance;
}

function paletteScore(row, query, forgiving, prepared) {
    const scratch=rowText(row);
    const literal = scorePrepared(row, query, scratch);
    if (literal >= 0) {
        // Static aliases are already normalized ASCII, with no punctuation.
        const alias = query.words.length === 1 && (" " + actionKeywords(row.id) + " ").includes(" " + query.whole + " ");
        return Math.max(literal + 20, alias ? 106 : 0);
    }
    if (!forgiving || query.words.length > 6) return -1;
    const tokens = normalize(row.name + " " + actionKeywords(row.id)).split(/[\s_.:/-]+/).filter(Boolean).slice(0,40);
    let total=0;
    for (let i=0; i<query.words.length; ++i) {
        const word = query.words[i];
        const direct = scorePrepared(row, prepared ? prepared.words[i] : prepare(word,false), scratch);
        if (direct >= 0) { total += Math.min(20,direct); continue; }
        if (word.length < 4 || word.length > 32) return -1;
        const limit = word.length >= 7 ? 2 : 1;
        let best=limit+1;
        for (const token of tokens) {
            if (Math.abs(word.length-token.length)>limit) continue;
            best=Math.min(best,memoDistance(word,token,limit,prepared ? prepared.distances : null));
            if (!best) break;
        }
        const partial = query.fuzzy ? subsequence(word,scratch.name) : -1;
        if (best>limit && partial<0) return -1;
        total += best<=limit ? 13-4*best : partial;
    }
    return total + (preferredCommands.includes(row.id) ? 8 : 0);
}

// Keep only the best distinct candidates per source. Duplicate IDs can appear
// in a service catalogue: a later, stronger match must replace the earlier
// one, while a tied row retains catalogue order. Memory is O(source limit).
function rankOrder(a,b) { return b.relevance-a.relevance || a.order-b.order; }
function offerCandidate(candidates, candidate, limit) {
    // A row worse than the current cutoff cannot improve any retained ID.
    if (candidates.length >= limit && rankOrder(candidate,candidates[candidates.length-1]) >= 0) return;
    const duplicate = candidates.findIndex(item => item.key === candidate.key);
    if (duplicate >= 0) {
        if (rankOrder(candidate,candidates[duplicate]) >= 0) return;
        candidates.splice(duplicate,1);
    }
    let low=0, high=candidates.length;
    while (low < high) {
        const mid=(low+high)>>>1;
        if (rankOrder(candidate,candidates[mid]) < 0) high=mid;
        else low=mid+1;
    }
    candidates.splice(low,0,candidate);
    if (candidates.length > limit) candidates.pop();
}
function collectRanked(catalogues, request, recent, perSource=8, forgiving=true) {
    if (request.source !== "all") return collect(catalogues,request,recent,perSource);
    const prepared=paletteQuery(request.term,request.fuzzy), query=prepared.query, empty=!query.words.length;
    const limit=Math.max(2,Math.min(24,Number(perSource)||8));
    const ranked=[], seen=new Set(), recents=new Map(recent.map((key,i)=>[key,i]));
    let ordinal=0;
    for (const source of publicSources) {
        const candidates=[];
        for (const row of catalogues[source] || []) {
            const key=identity(row);
            if (!key || seen.has(key)) continue;
            let relevance=0;
            const recentIndex=recents.get(recentKey(row));
            const preferred=source==="commands" ? preferredCommands.indexOf(row.id) : -1;
            if (empty) {
                if (recentIndex!==undefined) relevance=200-recentIndex;
                else if (preferred>=0) relevance=100-preferred*3;
                else if (source==="apps") relevance=60;
                else continue;
            } else {
                relevance=paletteScore(row,query,forgiving||request.fuzzy,prepared);
                if (relevance<0) continue;
                if (recentIndex!==undefined) relevance+=Math.max(1,5-Math.floor(recentIndex/8));
            }
            offerCandidate(candidates,{row,source,key,relevance,order:ordinal++},limit);
        }
        for (const candidate of candidates) {
            seen.add(candidate.key); ranked.push(candidate);
        }
    }
    ranked.sort(rankOrder);
    return ranked.slice(0,empty?Math.max(8,limit*2):Math.min(96,limit*publicSources.length))
        .map(item=>Object.assign({},item.row,{source:item.source}));
}
