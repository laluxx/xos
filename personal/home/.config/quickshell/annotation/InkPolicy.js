// Pure, bounded scene and brush policy. No timers, IO, or QML objects.
const limits = Object.freeze({objects:256, points:4096, totalPoints:65536, history:64, text:512});
const chunkSize = 32;
const tools = Object.freeze(['pen','marker','line','arrow','rectangle','ellipse','text','eraser','select']);
function clamp(x,a,b) { return Math.max(a,Math.min(b,x)); }
function finite(x,fallback) { return typeof x === 'number' && Number.isFinite(x) ? x : fallback; }
function settings(v) {
    v=v||{};
    return {color:/^#[0-9a-f]{6}$/i.test(v.color||'')?v.color:'#ff637d', width:clamp(finite(v.width,5),1,40),
        opacity:clamp(finite(v.opacity,1),0.1,1), smoothing:clamp(finite(v.smoothing,0.45),0,0.85),
        thinning:clamp(finite(v.thinning,0.55),0,0.85), fontSize:clamp(finite(v.fontSize,32),12,96)};
}
function point(x,y,t,r) { return {x:finite(x,0),y:finite(y,0),t:finite(t,0),r:finite(r,1)}; }
function pointBox(p) { const r=p.r+2;return {x:p.x-r,y:p.y-r,w:2*r,h:2*r}; }
function extendChunks(chunks,points) {
    const end=points.length,index=end-1,last=chunks[chunks.length-1];
    if(!last)chunks.push({start:0,end,box:pointBox(points[index])});
    else if(last.end-last.start>=chunkSize)chunks.push({start:index-1,end,box:union(pointBox(points[index-1]),pointBox(points[index]))});
    else {last.end=end;last.box=union(last.box,pointBox(points[index]));}
}
function buildChunks(points) { const chunks=[];for(let i=0;i<points.length;i++){const last=chunks[chunks.length-1];if(!last)chunks.push({start:0,end:1,box:pointBox(points[i])});else if(last.end-last.start>=chunkSize)chunks.push({start:i-1,end:i+1,box:union(pointBox(points[i-1]),pointBox(points[i]))});else{last.end=i+1;last.box=union(last.box,pointBox(points[i]));}}return chunks; }
function distance(a,b) { return Math.hypot(a.x-b.x,a.y-b.y); }
function begin(tool,x,y,t,options) {
    const s=settings(options), r=tool==='marker'?s.width*1.5:s.width/2;
    const first=point(x,y,t,r);
    return {tool:tools.includes(tool)?tool:'pen',style:s,points:[first],raw:first,speed:0,text:'',chunks:[{start:0,end:1,box:pointBox(first)}]};
}
// Filter time rather than event count: comparable response at different pointer rates.
// Append at most one point per event. No historic outline regeneration here.
function append(stroke,x,y,t,last) {
    const p=stroke.points[stroke.points.length-1],raw=stroke.raw;
    const q=point(x,y,Math.max(raw.t,finite(t,raw.t)),p.r);
    if (!['pen','marker'].includes(stroke.tool)) {
        stroke.points[1]=q; stroke.raw=q; return true;
    }
    if(stroke.points.length>=limits.points) return false;
    const dt=clamp(q.t-raw.t,1,80),s=stroke.style;
    const speed=distance(q,raw)/dt;
    stroke.speed+=(speed-stroke.speed)*(1-Math.exp(-dt/24));
    stroke.raw=q;
    const k=last?1:1-Math.exp(-dt/(2+24*s.smoothing));
    const r=stroke.tool==='marker'?s.width*1.5:s.width/2*(1-s.thinning*(1-Math.exp(-stroke.speed/1.2)));
    const next=point(p.x+(q.x-p.x)*k,p.y+(q.y-p.y)*k,q.t,p.r+(r-p.r)*(last?1:1-Math.exp(-dt/20)));
    if(distance(p,next)<0.45) return false;
    stroke.points.push(next);extendChunks(stroke.chunks,stroke.points);return true;
}
function bounds(o) {
    let x=Infinity,y=Infinity,X=-Infinity,Y=-Infinity;
    for(const p of o.points) { x=Math.min(x,p.x); y=Math.min(y,p.y); X=Math.max(X,p.x); Y=Math.max(Y,p.y); }
    const pad=Math.max(o.tool==='arrow'?14:4,o.style.width*4);
    if(o.tool==='text') { const lines=o.text.split('\n'); X=x+Math.max(...lines.map(l=>l.length),1)*o.style.fontSize*1.2; Y=y+lines.length*o.style.fontSize*1.35; }
    return {x:x-pad,y:y-pad,w:X-x+pad*2,h:Y-y+pad*2};
}
function union(a,b) { if(!a)return b;if(!b)return a;const x=Math.min(a.x,b.x),y=Math.min(a.y,b.y);return {x,y,w:Math.max(a.x+a.w,b.x+b.w)-x,h:Math.max(a.y+a.h,b.y+b.h)-y}; }
function overlaps(a,b) { return a.x<=b.x+b.w&&a.x+a.w>=b.x&&a.y<=b.y+b.h&&a.y+a.h>=b.y; }
function segmentDistance(p,a,b) { const dx=b.x-a.x,dy=b.y-a.y,d=dx*dx+dy*dy;const t=d?clamp(((p.x-a.x)*dx+(p.y-a.y)*dy)/d,0,1):0;return Math.hypot(p.x-a.x-t*dx,p.y-a.y-t*dy); }
function arrowEnds(a,b,width) {const ang=Math.atan2(b.y-a.y,b.x-a.x),len=Math.min(distance(a,b)*0.5,Math.max(12,width*3.5));return [-1,1].map(sign=>({x:b.x-len*Math.cos(ang+sign*Math.PI/6),y:b.y-len*Math.sin(ang+sign*Math.PI/6)}));}
function hit(o,p,tolerance) {
    const a=o.points[0], b=o.points[o.points.length-1],r=Math.max(6,o.style.width*1.5)+tolerance;
    if(!overlaps(o.box||bounds(o),{x:p.x-r,y:p.y-r,w:2*r,h:2*r}))return false;
    if(o.tool==='text')return true;
    if(o.tool==='rectangle') {const c={x:b.x,y:a.y},d={x:a.x,y:b.y};return Math.min(segmentDistance(p,a,c),segmentDistance(p,c,b),segmentDistance(p,b,d),segmentDistance(p,d,a))<=r;}
    if(o.tool==='ellipse') {const rx=Math.abs(b.x-a.x)/2,ry=Math.abs(b.y-a.y)/2; if(rx<1||ry<1)return segmentDistance(p,a,b)<=r;return Math.abs(Math.hypot((p.x-(a.x+b.x)/2)/rx,(p.y-(a.y+b.y)/2)/ry)-1)*Math.min(rx,ry)<=r;}
    if(o.points.length===1)return distance(p,a)<=r;
    if(o.tool==='arrow'&&arrowEnds(a,b,o.style.width).some(q=>segmentDistance(p,b,q)<=r))return true;
    const area={x:p.x-r,y:p.y-r,w:2*r,h:2*r};
    for(const c of o.chunks||[{start:0,end:o.points.length,box:null}]) {
        if(c.box&&!overlaps(c.box,area))continue;
        for(let i=c.start+1;i<c.end;i++)if(segmentDistance(p,o.points[i-1],o.points[i])<=r)return true;
    }
    return false;
}
function pick(objects,p,tolerance) { for(let i=objects.length-1;i>=0;i--)if(hit(objects[i],p,tolerance))return i;return -1; }
function seal(o) { const result={tool:o.tool,style:o.style,points:o.points,text:o.text||''};result.box=bounds(result);if(['pen','marker'].includes(result.tool))result.chunks=o.chunks||buildChunks(result.points);return result; }
function shiftedBox(box,dx,dy) { return {x:box.x+dx,y:box.y+dy,w:box.w,h:box.h}; }
function translated(o,dx,dy) { return seal({tool:o.tool,style:o.style,text:o.text,points:o.points.map(p=>point(p.x+dx,p.y+dy,p.t,p.r))}); }
function document() { return {objects:[],undo:[],redo:[],points:0}; }
function count(objects) { return objects.reduce((n,o)=>n+o.points.length,0); }
// Immutable committed objects; history holds references, not deep copies.
// Bound total retained points including removed strokes and redo snapshots.
function trim(doc) {
    while(doc.undo.length>limits.history)doc.undo.shift();
    const refs=new Map();let cost=0;
    for(const arr of [doc.objects,...doc.undo,...doc.redo])for(const o of arr){if(!refs.has(o))cost+=o.points.length;refs.set(o,(refs.get(o)||0)+1);}
    while(cost>limits.totalPoints&&(doc.undo.length||doc.redo.length)) {
        const old=doc.undo.length?doc.undo.shift():doc.redo.shift();
        for(const o of old){const n=refs.get(o)-1;if(n===0){refs.delete(o);cost-=o.points.length;}else refs.set(o,n);}
    }
}
function commit(doc,objects) {
    if(objects.length>limits.objects||count(objects)>limits.totalPoints)return false;
    if(objects.length===doc.objects.length&&objects.every((o,i)=>o===doc.objects[i]))return false;
    doc.undo.push(doc.objects);doc.objects=objects;doc.redo=[];doc.points=count(objects);trim(doc);return true;
}
function undo(doc) {if(!doc.undo.length)return false;doc.redo.push(doc.objects);doc.objects=doc.undo.pop();doc.points=count(doc.objects);return true;}
function redo(doc) {if(!doc.redo.length)return false;doc.undo.push(doc.objects);doc.objects=doc.redo.pop();doc.points=count(doc.objects);return true;}
function constrained(a,x,y,tool) {const dx=x-a.x,dy=y-a.y;if(tool==='rectangle'||tool==='ellipse'){const n=Math.max(Math.abs(dx),Math.abs(dy));return {x:a.x+Math.sign(dx||1)*n,y:a.y+Math.sign(dy||1)*n};}const d=Math.hypot(dx,dy),ang=Math.round(Math.atan2(dy,dx)/(Math.PI/4))*Math.PI/4;return {x:a.x+d*Math.cos(ang),y:a.y+d*Math.sin(ang)};}
