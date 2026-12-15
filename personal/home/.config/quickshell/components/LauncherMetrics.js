// The same metrics drive the island envelope, list and delegates. The default
// retains the original 600 × 57 Caelestia proportions. A malformed profile
// must not turn into a negative or unbounded layout.
function width(value) {
    return Number.isFinite(value) ? Math.max(480, Math.min(800, Math.round(value))) : 600;
}

function density(name) {
    switch (name) {
    case "compact": return {row:48, spacing:3, icon:32, inset:10, gap:10};
    case "comfortable": return {row:68, spacing:6, icon:44, inset:16, gap:16};
    default: return {row:57, spacing:4, icon:38, inset:14, gap:14};
    }
}

function iconPixels(logicalSize, ratio) {
    const scale = Number.isFinite(ratio) ? Math.max(1, Math.min(4, ratio)) : 1;
    return Math.ceil(logicalSize * scale);
}
