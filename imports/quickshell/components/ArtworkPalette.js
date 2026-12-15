// Palette policy independent of the decoder and QML. All RGB values in [0,1].
// OKLab is used to rank chromatic candidates, not to claim display colorimetry.
function clamp(v, lo = 0, hi = 1) { return Math.max(lo, Math.min(hi, v)); }
function linear(v) { return v <= 0.04045 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4); }
function srgb(v) { return v <= 0.0031308 ? 12.92 * v : 1.055 * Math.pow(v, 1 / 2.4) - 0.055; }
function lab(c) {
    const [r,g,b] = c.map(linear);
    const l = Math.cbrt(.4122214708*r+.5363325363*g+.0514459929*b);
    const m = Math.cbrt(.2119034982*r+.6806995451*g+.1073969566*b);
    const s = Math.cbrt(.0883024619*r+.2817188376*g+.6299787005*b);
    return [.2104542553*l+.793617785*m-.0040720468*s,
        1.9779984951*l-2.428592205*m+.4505937099*s,
        .0259040371*l+.7827717662*m-.808675766*s];
}
function distance(a,b) { return Math.hypot(a[0]-b[0],a[1]-b[1],a[2]-b[2]); }
function luminance(c) { const [r,g,b]=c.map(linear); return .2126*r+.7152*g+.0722*b; }
function contrast(a,b) { const x=luminance(a),y=luminance(b); return (Math.max(x,y)+.05)/(Math.min(x,y)+.05); }
// Interpolate in linear light. Exact endpoints avoid round-trip drift.
function mix(a,b,t) {
    t=clamp(Number.isFinite(t)?t:0);
    if(t===0)return a.slice(); if(t===1)return b.slice();
    return a.map((v,i)=>clamp(srgb(linear(v)*(1-t)+linear(b[i])*t)));
}
function histogram(rows) {
    if(!Array.isArray(rows))return [];
    return rows.slice(0,12).filter(x=>x && Array.isArray(x.rgb) && x.rgb.length===3
        && x.rgb.every(v=>Number.isInteger(v)&&v>=0&&v<=255)
        && Number.isFinite(x.weight)&&x.weight>0&&x.weight<=1)
        .map(x=>({rgb:x.rgb.map(v=>v/255),weight:x.weight}));
}
function ensureInk(rgb, ground, minimum=3) {
    if(contrast(rgb,ground)>=minimum)return rgb.slice();
    const black=[0,0,0],white=[1,1,1], target=contrast(white,ground)>=contrast(black,ground)?white:black;
    let lo=0,hi=1;
    for(let i=0;i<16;i++){const mid=(lo+hi)/2;if(contrast(mix(rgb,target,mid),ground)>=minimum)hi=mid;else lo=mid;}
    return mix(rgb,target,hi);
}
function vivid(rgb, amount) {
    const grey=luminance(rgb), neutral=[srgb(grey),srgb(grey),srgb(grey)];
    return rgb.map((v,i)=>clamp(neutral[i]+(v-neutral[i])*amount));
}
function select(rows, fallback, ground, strength=1, saturation=1) {
    const candidates=histogram(rows).map(x=>({rgb:x.rgb,weight:x.weight,lab:lab(x.rgb)}));
    strength=clamp(strength); saturation=clamp(saturation,0,2);
    // Suppress near-neutral pixels unless the cover has no chromatic candidates.
    const score=x=>Math.sqrt(x.weight)*(.12+Math.hypot(x.lab[1],x.lab[2])*4)*(.65+.35*(1-Math.abs(x.lab[0]-.65)));
    candidates.sort((a,b)=>score(b)-score(a));
    if(!candidates.length || strength===0)return fallback.map(x=>x.slice());
    const first=candidates[0];
    let second=null,best=0;
    for(const candidate of candidates.slice(1)){
        const d=distance(candidate.lab,first.lab), rank=score(candidate)*d;
        if(d>=.12&&rank>best){second=candidate;best=rank;}
    }
    const base=[first.rgb,second?second.rgb:mix(first.rgb,fallback[1],.45)];
    return base.map((rgb,i)=>ensureInk(mix(fallback[i],vivid(rgb,saturation),strength),ground));
}
// Cache keys are literal source strings. Never index untrusted strings as
// object property names; keep immutable, bounded records instead.
function find(cache,url) { return cache.find(x=>x.url===url); }
function put(cache,url,rows,limit=24) { return [{url,rows}].concat(cache.filter(x=>x.url!==url)).slice(0,limit); }
function energy(bands) {
    if(!Array.isArray(bands)||bands.length<12)return 0;
    return bands.slice(0,12).reduce((s,v)=>s+(Number.isFinite(v)?clamp(v):0),0)/12;
}

// A pending job never replaces a committed palette. An explicit clear does.
function committed(cache,wanted,previous) {
    return !wanted ? "" : find(cache,wanted) ? wanted : previous;
}
function nextJob(cache,wanted,busy) {
    return !busy && wanted && !find(cache,wanted) ? wanted : "";
}
function foreground(rgb) {
    return contrast(rgb,[0,0,0]) >= contrast(rgb,[1,1,1]) ? [0,0,0] : [1,1,1];
}
