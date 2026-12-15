// Content tracks are sampled on the geometry clock. They carry no QML objects
// and cannot prolong the lifetime of a panel or grant input ownership.
function settled(value) { return {from:value,to:value,value,elapsed:0,duration:0,running:false,velocity:0}; }
function start(previous,target,duration,reset) {
    const from=reset ? 0 : previous.value;
    if (!(duration>0) || (from===target && (!previous.running || reset))) return settled(target);
    if (!reset && previous.running && previous.to===target && previous.duration===duration) return previous;
    // Cubic control points stay inside [0,1], even when reversing. Carry
    // velocity where feasible; at an envelope edge a stop is unavoidable.
    const carry=!reset && previous.running;
    const tangent=carry ? Math.max(-3*from,Math.min(3*(1-from),previous.velocity*duration)) : 0;
    return {from,to:target,value:from,elapsed:0,duration,running:true,carry,tangent,velocity:carry?tangent/duration:0};
}
function advance(track,dt) {
    if (!track.running || !(dt>0) || !Number.isFinite(dt)) return track;
    const elapsed=Math.min(track.duration,track.elapsed+dt);
    if(elapsed===track.duration) return settled(track.to);
    const t=elapsed/track.duration;
    // Fade-through uses a short decelerating reveal and a restrained exit.
    const delta=track.to-track.from, u=1-t;
    const phase=delta>0 ? 1-u*u*u : t*t;
    const value=track.carry ? track.from+delta*t*t*(3-2*t)+track.tangent*t*u*u : track.from+delta*phase;
    const velocity=track.carry ? (6*t*u*delta+(1-t)*(1-3*t)*track.tangent)/track.duration
        : delta*(delta>0?3*u*u:2*t)/track.duration;
    return Object.assign({},track,{value:Math.max(0,Math.min(1,value)),velocity,elapsed});
}
function budget(value) { return Math.max(0,Math.min(1000,Number.isFinite(value)?value:0)); }
function phase(expanded,geometryPending,contentPending,loaded,fromExpanded) {
    return expanded ? (!geometryPending&&!contentPending&&loaded ? 'expanded' : fromExpanded?'switching':'opening') : geometryPending||contentPending?'closing':'compact';
}
function offset(progress,direction,distance) { return (1-Math.max(0,Math.min(1,progress)))*direction*distance; }
// Optional telemetry: fixed-capacity ring; sort only on explicit inspection.
function record(samples,dt,limit) {
    if (!Number.isFinite(dt)||dt<=0) return;
    samples.values[samples.cursor]=dt;
    samples.cursor=(samples.cursor+1)%limit;
    samples.count=Math.min(limit,samples.count+1);
}
function statistics(samples) {
    const sorted=samples.values.slice(0,samples.count).sort((a,b)=>a-b);
    const at=p=>sorted.length?sorted[Math.ceil(sorted.length*p)-1]:0;
    return {count:sorted.length,medianMs:at(.5),p95Ms:at(.95),p99Ms:at(.99),maxMs:at(1)};
}
if(typeof module!=='undefined') module.exports={settled,start,advance,budget,phase,offset,record,statistics};
