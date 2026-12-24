// Pure file-workspace state. Selections are path identities, never delegate
// indices; a filtered or superseded snapshot cannot supply hidden operands.
const limit = 64;
function selectionLimit() { return limit; }
function select(rows, previous, index, anchor, toggle, range) {
    if (index < 0 || index >= rows.length) return {paths: [], anchor: -1};
    const path = rows[index].path;
    let paths;
    if (range && anchor >= 0 && anchor < rows.length) {
        const lo = Math.min(anchor, index), hi = Math.max(anchor, index);
        paths = rows.slice(lo, hi + 1).map(r => r.path);
        if (toggle) paths = previous.concat(paths);
    } else if (toggle) {
        paths = previous.includes(path) ? previous.filter(p => p !== path) : previous.concat([path]);
    } else paths = [path];
    return {paths: Array.from(new Set(paths)).slice(0, limit), anchor: range && anchor >= 0 ? anchor : index};
}
function retain(rows, paths) {
    const allowed = new Set(rows.map(r => r.path));
    return Array.from(new Set(paths)).filter(p => allowed.has(p)).slice(0, limit);
}
function visit(history, cursor, path) {
    if (history[cursor] === path) return {history, cursor};
    const next = history.slice(0, cursor + 1).concat([path]).slice(-80);
    return {history: next, cursor: next.length - 1};
}
function bookmarks(values, path) {
    const clean = Array.isArray(values) ? Array.from(new Set(values.filter(p => typeof p === 'string' && p.startsWith('/') && p.length <= 4096))).slice(0, 24) : [];
    if (!path) return clean;
    if (!path.startsWith('/') || path.length > 4096) return clean;
    return clean.includes(path) ? clean.filter(p => p !== path) : clean.concat([path]).slice(-24);
}
function sizeLabel(bytes) {
    if (!Number.isFinite(bytes) || bytes < 0) return '';
    if (bytes < 1024) return bytes + ' B';
    const units = ['KiB','MiB','GiB','TiB','PiB'];
    let n = bytes / 1024, i = 0;
    while (n >= 1024 && i < units.length - 1) { n /= 1024; i++; }
    return n.toFixed(n < 10 ? 1 : 0) + ' ' + units[i];
}

// Capture exact operands from a single visible snapshot. Duplicate or malformed
// identities are refused; paths alone are not authorization for a mutation.
function operands(rows, paths) {
    if (!Array.isArray(paths) || paths.length > limit || new Set(paths).size !== paths.length) return null;
    const result = [];
    for (const path of paths) {
        const found = rows.filter(r => r.path === path);
        const identity = found.length === 1 ? found[0].operationIdentity : null;
        if (typeof path !== "string" || !path.startsWith("/") || path.length > 4096 || path.includes("\0") || !Array.isArray(identity) || identity.length !== 5 || !identity.every(v => typeof v === "string" && /^-?[0-9]{1,24}$/.test(v))) return null;
        result.push({path, identity:identity.slice()});
    }
    return result;
}
function retainOperands(rows, old) {
    return old.filter(item => { const current = operands(rows, [item.path]); return current !== null && sameOperands([item],current); });
}
function sameOperands(a,b) {
    return Array.isArray(a) && Array.isArray(b) && a.length === b.length && a.every((r,i) => r.path === b[i].path && r.identity.every((v,j) => v === b[i].identity[j]));
}

// Directories remain navigable in file pickers but never become file operands.
function pickerPaths(rows, paths, mode) {
    if (mode === "directory") return retain(rows.filter(row => row.directory), paths).slice(0, 1);
    const valid = retain(rows.filter(row => !row.directory), paths);
    return mode === "files" ? valid : valid.slice(0, 1);
}
