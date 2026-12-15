// Shared bounded traversal for a one-dimensional choice group. A missing
// current selection starts at the relevant end; empty models do nothing.
function adjacent(options, current, delta) {
    if (!options || !options.length || !Number.isFinite(delta) || delta === 0) return null;
    const entries = Array.from(options).filter(entry => entry && typeof entry.id === "string" && entry.enabled !== false);
    if (!entries.length) return null;
    const index = entries.findIndex(entry => entry.id === current);
    const next = index < 0 ? (delta > 0 ? 0 : entries.length - 1)
        : Math.max(0, Math.min(entries.length - 1, index + Math.sign(delta)));
    return entries[next].id;
}
