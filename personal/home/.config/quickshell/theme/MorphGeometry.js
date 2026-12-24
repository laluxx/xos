// One interpolation phase for both axes. Overshooting curves remain available
// to decorative motion, but cannot push a panel outside its endpoint bounds.
function phase(value) {
    if (!Number.isFinite(value) || value <= 1e-9) return 0;
    // Absolute animation phases can lose a few ulps when subtracting start.
    // Landing must still produce the exact destination geometry.
    return value >= 1 - 1e-9 ? 1 : value;
}

function coordinate(from, to, progress) {
    const t = phase(progress);
    return t === 0 ? from : t === 1 ? to : from + (to - from) * t;
}

function distance(a, b) {
    return Math.hypot(b.width - a.width, b.height - a.height);
}

// A reversal should not spend the full duration travelling a small fraction
// of the original distance. A new, longer destination receives the full budget.
// This guarantees positional continuity, not velocity continuity.
function duration(current, target, previousFrom, previousTo, budget, interrupted) {
    if (!Number.isFinite(budget) || budget <= 0 || distance(current, target) === 0) return 0;
    if (!interrupted) return Math.round(budget);
    const previous = distance(previousFrom, previousTo);
    if (!(previous > 0)) return Math.round(budget);
    return Math.round(budget * Math.max(0.2, Math.min(1, distance(current, target) / previous)));
}

// First-order continuity under retargeting. A normal segment follows the
// configured easing; an interrupted segment carries the outgoing velocity.
// Cubic control points bound the path to the envelope of both destinations.
function cubic(a,b,c,d,t) {
    const u=1-t;
    return u*u*u*a+3*u*u*t*b+3*u*t*t*c+t*t*t*d;
}
// Evaluate the configured curve and its analytic derivative together. The
// x-coordinate is monotone for the theme's cubic segments. A bounded binary
// solve handles vertical tangents without a Newton iteration escaping a segment.
function slope(a,b,c,d,t) {
    const u=1-t;
    return 3*(u*u*(b-a)+2*u*t*(c-b)+t*t*(d-c));
}
function easingSample(t, spline, legacy) {
    if(t<=0) t=0;
    if(t>=1) return {value:1, derivative:0};
    if(spline.length) {
        let x=0,y=0;
        for(let i=0;i<spline.length;i+=6) {
            const ex=spline[i+4],ey=spline[i+5];
            if(t<=ex || i+6===spline.length) {
                // Convert the x polynomial once, then evaluate it with Horner's
                // rule during the same bounded 22-step solve. The curve,
                // bracket, endpoint behavior and derivative are unchanged.
                const xb=3*(spline[i]-x);
                const xc=3*(spline[i+2]-spline[i])-xb;
                const xd=ex-x-xb-xc;
                let lo=0,hi=1;
                for(let j=0;j<22;j++) {
                    const m=(lo+hi)/2;
                    if(((xd*m+xc)*m+xb)*m+x<t) lo=m; else hi=m;
                }
                const u=(lo+hi)/2;
                const raw=cubic(y,spline[i+1],spline[i+3],ey,u);
                const dx=slope(x,spline[i],spline[i+2],ex,u);
                const dy=slope(y,spline[i+1],spline[i+3],ey,u);
                return {value:phase(raw), derivative:raw<0 || raw>1 || dx<=1e-9 ? 0 : dy/dx};
            }
            x=ex;y=ey;
        }
    }
    if(legacy==='Linear') return {value:t,derivative:1};
    if(legacy==='OutQuint') return {value:1-Math.pow(1-t,5),derivative:5*Math.pow(1-t,4)};
    if(legacy==='OutBack') {
        const u=t-1,raw=1+2.70158*u*u*u+1.70158*u*u;
        return {value:phase(raw),derivative:raw<0 || raw>1 ? 0 : 8.10474*u*u+3.40316*u};
    }
    return {value:1-Math.pow(1-t,3),derivative:3*Math.pow(1-t,2)};
}
function easingAt(t,spline,legacy) { return easingSample(t,spline,legacy).value; }

// The configuration is part of a segment's identity. A change to duration or
// curve must retarget even if the endpoint is unchanged. Both scalar and size
// consumers use this contract; an unpresented consumer lands synchronously.
function retarget(previous,target,budget,spline,legacy) {
    const same=distance(previous.to,target)===0;
    const signature=JSON.stringify([budget,spline,legacy]);
    if(budget>0 && same && (!previous.pending || previous.signature===signature)) return previous;
    const time=duration(previous.shown,target,previous.from,previous.to,budget,previous.pending);
    const span=time===0 && previous.pending && budget>0 ? Math.max(1,Math.round(budget*.2)) : time;
    const next=segment(previous,target,span,spline,legacy);
    next.signature=signature;
    return next;
}
function stationary(value) {
    return {from:value,to:value,shown:value,velocity:{width:0,height:0},elapsed:0,time:0,pending:false};
}
function segment(previous,target,time,spline,legacy) {
    if(!(time>0)) return stationary(target);
    const current=previous.shown;
    if(!previous.pending && distance(current,target)===0) return stationary(target);
    const m={};
    for(const key of ['width','height']) {
        const low=Math.min(current[key],target[key],previous.from[key],previous.to[key]);
        const high=Math.max(current[key],target[key],previous.from[key],previous.to[key]);
        m[key]=Math.max(3*(low-current[key]),Math.min(3*(high-current[key]),previous.velocity[key]*time));
    }
    return {from:current,to:target,shown:current,velocity:previous.pending ? {width:m.width/time,height:m.height/time} : {width:0,height:0},elapsed:0,time,pending:true,
        tangent:m,carry:previous.pending,spline:spline.slice(),legacy};
}
function tick(segment,dt) {
    if(!segment.pending) return segment;
    const elapsed=segment.elapsed+Math.max(0,Number.isFinite(dt)?dt:0);
    if(elapsed>=segment.time) return stationary(segment.to);
    if(elapsed===segment.elapsed) return segment;
    const t=elapsed/segment.time, shown={},velocity={};
    let p,dp;
    if(!segment.carry) {
        const sample=easingSample(t,segment.spline,segment.legacy);
        p=sample.value; dp=sample.derivative;
    }
    for(const key of ['width','height']) {
        const a=segment.from[key],b=segment.to[key],m=segment.tangent[key];
        if(segment.carry) {
            shown[key]=cubic(a,a+m/3,b,b,t);
            velocity[key]=(6*t*(1-t)*(b-a)+(1-t)*(1-3*t)*m)/segment.time;
        } else {
            shown[key]=coordinate(a,b,p);
            velocity[key]=(b-a)*dp/segment.time;
        }
    }
    return Object.assign({},segment,{elapsed,shown,velocity});
}

if(typeof module!=="undefined") module.exports={phase,coordinate,distance,duration,easingAt,easingSample,stationary,segment,tick,retarget};
