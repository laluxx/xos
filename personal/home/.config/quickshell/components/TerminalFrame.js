// Protocol reducer: reject gaps or malformed row indexes atomically. Unchanged
// rows retain identity, so QML delegates need not recreate their style runs.
function apply(previous, sequence, frame) {
    if (!Number.isInteger(frame.sequence) || frame.sequence <= 0 ||
        !Number.isInteger(frame.rows) || frame.rows < 4 || frame.rows > 60 ||
        !Array.isArray(frame.changes) || (!frame.reset &&
        (frame.sequence !== sequence + 1 || previous.length !== frame.rows))) return null;
    const next = frame.reset ? new Array(frame.rows).fill(null) : previous.slice();
    const seen = new Set();
    for (const change of frame.changes) {
        if (!Array.isArray(change) || !Number.isInteger(change[0]) || change[0] < 0 ||
            change[0] >= next.length || seen.has(change[0]) || !Array.isArray(change[1])) return null;
        seen.add(change[0]); next[change[0]] = change[1];
    }
    if (frame.reset && seen.size !== frame.rows) return null;
    return next;
}
