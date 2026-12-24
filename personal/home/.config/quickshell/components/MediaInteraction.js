// Pure playback interaction policy. A drag belongs to exactly one track.
function fraction(x, width) {
    return Number.isFinite(x) && Number.isFinite(width) && width > 0
        ? Math.max(0, Math.min(1, x / width)) : null;
}
function seekTarget(position, length, delta) {
    if (![position, length, delta].every(Number.isFinite) || length <= 0) return null;
    return Math.max(0, Math.min(1, (position + delta) / length));
}
function commit(snapshot, current, value, canSeek) {
    return canSeek && snapshot && snapshot === current && Number.isFinite(value)
        ? Math.max(0, Math.min(1, value)) : null;
}
function clock(seconds) {
    const whole = Number.isFinite(seconds) ? Math.max(0, Math.floor(seconds)) : 0;
    const minutes = Math.floor(whole / 60), remainder = String(whole % 60).padStart(2, '0');
    return minutes >= 60 ? `${Math.floor(minutes / 60)}:${String(minutes % 60).padStart(2, '0')}:${remainder}` : `${minutes}:${remainder}`;
}
function nextIndex(count, current, direction) {
    if (!Number.isInteger(count) || count < 2 || ![-1, 1].includes(direction)) return -1;
    return current < 0 ? (direction > 0 ? 0 : count - 1) : (current + direction + count) % count;
}
if (typeof module !== 'undefined') module.exports = {fraction, seekTarget, commit, clock, nextIndex};
