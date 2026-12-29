function randomEntry(entries, currentPath, value) {
    const candidates = entries.filter(entry => entry.path !== currentPath);
    return candidates.length ? candidates[Math.floor(value * candidates.length)] : null;
}

function adjacentEntry(entries, currentPath, direction) {
    if (entries.length < 2 || (direction !== 1 && direction !== -1)) return null;
    const index = entries.findIndex(entry => entry.path === currentPath);
    if (index < 0) return entries[direction === 1 ? 0 : entries.length - 1];
    return entries[(index + direction + entries.length) % entries.length];
}
