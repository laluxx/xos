// Scroll geometry in viewport coordinates. A minimum thumb size changes the
// thumb's travel, not the scroll range: the last pixel must still reach the
// last result, including in very long lists.
function clamp(value, low, high) {
    return Math.max(low, Math.min(high, value));
}

function geometry(track, viewport, content, minimum) {
    const range = Math.max(0, content - viewport);
    const thumb = range === 0 || viewport <= 0
        ? Math.max(0, track)
        : clamp(track * viewport / content, Math.min(minimum, track), track);
    return { range: range, thumb: thumb, travel: Math.max(0, track - thumb) };
}

function thumbTop(offset, g) {
    return g.range > 0 ? clamp(offset / g.range, 0, 1) * g.travel : 0;
}

function contentOffset(top, g) {
    return g.travel > 0 ? clamp(top / g.travel, 0, 1) * g.range : 0;
}

// Preserve the grab point when dragging the thumb. A track press instead
// centres the thumb under the pointer, as in the original Caelestia control.
function grabOffset(pointer, top, thumb) {
    return pointer >= top && pointer <= top + thumb ? pointer - top : thumb / 2;
}

function wheelOffset(pixelDelta, angleDelta, rowStep) {
    return pixelDelta !== 0 ? -pixelDelta : -angleDelta / 120 * rowStep * 3;
}
