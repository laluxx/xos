// Only complete a simple executable prefix. Never rewrite shell syntax,
// arguments, quoted paths or pipeline segments; those remain literal input.
function matches(text, names, limit) {
    if (!/^[A-Za-z0-9_.+-]+$/.test(text)) return [];
    const prefix = text.toLowerCase();
    const result = [];
    for (const name of names) {
        if (name !== text && /^[A-Za-z0-9_.+-]+$/.test(name) && name.toLowerCase().startsWith(prefix)) {
            result.push(name);
            if (result.length >= limit) break;
        }
    }
    return result;
}
