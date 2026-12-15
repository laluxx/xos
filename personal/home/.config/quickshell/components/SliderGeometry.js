// A slider's active and inactive track stop at the thumb's inner gaps.
// Works for endpoints, mirrored layouts, small allocations and zero width.
function layout(width, thumb, gap, visualPosition) {
    width = Math.max(0, Number.isFinite(width) ? width : 0);
    thumb = Math.min(width, Math.max(0, Number.isFinite(thumb) ? thumb : 0));
    gap = Math.max(0, Number.isFinite(gap) ? gap : 0);
    const position = Math.min(1, Math.max(0, Number.isFinite(visualPosition) ? visualPosition : 0));
    const x = (width - thumb) * position;
    const left = Math.max(0, x - gap);
    const right = Math.min(width, x + thumb + gap);
    return { x, thumb, left, right, rightWidth: width - right };
}

function step(value, from, to, increment, direction) {
    if (!Number.isFinite(value) || !Number.isFinite(from) || !Number.isFinite(to) || !Number.isFinite(increment)) return value;
    const low = Math.min(from, to), high = Math.max(from, to);
    if (increment <= 0 || direction === 0) return Math.max(low, Math.min(high, value));
    const next = value + Math.sign(direction) * increment;
    return Math.max(low, Math.min(high, next));
}
