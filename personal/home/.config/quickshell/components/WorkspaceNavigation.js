// Workspace strip policy. IDs remain compositor IDs; labels and grouping
// must never change the ID sent to the compositor.
function bounds(active, base, maximum, perScreen) {
    const id = Math.max(1, Math.trunc(active || 1));
    const max = Math.max(1, Math.trunc(maximum || 1));
    if (!perScreen)
        return { first: 1, last: Math.max(max, id) };
    const own = Math.max(0, base);
    const block = id > own && id <= own + 10
        ? own : Math.floor((id - 1) / 10) * 10;
    return { first: block + 1, last: Math.max(block + Math.min(max, 10), id) };
}

// A fixed group has the configured number of slots, except for a partial
// final group. A foreign active workspace receives its own group's IDs.
function group(active, limits, count) {
    const size = Math.max(1, Math.trunc(count || 1));
    const id = Math.max(limits.first, Math.min(limits.last, active));
    const first = limits.first + Math.floor((id - limits.first) / size) * size;
    const last = Math.min(limits.last, first + size - 1);
    const ids = [];
    for (let i = first; i <= last; ++i)
        ids.push(i);
    return ids;
}

function step(active, delta, limits) {
    return Math.max(limits.first, Math.min(limits.last, active + delta));
}

// Wheel angle is measured in eighths of a degree (120 per notch); touchpad
// pixel deltas are a separate unit. Never carry a remainder across units or
// a reversal. Positive scroll moves towards the preceding workspace.
function wheel(previous, pixels, angle) {
    const kind = pixels !== 0 ? "pixel" : "angle";
    const delta = pixels !== 0 ? pixels : angle;
    if (!Number.isFinite(delta) || delta === 0)
        return { kind: previous.kind, remainder: previous.remainder, steps: 0 };
    const threshold = kind === "pixel" ? 48 : 120;
    const carry = previous.kind === kind && Math.sign(previous.remainder) === Math.sign(delta)
        ? previous.remainder : 0;
    const sum = carry + delta;
    const whole = Math.trunc(sum / threshold);
    return { kind: kind, remainder: sum - whole * threshold, steps: whole === 0 ? 0 : -whole };
}
