// Cava already supplies normalized, mono, frequency-ordered amplitudes.
// This stage is a visual control signal, not an audio compressor or BPM tracker.
// State belongs to one capture stream. No wall clock, IO, or renderer state.
const count = 64
const zero = () => Array(count).fill(0)
const bound = (v, a, b) => Math.max(a, Math.min(b, v))
const unit = v => Number.isFinite(v) ? bound(v, 0, 1) : 0
const approach = (from, to, dt, tau) => from + (to - from) * -Math.expm1(-dt / tau)
function create() {
    return {previous:zero(), gain:1, fluxMean:0, fluxDeviation:0, pulse:0,
        warm:0, cooldown:0, onsets:0, energy:0}
}
function advance(state, input, options, elapsed, source = true) {
    // Preserve the exact legacy signal and avoid allocations in the default path.
    if (!options.audioAdaptive && options.audioTransient === 0 && options.audioRemap === 100)
        return {bands:input, state:state.warm || state.gain !== 1 || state.pulse ? create() : state, onset:false}
    const dt = bound(Number.isFinite(elapsed) ? elapsed : 33.333, 1, 250)
    const gate = options.gate / 100
    const raw = Array.from({length:count}, (_,i) => unit(input[i]))
    // Gate before measuring energy: silence must never demand infinite gain.
    const gated = raw.map(v => v > gate ? (v-gate)/(1-gate) : 0)
    const energy = Math.sqrt(gated.reduce((s,v)=>s+v*v,0)/count)
    const audible = energy > .005
    const wanted = options.audioAdaptive && audible
        ? bound(options.audioTarget/100 / energy, .35, options.audioMaxGain/100) : 1
    const tau = wanted < state.gain ? Math.max(50,options.audioAdaptTime/4) : options.audioAdaptTime
    const gain = bound(approach(state.gain,wanted,dt,tau),.35,options.audioMaxGain/100)
    const logged = gated.map(v=>Math.log1p(9*v))
    const focus = options.audioFocus
    let flux = 0, weights = 0
    for(let i=0;i<count;i++) {
        const w = focus === 'bass' ? 1+2*(1-i/63) : focus === 'treble' ? 1+2*i/63 : 1
        flux += w*Math.max(0,logged[i]-state.previous[i]); weights += w
    }
    flux /= weights
    // Positive spectral flux, adaptive mean/deviation, refractory window.
    // Never infer transients from synthetic tail frames or the first frame.
    const threshold = Math.max(.025, state.fluxMean + (options.audioThreshold/100)*Math.max(.012,state.fluxDeviation))
    const cooldown = Math.max(0,state.cooldown-dt)
    const onset = source && options.audioTransient > 0 && audible && state.warm>=250 && cooldown===0 && flux>threshold
    const mean = source ? approach(state.fluxMean,flux,dt,1000) : state.fluxMean
    const deviation = source ? approach(state.fluxDeviation,Math.abs(flux-state.fluxMean),dt,1000) : state.fluxDeviation
    const pulse = onset ? 1 : state.pulse*Math.exp(-dt/options.audioDecay)
    const multiplier = (options.audioAdaptive ? gain : 1)*(1+options.audioTransient/100*pulse)
    // Warp normalized band coordinates, not physical Hz. Both endpoints fixed.
    const exponent = options.audioRemap/100
    const result = raw.map((v,i)=> {
        const at = Math.pow(i/63,exponent)*63, j=Math.floor(at), f=at-j
        const g=gated[j]+(gated[Math.min(63,j+1)]-gated[j])*f
        // SpectrumPolicy applies the gate itself. Re-encode gated values so
        // disabled effects remain exactly the old response and no double gate.
        if (multiplier===1 && exponent===1) return v
        return g===0 ? 0 : gate+(1-gate)*unit(g*multiplier)
    })
    return {bands:result, state:{previous:logged, gain, fluxMean:mean, fluxDeviation:deviation,
        pulse:pulse<.001?0:pulse,warm:source?Math.min(1000,state.warm+dt):0,
        cooldown:onset?180:cooldown,onsets:state.onsets+Number(onset),energy}, onset}
}
