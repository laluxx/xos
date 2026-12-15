// Presentation policy for the island and its coordinated bar geometry.
// No stateful animation or compositor calls belong here.
function layer(active, panel, notification, reload, transient, summary) {
    if (!active) return "modules";
    if (panel) return "panel";
    if (notification) return "notification";
    if (reload || transient) return "osd";
    return summary ? "summary" : "modules";
}

function unit(value) {
    return Number.isFinite(value) ? Math.max(0, Math.min(1, value)) : 0;
}

// Legacy spring easings may overshoot. Normalize simultaneous retargets so
// every position stays inside the convex hull of the three style endpoints.
function weights(unified, spread) {
    const u = unit(unified), s = unit(spread);
    const total = Math.max(1, u + s);
    return {unified: u / total, spread: s / total,
        grouped: Math.max(0, 1 - (u + s) / total)};
}
