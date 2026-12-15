// Pure geometry and response policy. All distances are logical pixels;
// the audio stream contains 64 normalized bands, ordered low to high.
const edges = ["top", "bottom", "left", "right"]
const defaults = {
    enabled: true, top: true, bottom: true, left: true, right: true,
    scope: "all", style: "rounded", fill: "fade", palette: "theme",
    depth: 100, inset: 5, bar: 4, gap: 3, opacity: 80,
    floor: 0, peaks: false, mapping: "corners", reverse: false,
    gain: 110, bass: 115, mid: 100, treble: 110, gate: 3,
    attack: 35, release: 180, peakDecay: 1200, hideSilence: true,
    renderRate: "display", interpolation: "inertial", blendTime: 32,
    amplitudeCurve: 55, baseInk: 95, tipInk: 25,
    glowStrength: 0, glowRadius: 24, glowColor: "primary", glowQuality: 100,
    trailStrength: 0, reflectionStrength: 0, reflectionDepth: 25,
    ribbonStrength: 0, ribbonScale: 65, ribbonColor: "secondary",
    artworkMix: 100, artworkVividness: 100, artworkTint: 0, artworkPulse: 0, artworkMediaAccent: false, artworkShellAccent: false,
    composition: "hybrid", contourStyle: "line", contourRadius: 36, contourDepth: 55,
    contourWidth: 2, contourOpacity: 65, contourDetail: 192, contourPhase: 0,
    contourSmoothing: 35, contourColor: "secondary", contourMapping: "mirror", contourRate: "60",
    contourBackend: "shape", contourInnerReach: 45, contourFillOpacity: 18,
    contourHaloStrength: 0, contourHaloWidth: 12, contourColorMix: 0, contourFloor: 0,
    audioAdaptive: false, audioTarget: 45, audioAdaptTime: 1600, audioMaxGain: 180,
    audioTransient: 0, audioThreshold: 180, audioDecay: 220, audioFocus: "balanced", audioRemap: 100
}
const ranges = {depth:[16,400], inset:[0,80], bar:[2,24], gap:[1,16], opacity:[5,100],
    floor:[0,12], gain:[0,300], bass:[0,300], mid:[0,300], treble:[0,300],
    gate:[0,30], attack:[0,250], release:[0,1000], peakDecay:[100,3000],
    blendTime:[0,80], amplitudeCurve:[20,200], baseInk:[0,100], tipInk:[0,100],
    glowStrength:[0,100], glowRadius:[4,64], trailStrength:[0,100],
    reflectionStrength:[0,100], reflectionDepth:[10,45],
    ribbonStrength:[0,100], ribbonScale:[10,100], artworkMix:[0,100],
    artworkVividness:[0,200], artworkTint:[0,40], artworkPulse:[0,20], contourRadius:[8,180], contourDepth:[0,240],
    contourWidth:[1,12], contourOpacity:[0,100], contourDetail:[64,384],
    contourPhase:[0,100], contourSmoothing:[0,100], contourInnerReach:[0,100],
    contourFillOpacity:[0,100], contourHaloStrength:[0,100], contourHaloWidth:[2,48],
    contourColorMix:[0,100], contourFloor:[0,30],
    audioTarget:[10,80], audioAdaptTime:[250,5000], audioMaxGain:[100,300],
    audioTransient:[0,100], audioThreshold:[100,400], audioDecay:[80,800], audioRemap:[50,200]}
const choices = {scope:["all","primary","focused"], style:["rounded","square","segments","dots","wave"],
    fill:["fade","solid","blend"], palette:["theme","contrast","warm","cool","mono","artwork"], mapping:["corners","along"],
    renderRate:["source","60","90","120","display"], interpolation:["linear","smooth","direct","inertial"],
    glowColor:["primary","secondary"], ribbonColor:["primary","secondary"], glowQuality:[100,50,25],
    composition:["strips","hybrid","contour"], contourStyle:["line","double","ribbon"],
    contourColor:["primary","secondary"], contourMapping:["mirror","cycle"], contourRate:["30","60","display"], contourBackend:["shape","shader"], audioFocus:["balanced","bass","treble"]}
function clamp(v, lo, hi) { return Math.max(lo, Math.min(hi, v)) }
function normalise(input) {
    const out = {}
    for (const k of Object.keys(defaults)) {
        const v = input && Object.prototype.hasOwnProperty.call(input,k) ? input[k] : undefined
        out[k] = ranges[k] ? (typeof v === "number" && Number.isFinite(v) ? Math.round(clamp(v,...ranges[k])) : defaults[k])
            : choices[k] ? (choices[k].includes(v) ? v : defaults[k])
            : typeof v === "boolean" ? v : defaults[k]
    }
    return out
}
function onScreen(scope, name, primary, focused) {
    return !!name && (scope === "all" || name === (scope === "focused" ? (focused || primary) : primary))
}
// Horizontal strips own corners; side strips occupy the remaining height.
// Narrow surfaces are clamped so strips never intersect or escape bounds.
function boxes(width, height, input, scale = 1) {
    const o=normalise(input), w=Math.max(0, Number.isFinite(width)?width:0), h=Math.max(0,Number.isFinite(height)?height:0)
    const factor=Number.isFinite(scale)?clamp(scale,0.05,1):1
    const inset=Math.min(o.inset*factor,w/2,h/2), iw=w-2*inset, ih=h-2*inset
    const hd=Math.min(o.depth*factor,ih/(Number(o.top)+Number(o.bottom)||1)), vd=Math.min(o.depth*factor,iw/(Number(o.left)+Number(o.right)||1))
    const upper=o.top?hd:0, lower=o.bottom?hd:0, sideHeight=Math.max(0,ih-upper-lower)
    const result=[]
    if(o.top) result.push({edge:"top",x:inset,y:inset,width:iw,height:hd})
    if(o.bottom) result.push({edge:"bottom",x:inset,y:h-inset-hd,width:iw,height:hd})
    if(o.left) result.push({edge:"left",x:inset,y:inset+upper,width:vd,height:sideHeight})
    if(o.right) result.push({edge:"right",x:w-inset-vd,y:inset+upper,width:vd,height:sideHeight})
    return result.filter(b=>b.width>0 && b.height>0)
}
function zero() { return new Array(64).fill(0) }
function parseFrame(line) {
    if(typeof line!=="string" || line.length > 2048) return null
    const fields=line.trim().replace(/;$/, "").split(";")
    if(fields.length!==64 || fields.some(x=>!/^\d+(?:\.\d+)?$/.test(x))) return null
    return fields.map(x=>clamp(Number(x)/100,0,1))
}
function weight(i,o) {
    const p=i/63*2
    return (p<=1 ? o.bass+(o.mid-o.bass)*p : o.mid+(o.treble-o.mid)*(p-1))/100
}
function response(raw, previous, peaks, input, elapsed) {
    const o=normalise(input), dt=clamp(Number.isFinite(elapsed)?elapsed:1000/30,1,250)
    const bands=zero(), highs=zero()
    for(let i=0;i<64;i++) {
        const r=Number.isFinite(raw[i])?clamp(raw[i],0,1):0
        const target=r<=o.gate/100?0:clamp((r-o.gate/100)/(1-o.gate/100)*o.gain/100*weight(i,o),0,1)
        const old=Number.isFinite(previous[i])?clamp(previous[i],0,1):0
        const tau=target>old?o.attack:o.release
        const next=tau===0?target:old+(target-old)*(1-Math.exp(-dt/tau))
        bands[i]=Math.abs(next-target)<0.001?target:next
        highs[i]=Math.max(bands[i],(Number.isFinite(peaks[i])?clamp(peaks[i],0,1):0)-dt/o.peakDecay,0)
    }
    return {bands,peaks:highs, audible:bands.some(v=>v>0.003)|| (tracksPeaks(o)&&highs.some(v=>v>0.003))}
}
function sample() {
    return zero().map((_,i)=>0.07+0.74*Math.exp(-Math.pow((i-5)/12,2))+0.23*Math.exp(-Math.pow((i-28)/11,2)))
}


// Presentation is independent of capture and envelope timing. A transition
// always starts at the last *published* frame, never an unseen target.
// One frame clock is shared by all perimeter surfaces and live previews.
function frame(bands, peaks, showPeaks) {
    const highs = showPeaks ? peaks : bands
    return { bands, peaks: highs, audible: bands.some(v => v > 0.003)
        || (showPeaks && highs.some(v => v > 0.003)) }
}
function sameFrame(a, b) {
    return a === b || (a.bands.every((v,i) => v === b.bands[i])
        && a.peaks.every((v,i) => v === b.peaks[i]))
}
function settled(value = frame(zero(), zero(), false)) {
    return { shown: value, from: value, target: value, elapsed: 0, credit: 0, pending: false }
}
function direct(o, motion) {
    return !motion || o.renderRate === "source" || o.interpolation === "direct" || o.blendTime === 0
}
function retarget(state, target, options, motion = true) {
    if (direct(options, motion)) return sameFrame(state.shown, target) && !state.pending
        ? state : settled(target)
    if (state.target && sameFrame(state.target, target)) return state
    if (sameFrame(state.shown, target) && !(options.interpolation === "inertial" && state.velocity?.bands.some(v=>Math.abs(v)>1e-9))) return settled(target)
    return { shown: state.shown, from: state.shown, target, elapsed: 0,
        credit: state.pending ? state.credit : 0, pending: true,
        tangent: options.interpolation === "inertial" ? inertialTangents(state.velocity, state.shown, options.blendTime) : null,
        velocity: options.interpolation === "inertial" ? state.velocity ?? null : null }
}
function blendFrame(from, target, amount, showPeaks) {
    const p = clamp(amount, 0, 1)
    if (p === 1) return target
    if (p === 0) return from
    const bands = from.bands.map((v,i) => v + (target.bands[i]-v)*p)
    const peaks = showPeaks ? from.peaks.map((v,i) => Math.max(bands[i],v+(target.peaks[i]-v)*p)) : bands
    return frame(bands, peaks, showPeaks)
}
function advance(state, elapsed, options, motion = true) {
    if (!state.pending) return state
    if (direct(options, motion)) return settled(state.target)
    const dt = Number.isFinite(elapsed) ? clamp(elapsed,0,250) : 0
    if (dt === 0) return state
    const age = state.elapsed + dt
    const period = options.renderRate === "display" ? 0 : 1000 / Number(options.renderRate)
    const credit = state.credit + dt
    // Fractional remainder prevents 144Hz -> 60Hz becoming a 48Hz divider.
    // A delayed compositor frame never causes a burst of catch-up updates.
    if (period > 0 && credit + 1e-7 < period)
        return Object.assign({}, state, {elapsed:age, credit})
    const p = clamp(age / options.blendTime, 0, 1)
    if (p >= 1) return settled(state.target)
    const eased = options.interpolation === "smooth" ? p*p*(3-2*p) : p
    if (options.interpolation === "inertial") {
        const next = inertialFrame(state, p, options)
        return Object.assign({}, state, {elapsed:age, credit:period > 0 ? credit % period : 0,
            shown:next.frame, velocity:next.velocity})
    }
    return Object.assign({}, state, {elapsed:age,
        credit:period > 0 && credit >= period ? credit % period : 0,
        shown:blendFrame(state.from,state.target,eased,tracksPeaks(options))})
}


// Afterimages share the existing falling peak envelope. The marker switch
// still controls caps independently; hidden history is not published otherwise.
function tracksPeaks(o) { return o.peaks || o.trailStrength > 0 }

// A reflection occupies a bounded fraction of the original strip, on the
// screen-edge side of the common baseline. No extra space is taken from
// neighbouring strips, even on very small outputs. Coordinates are local.
function effectPlan(edge, width, height, input) {
    const o = normalise(input)
    const w = Math.max(0, Number.isFinite(width) ? width : 0)
    const h = Math.max(0, Number.isFinite(height) ? height : 0)
    const horizontal = edge === "top" || edge === "bottom"
    const depth = horizontal ? h : w
    const reflected = o.reflectionStrength > 0 && depth >= 2
        ? depth * o.reflectionDepth / 100 : 0
    const main = {x:0, y:0, width:w, height:h}
    const mirror = {x:0, y:0, width:w, height:h}
    if (horizontal) {
        main.height -= reflected; mirror.height = reflected
        if (edge === "top") main.y = reflected
        else mirror.y = main.height
    } else {
        main.width -= reflected; mirror.width = reflected
        if (edge === "left") main.x = reflected
        else mirror.x = main.width
    }
    return { main, mirror, horizontal, reflect: reflected > 0,
        glow: o.glowStrength > 0 && w > 0 && h > 0,
        trail: o.trailStrength > 0, ribbon: o.ribbonStrength > 0 }
}

// Scale the rendered reach rather than the raw frequency amplitude.
// Inverting the shader's power curve makes the percentage intuitive.
function scaledBands(bands, reach, curve) {
    const factor = Math.pow(clamp(reach,0,100)/100, 1/clamp(curve/100,0.2,2))
    return bands.map(v => clamp(Number.isFinite(v)?v:0,0,1)*factor)
}

// Recipes operate only on the effects group. The user's geometry, palette,
// audio response, monitor choice and other rendering preferences survive.
const effectKeys = ["glowStrength","glowRadius","glowColor","glowQuality",
    "trailStrength","reflectionStrength","reflectionDepth","ribbonStrength","ribbonScale","ribbonColor"]
const effectRecipes = {
    clean: {},
    halo: {glowStrength:65, glowRadius:28, glowQuality:50},
    echo: {glowStrength:25, glowRadius:16, glowQuality:50, trailStrength:45},
    glass: {glowStrength:35, glowRadius:16, reflectionStrength:35, reflectionDepth:25},
    ribbon: {glowStrength:35, glowRadius:24, glowQuality:50, ribbonStrength:60, ribbonScale:75, trailStrength:20}
}
function applyEffectRecipe(input, name) {
    const o = normalise(input)
    if (!Object.prototype.hasOwnProperty.call(effectRecipes, name)) return o
    for (const key of effectKeys) o[key] = defaults[key]
    return normalise(Object.assign(o, effectRecipes[name]))
}
function effectRecipeName(input) {
    const o = normalise(input)
    return Object.keys(effectRecipes).find(name => {
        const recipe = applyEffectRecipe(o, name)
        return effectKeys.every(key => o[key] === recipe[key])
    }) || ""
}

// Studio overrides affect presentation only. Audio, palette, capture scope,
// and effects remain shared: a monitor cannot silently start another clock.
const overrideKeys = ["depth","bar","gap","floor","opacity","style","fill","mapping","reverse"]
const contourKeys = ["composition","contourStyle","contourRadius","contourDepth","contourWidth",
    "contourOpacity","contourDetail","contourPhase","contourSmoothing","contourColor","contourMapping","contourRate",
    "contourBackend","contourInnerReach","contourFillOpacity","contourHaloStrength",
    "contourHaloWidth","contourColorMix","contourFloor"]
// Extension keys are optional in old schema-1 exports, but validated whenever present.
const audioKeys = ["audioAdaptive","audioTarget","audioAdaptTime","audioMaxGain",
    "audioTransient","audioThreshold","audioDecay","audioFocus","audioRemap"]
const maxOverrides = 64
const maxPresets = 16
function monitorKey(value) {
    return typeof value === "string" && /^[A-Za-z0-9_.:-]{1,80}$/.test(value) ? value : ""
}
function validTarget(monitor, edge) {
    return (monitor === "" || monitorKey(monitor) === monitor)
        && (edge === "" || edges.includes(edge)) && (monitor !== "" || edge !== "")
}
function patch(input) {
    const out = {}
    const safe = normalise(input)
    for (const key of overrideKeys)
        if (input && Object.prototype.hasOwnProperty.call(input,key)) {
            const v = input[key]
            if (ranges[key] ? typeof v === "number" && Number.isFinite(v)
                : choices[key] ? choices[key].includes(v) : typeof v === "boolean") out[key] = safe[key]
        }
    return out
}
function overrides(input) {
    const out = []
    if (!Array.isArray(input)) return out
    for (const row of input.slice(0,maxOverrides)) {
        if (!row || !validTarget(row.monitor,row.edge)) continue
        const values = patch(row.values)
        if (!Object.keys(values).length) continue
        if (out.some(r => r.monitor === row.monitor && r.edge === row.edge)) continue
        out.push({monitor:row.monitor,edge:row.edge,values})
    }
    return out.sort((a,b) => a.monitor < b.monitor ? -1 : a.monitor > b.monitor ? 1
        : a.edge < b.edge ? -1 : a.edge > b.edge ? 1 : 0)
}
function targetPatch(rows, monitor, edge) {
    return overrides(rows).find(r => r.monitor === monitor && r.edge === edge)?.values ?? {}
}
function editOverride(rows, monitor, edge, key, value) {
    const clean = overrides(rows)
    if (!validTarget(monitor,edge) || !overrideKeys.includes(key)) return clean
    const values = targetPatch(clean,monitor,edge)
    if (value === undefined) delete values[key]
    else {
        const next = patch({[key]:value})
        if (!Object.keys(next).length) return clean
        values[key] = next[key]
    }
    return replaceOverride(clean,monitor,edge,values)
}
function replaceOverride(rows, monitor, edge, values) {
    const clean = overrides(rows)
    if (!validTarget(monitor,edge)) return clean
    const rest = clean.filter(r => r.monitor !== monitor || r.edge !== edge)
    const next = patch(values)
    if (Object.keys(next).length) {
        if (rest.length >= maxOverrides) return clean
        rest.push({monitor,edge,values:next})
    }
    return overrides(rest)
}
// Precedence: base -> global edge -> monitor -> monitor edge. Explicitly
// setting a value equal to its parent still pins it until it is inherited.
function edgeOptions(base, rows, monitor, edge) {
    return resolvedEdge(normalise(base),overrides(rows),monitor,edge)
}
function resolvedEdge(base, clean, monitor, edge) {
    const out = Object.assign({},base)
    for (const target of [["",edge],[monitor,""],[monitor,edge]]) {
        if (!validTarget(target[0],target[1])) continue
        const row = clean.find(r => r.monitor === target[0] && r.edge === target[1])
        if (row) Object.assign(out,row.values)
    }
    return out
}
function studioBoxes(width,height,base,rows,monitor,scale=1) {
    const o=normalise(base), w=Math.max(0,Number.isFinite(width)?width:0), h=Math.max(0,Number.isFinite(height)?height:0)
    const factor=Number.isFinite(scale)?clamp(scale,0.05,1):1
    const inset=Math.min(o.inset*factor,w/2,h/2), iw=w-2*inset, ih=h-2*inset
    const clean=overrides(rows)
    const configs=edges.map(e=>resolvedEdge(o,clean,monitor,e))
    const depths=edges.map((e,i)=>o[e]?configs[i].depth*factor:0)
    // Proportional compression preserves the selected asymmetry on small screens.
    for (const [a,b,limit] of [[0,1,ih],[2,3,iw]]) {
        const sum=depths[a]+depths[b]
        if(sum>limit && sum>0) { depths[a]*=limit/sum; depths[b]*=limit/sum }
    }
    const [t,b,l,r]=depths, side=Math.max(0,ih-t-b)
    const coords=[[inset,inset,iw,t],[inset,h-inset-b,iw,b],
        [inset,inset+t,l,side],[w-inset-r,inset+t,r,side]]
    return coords.map(([x,y,width,height],i)=>({edge:edges[i],x,y,width,height,config:configs[i]}))
        .filter(b=>b.width>0&&b.height>0)
}
function presetName(value) {
    if (typeof value !== "string") return ""
    const name=value.trim()
    return name.length<=48 && !/[\x00-\x1f\x7f]/.test(name) ? name : ""
}
function snapshot(base, rows) { return {base:normalise(base), overrides:overrides(rows)} }
function sameSnapshot(a,b) { return JSON.stringify(snapshot(a?.base,a?.overrides)) === JSON.stringify(snapshot(b?.base,b?.overrides)) }
function presetLibrary(input) {
    const out=[]
    if(!Array.isArray(input)) return out
    for(const row of input.slice(0,maxPresets)) {
        const name=presetName(row?.name)
        if(!name || !row.base || typeof row.base!=="object" || Array.isArray(row.base)
            || out.some(r=>r.name.toLowerCase()===name.toLowerCase())) continue
        out.push(Object.assign({name},snapshot(row.base,row.overrides)))
    }
    return out
}
function savePreset(library,name,state) {
    const clean=presetLibrary(library), label=presetName(name)
    if(!label || !state) return null
    const i=clean.findIndex(r=>r.name.toLowerCase()===label.toLowerCase())
    if(i<0 && clean.length>=maxPresets) return null
    const record=Object.assign({name:label},snapshot(state.base,state.overrides))
    if(i<0) clean.push(record); else clean[i]=record
    return clean
}
function exportPreset(name,state) {
    return JSON.stringify(Object.assign({schema:1,name:presetName(name)||"Visualizer"},snapshot(state.base,state.overrides)))
}
function importPreset(text) {
    if(typeof text!=="string" || text.length>65536) return null
    try {
        const data=JSON.parse(text)
        if(data?.schema!==1 || !presetName(data.name) || !data.base || typeof data.base!=="object"
            || Array.isArray(data.base) || !Array.isArray(data.overrides) || data.overrides.length>maxOverrides) return null
        // Require the full versioned base and reject invalid values rather than
        // silently importing a different look. Unknown future keys are ignored.
        const canonical=normalise(data.base)
        for(const k of Object.keys(defaults)) {
            // Schema 1 predates the contour. Missing extension keys inherit defaults.
            if ((contourKeys.includes(k) || audioKeys.includes(k)) && !Object.prototype.hasOwnProperty.call(data.base,k)) continue
            if(data.base[k]!==canonical[k]) return null
        }
        const rows=overrides(data.overrides)
        if(rows.length!==data.overrides.length) return null
        for(const row of data.overrides) {
            const safe=targetPatch(rows,row.monitor,row.edge)
            if(!row.values || Object.keys(row.values).some(k=>!overrideKeys.includes(k)||safe[k]!==row.values[k])) return null
        }
        return Object.assign({name:presetName(data.name)},snapshot(canonical,rows))
    } catch(error) { return null }
}

// An opt-in synthetic preview, deterministic and independent of microphone or
// system audio. The static sample stays the reduced-motion fallback.
function animatedSample(phase) {
    const t=Number.isFinite(phase)?phase:0
    return sample().map((v,i)=>clamp(v*(0.48+0.52*Math.abs(Math.sin(t*3.1+i*0.27)*Math.cos(t*1.7-i*0.12))),0,1))
}


// A Hermite segment carries the derivative of the last *published* sample.
// Bezier control points are confined to [0,1], so overshoot is bounded even
// during repeated reversals. A tangent is limited only where necessary.
function inertialTangents(velocity, shown, duration) {
    const limit = (values, speeds) => values.map((v,i) => clamp((speeds?.[i] ?? 0)*duration, -3*v, 3*(1-v)))
    return {bands:limit(shown.bands,velocity?.bands), peaks:limit(shown.peaks,velocity?.peaks)}
}
function inertialFrame(state, t, options) {
    const tangent = state.tangent ?? inertialTangents(null,state.from,options.blendTime)
    const smooth=t*t*(3-2*t), carry=t*(1-t)*(1-t)
    const slope=6*t*(1-t), carrySlope=(1-t)*(1-3*t)
    const calc=(a,b,m)=>a.map((v,i)=>clamp(v+(b[i]-v)*smooth+m[i]*carry,0,1))
    const speed=(a,b,m)=>a.map((v,i)=>((b[i]-v)*slope+m[i]*carrySlope)/options.blendTime)
    const bands=calc(state.from.bands,state.target.bands,tangent.bands)
    const bandSpeed=speed(state.from.bands,state.target.bands,tangent.bands)
    const peaks=calc(state.from.peaks,state.target.peaks,tangent.peaks)
    const peakSpeed=speed(state.from.peaks,state.target.peaks,tangent.peaks)
    for(let i=0;i<bands.length;i++) if(peaks[i]<bands[i]) {peaks[i]=bands[i];peakSpeed[i]=bandSpeed[i]}
    return {frame:frame(bands,peaks,tracksPeaks(options)),velocity:{bands:bandSpeed,peaks:tracksPeaks(options)?peakSpeed:bandSpeed}}
}

function reconfigure(state,target,options,motion) {
    if(direct(options,motion)) return settled(target)
    // Timing, rate and marker changes must not publish an unseen target.
    return retarget(Object.assign({},state,{target:null,pending:false}),target,options,motion)
}

function contourAvailable(o, w, h, factor=1) {
    return o.composition !== "strips" && o.contourOpacity > 0 && edges.some(e=>o[e])
        && Math.min(w,h) > 2*(o.inset+o.contourWidth)*factor+4
}

// Arc-length sampling with exact corner boundaries and a minimum per-edge
// budget. Cached by geometry, not rebuilt for every audio publication.
function contourBasis(w,h,o,factor=1) {
    if(Math.min(w,h) <= 2*(o.inset+o.contourWidth)*factor+4) return []
    const margin=(o.inset+o.contourWidth)*factor
    const iw=w-2*margin, ih=h-2*margin, radius=Math.min(o.contourRadius*factor,iw/2,ih/2)
    const horizontal=iw-2*radius, vertical=ih-2*radius, arc=Math.PI*radius/2
    const lengths=[horizontal,arc,vertical,arc,horizontal,arc,vertical,arc]
    const total=lengths.reduce((a,b)=>a+b,0)
    const n=o.contourDetail, out=[]
    // Include each exact corner midpoint even on extreme aspect ratios. The
    // remaining sample budget is proportional to section arc length; a thin
    // edge cannot disappear merely because the global pitch exceeds its span.
    const order=["top","right","bottom","left"]
    const spans=[horizontal+arc,vertical+arc,horizontal+arc,vertical+arc]
    const ideal=spans.map(v=>v/total*(n-8))
    const counts=ideal.map(v=>2+Math.floor(v))
    let remaining=n-counts.reduce((a,b)=>a+b,0)
    const remainder=[0,1,2,3].sort((a,b)=>(ideal[b]%1)-(ideal[a]%1)||a-b)
    for(let i=0;i<remaining;i++) counts[remainder[i%4]]++
    let start=-arc/2
    for(let side=0;side<4;side++) {
        for(let i=0;i<counts[side];i++) {
            const distance=((start+spans[side]*i/counts[side])%total+total)%total
            let d=distance,k=0
            while(k<7 && (d>=lengths[k] || lengths[k]===0)) {d-=lengths[k];k++}
            let x,y
            if(k===0) {x=radius+d;y=0}
            else if(k===2) {x=iw;y=radius+d}
            else if(k===4) {x=iw-radius-d;y=ih}
            else if(k===6) {x=0;y=ih-radius-d}
            else {
                const q=(k-1)/2, a=-Math.PI/2+q*Math.PI/2+d/radius
                const cx=q<2?iw-radius:radius, cy=q===0||q===3?radius:ih-radius
                x=cx+radius*Math.cos(a);y=cy+radius*Math.sin(a)
            }
            const dx=x+margin-w/2,dy=y+margin-h/2
            const p=contourPosition(distance/total,o)*63
            out.push({x:x+margin,y:y+margin,dx,dy,r:Math.hypot(dx,dy),
                edge:order[side],index:Math.floor(p),fraction:p-Math.floor(p)})
        }
        start+=spans[side]
    }
    return out
}

function contourPosition(position,o) {
    const p=((position+o.contourPhase/100)%1+1)%1
    const cycles=o.contourMapping==="mirror"?2:1
    const u=(p*cycles)%1
    return 1-Math.abs(2*u-1)
}
function filteredContourBands(bands, smoothing) {
    const levels=zero().map((_,i)=>clamp(Number.isFinite(bands[i])?bands[i]:0,0,1))
    const amount=smoothing/100
    if(amount===0) return levels
    return levels.map((v,i)=>v*(1-amount)+(levels[Math.max(0,i-1)]+levels[Math.min(63,i+1)])*amount/2)
}
function contourSignal(bands, position, o) {
    const levels=filteredContourBands(bands,o.contourSmoothing), index=contourPosition(position,o)*63
    const lower=Math.floor(index),upper=Math.min(63,lower+1)
    return levels[lower]+(levels[upper]-levels[lower])*(index-lower)
}
function contourMesh(basis,w,h,bands,o,factor=1) {
    if(!basis.length) return {outer:[],inner:[],ribbon:[]}
    const levels=filteredContourBands(bands,o.contourSmoothing)
    const cx=w/2,cy=h/2,depth=Math.min(o.contourDepth*factor,Math.min(w,h)*.36)
    const outer=[],inner=[]
    const floor=o.contourFloor/100, exponent=o.amplitudeCurve/100
    const wantsInner=o.contourStyle!=="line", reach=o.contourInnerReach/100
    for(const p of basis) {
        const a=levels[p.index]+(levels[Math.min(63,p.index+1)]-levels[p.index])*p.fraction
        const distance=depth*Math.max(floor,Math.pow(a,exponent))
        const displacement=p.r>0 ? distance/p.r : 0
        const s=Math.max(.2,1-displacement)
        outer.push({x:cx+p.dx*s,y:cy+p.dy*s})
        if(wantsInner) {
            const t=Math.max(.2,1-displacement*reach)
            inner.push({x:cx+p.dx*t,y:cy+p.dy*t})
        }
    }
    outer.push(outer[0]);if(inner.length)inner.push(inner[0])
    return {outer,inner,ribbon:o.contourStyle==="ribbon"?outer.concat(inner.slice().reverse(),outer.slice(0,1)):[]}
}
function contourPoints(basis,w,h,bands,o,factor=1,reach=1) {
    return reach===1?contourMesh(basis,w,h,bands,o,factor).outer
        : contourMesh(basis,w,h,bands,Object.assign({},o,{contourStyle:"double"}),factor).inner
}
// Shape tessellation has a separate publication cap. Final states are always
// delivered; a wall-clock rollback starts a fresh interval, never a stall.
function publishContour(previous,now,rate,settled) {
    return settled || rate==="display" || previous===null || now<previous || now-previous>=1000/Number(rate)-.5
}

// Actions are data-only and shared by IPC, keyboard and settings. Only the
// named field changes; all overrides and unrelated preferences survive.
function visualizerAction(input, name) {
    const o=normalise(input)
    if(name==="toggle") o.enabled=!o.enabled
    else if(name==="composition") o.composition=choices.composition[(choices.composition.indexOf(o.composition)+1)%choices.composition.length]
    else if(name==="style") o.style=choices.style[(choices.style.indexOf(o.style)+1)%choices.style.length]
    else if(name==="palette") o.palette=choices.palette[(choices.palette.indexOf(o.palette)+1)%choices.palette.length]
    else if(name==="gain-up") o.gain=clamp(o.gain+10,...ranges.gain)
    else if(name==="gain-down") o.gain=clamp(o.gain-10,...ranges.gain)
    else if(name==="glow") o.glowStrength=o.glowStrength?0:65
    else if(name==="peaks") o.peaks=!o.peaks
    else if(name==="motion") o.interpolation=o.interpolation==="inertial"?"linear":"inertial"
    else if(name==="contour-style") o.contourStyle=choices.contourStyle[(choices.contourStyle.indexOf(o.contourStyle)+1)%choices.contourStyle.length]
    else if(name==="contour-halo") o.contourHaloStrength=o.contourHaloStrength?0:45
    else if(name==="contour-fill") o.contourFillOpacity=o.contourFillOpacity?0:18
    else if(name==="contour-depth-up") o.contourDepth=clamp(o.contourDepth+10,...ranges.contourDepth)
    else if(name==="contour-depth-down") o.contourDepth=clamp(o.contourDepth-10,...ranges.contourDepth)
    else if(name==="contour-width-up") o.contourWidth=clamp(o.contourWidth+1,...ranges.contourWidth)
    else if(name==="contour-width-down") o.contourWidth=clamp(o.contourWidth-1,...ranges.contourWidth)
    else if(name==="contour-phase") o.contourPhase=(o.contourPhase+10)%100
    else if(name==="contour-mapping") o.contourMapping=o.contourMapping==="mirror"?"cycle":"mirror"
    else if(name==="contour-shape") o.contourBackend="shape"
    else if(name==="contour-shader") o.contourBackend="shader"
    else if(name==="audio-adaptive") o.audioAdaptive=!o.audioAdaptive
    else if(name==="audio-transient") o.audioTransient=o.audioTransient?0:35
    else if(name==="contour-rate") o.contourRate=choices.contourRate[(choices.contourRate.indexOf(o.contourRate)+1)%choices.contourRate.length]
    else return null
    return o
}


// Four stable sections share the exact endpoint of the neighboring section.
// Their visibility can animate independently without rebuilding path topology.
function contourSections(basis) {
    const sections={top:[],right:[],bottom:[],left:[]}
    if (!basis.length) return sections
    for(let i=0;i<basis.length;i++) {
        const prev=(i+basis.length-1)%basis.length
        if(basis[prev].edge!==basis[i].edge) {
            sections[basis[prev].edge].push(i)
        }
        sections[basis[i].edge].push(i)
    }
    // Top spans the seam: rotate the leading run after its trailing run.
    for(const edge of edges) {
        const indices=sections[edge]
        const breakAt=indices.findIndex((v,i)=>i>0&&v!==(indices[i-1]+1)%basis.length)
        if(breakAt>0) sections[edge]=indices.slice(breakAt).concat(indices.slice(0,breakAt))
    }
    return sections
}

function sectionMesh(mesh, indices, ribbon = true) {
    const outer=indices.map(i=>mesh.outer[i]),inner=mesh.inner.length ? indices.map(i=>mesh.inner[i]) : []
    return {outer,inner,ribbon:ribbon && outer.length && inner.length ? outer.concat(inner.slice().reverse(),outer.slice(0,1)) : []}
}

// Non-overlapping fragment dispatch boxes. The radial deformation moves each
// coordinate by at most depth; the stroke/halo margin covers the outer fringe.
// These rectangles are conservative estimates, not GPU allocation sizes.
function contourTiles(w,h,o,factor=1) {
    if(Math.min(w,h) <= 2*(o.inset+o.contourWidth)*factor+4) return []
    const depth=Math.min(o.contourDepth*factor,Math.min(w,h)*.36)
    const radius=Math.min(o.contourRadius*factor,w/2,h/2)
    // A rounded corner sits farther inward than either adjacent straight.
    const cornerInset=radius*(1-Math.SQRT1_2)
    const reach=Math.ceil((o.inset+o.contourWidth*2+o.contourHaloWidth)*factor+depth+cornerInset+2)
    const dy=Math.min(h/2,reach),dx=Math.min(w/2,reach)
    return [{x:0,y:0,width:w,height:dy},{x:0,y:h-dy,width:w,height:dy},
        {x:0,y:dy,width:dx,height:h-2*dy},{x:w-dx,y:dy,width:dx,height:h-2*dy}].filter(b=>b.width>0&&b.height>0)
}

// Curated complete visual looks, distinct from effect-only recipes. Preserve
// deployment topology and enabled state; custom snapshots can include these.
const profilePlacement = ["enabled","top","bottom","left","right","scope"]
const visualProfiles = [
    {id:"aurora", label:"Aurora", note:"Artwork ribbon · soft halo", values:{composition:"contour", contourStyle:"ribbon", contourDepth:75, contourRadius:48, contourHaloStrength:45, contourHaloWidth:22, contourColorMix:70, contourOpacity:70, contourSmoothing:45, palette:"artwork", audioAdaptive:true, audioTransient:15}},
    {id:"minimal", label:"Minimal", note:"Quiet monochrome outline", values:{composition:"contour", contourStyle:"line", contourDepth:24, contourOpacity:48, contourWidth:1, palette:"mono", contourRate:"30", contourDetail:128, attack:60, release:300}},
    {id:"pulse", label:"Pulse", note:"Bass-responsive hybrid", values:{composition:"hybrid", contourStyle:"double", contourDepth:92, contourHaloStrength:40, contourHaloWidth:20, bass:145, gain:105, audioAdaptive:true, audioTransient:45, audioFocus:"bass", audioRemap:135, attack:20, release:130, palette:"artwork"}},
    {id:"ambient", label:"Ambient", note:"Slow luminous ribbons", values:{composition:"contour", contourStyle:"ribbon", contourDepth:64, contourRadius:64, contourHaloStrength:30, contourHaloWidth:28, contourFillOpacity:26, contourSmoothing:65, attack:110, release:650, blendTime:60, audioAdaptive:true, audioTarget:35, palette:"cool"}},
    {id:"classic", label:"Classic", note:"Original rounded equalizer", values:{composition:"strips", style:"rounded", interpolation:"linear"}},
    {id:"economy", label:"Economy", note:"Single-pass bars · source rate", values:{composition:"strips", style:"rounded", renderRate:"source", interpolation:"direct", opacity:60, depth:60}}
]
function profileOptions(input, id) {
    const profile=visualProfiles.find(p=>p.id===id)
    if(!profile) return null
    const current=normalise(input), next=normalise(profile.values)
    for(const key of profilePlacement) next[key]=current[key]
    return next
}
function activeProfile(input) {
    const current=normalise(input)
    return visualProfiles.find(p=>JSON.stringify(profileOptions(current,p.id))===JSON.stringify(current))?.id || "custom"
}
function nextProfile(input, direction) {
    const index=visualProfiles.findIndex(p=>p.id===activeProfile(input))
    return visualProfiles[index<0?(direction<0?visualProfiles.length-1:0):(index+direction+visualProfiles.length)%visualProfiles.length].id
}

// Cyclic phase changes follow the shortest arc from the displayed value.
// Tie-breaking at half a turn follows the positive direction.
function phaseTarget(current, requested) {
    const delta = ((requested-current)%100+100)%100
    return current+(delta>50?delta-100:delta)
}
function namedProfile(input,rows,library) {
    const current=snapshot(input,rows)
    return presetLibrary(library).find(p=>sameSnapshot(current,p))?.name || ""
}
