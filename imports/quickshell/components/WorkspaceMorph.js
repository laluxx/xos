// One strip-wide style clock. A critically damped trajectory retains both
// position and velocity at retarget; the simplex projection is a rendering
// guard, not a reset of the integrator. Written alphabets fade independently.
var styles = ['dots', 'bars', 'rings', 'numbers', 'roman', 'kanji', 'greek']
function styleIndex(style) {
    const i = styles.indexOf(style)
    return i < 0 ? 0 : i
}
function stationary(style) {
    const index = styleIndex(style)
    return { x: styles.map((_, i) => i === index ? 1 : 0), v: styles.map(() => 0), pending: false }
}
function advance(state, style, elapsed, duration) {
    if (!(duration > 0)) return stationary(style)
    const target = styleIndex(style), dt = Math.max(0, Math.min(100, elapsed)) / 1000
    if (dt === 0) return {x: state.x, v: state.v, pending: true}
    const omega = 9.5 / (duration / 1000), decay = Math.exp(-omega * dt)
    const x = [], v = []
    let pending = false
    for (let i = 0; i < styles.length; ++i) {
        const goal = i === target ? 1 : 0, delta = state.x[i] - goal
        const b = state.v[i] + omega * delta
        x[i] = goal + (delta + b * dt) * decay
        v[i] = (state.v[i] - omega * b * dt) * decay
        if (Math.abs(x[i] - goal) > 0.0005 || Math.abs(v[i]) > 0.005) pending = true
    }
    return pending ? {x, v, pending} : stationary(style)
}
function weights(state) {
    const x = state.x.map(v => Math.max(0, Math.min(1,v)))
    const sum = x.reduce((a,b) => a+b,0)
    return sum > 0 ? x.map(v => v/sum) : stationary("dots").x
}
function candidates(base, slots, occupied, active, span) {
    const ids = new Set()
    for (let n = 1; n <= slots; n++) ids.add(base + n)
    for (const n of occupied.concat([active])) if (Number.isInteger(n) && n > 0 && n <= span) ids.add(n)
    return Array.from(ids).filter(n => n <= span).sort((a,b) => a-b)
}
// Minimal edits for sorted unique IDs. Existing delegates keep identity.
function edits(oldIds, newIds) {
    const out = []; let i = 0, j = 0, at = 0
    while (i < oldIds.length || j < newIds.length) {
        if (oldIds[i] === newIds[j]) { i++; j++; at++; continue }
        if (j === newIds.length || (i < oldIds.length && oldIds[i] < newIds[j])) {
            out.push({remove: true, at}); i++
        } else { out.push({remove:false, at, id:newIds[j++]}); at++ }
    }
    return out
}
