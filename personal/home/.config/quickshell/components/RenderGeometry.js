// Shared bounded geometry for visual effects. Inputs are logical pixels.
// Keep these calculations independent of QML scene graph objects.
function clamp(value, low, high, fallback = low) {
    return Math.min(high, Math.max(low, Number.isFinite(value) ? value : fallback));
}

function ripple(width, height, x, y) {
    const w = Math.max(0, Number.isFinite(width) ? width : 0);
    const h = Math.max(0, Number.isFinite(height) ? height : 0);
    const cx = clamp(x, 0, w, w / 2);
    const cy = clamp(y, 0, h, h / 2);
    return { x: cx, y: cy, diameter: 2 * Math.hypot(Math.max(cx, w - cx), Math.max(cy, h - cy)) };
}

// A trail is the union of two animated intervals, clipped to its owner.
// Both endpoints may cross during a rapid reversal.
function trail(leading, trailing, size, limit) {
    const max = Math.max(0, Number.isFinite(limit) ? limit : 0);
    const a = clamp(leading, 0, max);
    const b = clamp(trailing, 0, max);
    const extent = Math.max(0, Number.isFinite(size) ? size : 0);
    const left = Math.min(a, b);
    const right = Math.min(max, Math.max(a, b) + extent);
    return { x: left, width: Math.max(0, right - left) };
}

function inner(width, height, pad, notch) {
    const p = Math.max(0, Number.isFinite(pad) ? pad : 0);
    const n = Math.max(0, Number.isFinite(notch) ? notch : 0);
    const w = Math.max(0, Number.isFinite(width) ? width : 0);
    const h = Math.max(0, Number.isFinite(height) ? height : 0);
    return { width: Math.max(0, w - 2 * p), height: Math.max(0, h - 2 * p - n) };
}

function artworkScale(quality) {
    return quality === "full" ? 1 : 2;
}
