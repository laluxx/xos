// Non-reactive, bounded diagnostics. No samples, URLs, window titles or
// output connector names are retained. All timings describe the QML clock,
// not GPU presentation or compositor frame completion.
const limits = [4, 8, 12, 17, 25, 34, 50, 100, 250]
const keys = ["sourceFrames", "invalidFrames", "inactiveFrames", "clockTicks",
    "publications", "clockPublications", "tailTicks", "invalidIntervals"]

function create() {
    const counters = {}
    for (const key of keys) counters[key] = 0
    return {counters, histogram: new Array(limits.length + 1).fill(0),
        clockMs: 0, maxClockMs: 0, lastSource: null, nextToken: 1, surfaces: {}}
}

function count(state, key) {
    if (keys.includes(key)) state.counters[key] += 1
}

function observeClock(state, milliseconds) {
    count(state, "clockTicks")
    if (!Number.isFinite(milliseconds) || milliseconds <= 0) {
        count(state, "invalidIntervals")
        return
    }
    const index = limits.findIndex(limit => milliseconds <= limit)
    state.histogram[index < 0 ? limits.length : index] += 1
    state.clockMs += milliseconds
    state.maxClockMs = Math.max(state.maxClockMs, milliseconds)
}

function register(state, report) {
    const token = state.nextToken++
    state.surfaces[token] = report
    return token
}

function update(state, token, report) {
    if (Object.prototype.hasOwnProperty.call(state.surfaces, token))
        state.surfaces[token] = report
}

function remove(state, token) {
    delete state.surfaces[token]
}

// Estimate primary shader draws and explicit layer source allocation. Qt's
// automatic texture size is estimated using DPR; explicit textureSize is
// expressed in pixels. Intermediate effect buffers are not counted here.
function resources(strips, rendering, dpr, planFor) {
    const report = {strips: strips.length, drawingStrips: 0, shaderPasses: 0,
        glowLayers: 0, glowSourcePixels: 0}
    if (!rendering) return report
    const ratio = Number.isFinite(dpr) ? Math.max(1, dpr) : 1
    for (const box of strips) {
        if (!(box.width > 0 && box.height > 0)) continue
        const plan = planFor(box.edge, box.width, box.height, box.config)
        report.drawingStrips += 1
        report.shaderPasses += 1 + Number(plan.trail) + Number(plan.ribbon) + Number(plan.reflect)
        if (plan.glow) {
            const factor = box.config.glowQuality === 100 ? ratio : box.config.glowQuality / 100
            report.glowLayers += 1
            report.glowSourcePixels += Math.ceil(plan.main.width * factor) * Math.ceil(plan.main.height * factor)
        }
    }
    return report
}

function summary(state, now) {
    const totals = {surfaces: 0, strips: 0, drawingStrips: 0, shaderPasses: 0,
        glowLayers: 0, glowSourcePixels: 0, contours: 0,
        contourShapeSections: 0, contourShaderTiles: 0, contourShaderReady: 0}
    for (const report of Object.values(state.surfaces)) {
        totals.surfaces += 1
        for (const key of Object.keys(report)) totals[key] += report[key]
    }
    const samples = state.histogram.reduce((a,b) => a+b, 0)
    let cumulative = 0, p95 = null
    for (let i = 0; samples > 0 && i < state.histogram.length; i++) {
        cumulative += state.histogram[i]
        if (cumulative >= Math.ceil(samples * 0.95)) {
            p95 = i < limits.length ? limits[i] : null
            break
        }
    }
    return {counters: Object.assign({}, state.counters), resources: totals,
        sourceAgeMs: state.lastSource === null || !Number.isFinite(now) ? null : Math.max(0, now-state.lastSource),
        clock: {samples, elapsedMs: state.clockMs, maxMs: state.maxClockMs,
            p95UpperMs: p95, histogram: state.histogram.slice(), limitsMs: limits.slice()}}
}
