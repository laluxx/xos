function randomEntry(entries, currentPath, value) {
    const candidates = entries.filter(entry => entry.path !== currentPath);
    return candidates.length ? candidates[Math.floor(value * candidates.length)] : null;
}
