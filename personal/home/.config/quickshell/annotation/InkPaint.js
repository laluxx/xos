// Canvas rendering is separated from input and history. Each brush is one
// nonzero-filled path, so transparent highlighter segments never stack alpha.
function disk(ctx,p) {ctx.moveTo(p.x+p.r,p.y);ctx.arc(p.x,p.y,p.r,0,Math.PI*2,false);ctx.closePath();}
function overlaps(a,b) { return !b||a.x<=b.x+b.w&&a.x+a.w>=b.x&&a.y<=b.y+b.h&&a.y+a.h>=b.y; }
function brush(ctx,points,chunks,region) {
    ctx.beginPath();
    for(const chunk of chunks||[{start:0,end:points.length,box:null}]) {
        if(chunk.box&&!overlaps(chunk.box,region))continue;
        for(let i=chunk.start;i<chunk.end;i++) {
        const b=points[i];disk(ctx,b);
        if(i===chunk.start)continue;
        const a=points[i-1],dx=b.x-a.x,dy=b.y-a.y,len=Math.hypot(dx,dy);if(!len)continue;
        const nx=-dy/len,ny=dx/len;
        ctx.moveTo(a.x+nx*a.r,a.y+ny*a.r);ctx.lineTo(a.x-nx*a.r,a.y-ny*a.r);
        ctx.lineTo(b.x-nx*b.r,b.y-ny*b.r);ctx.lineTo(b.x+nx*b.r,b.y+ny*b.r);ctx.closePath();
    }
    }
    ctx.fill();
}
function draw(ctx,o,font,region) {
    if(!o||!o.points.length)return;
    const a=o.points[0],b=o.points[o.points.length-1],s=o.style;
    ctx.save();ctx.strokeStyle=s.color;ctx.fillStyle=s.color;ctx.lineWidth=s.width;ctx.lineCap='round';ctx.lineJoin='round';ctx.globalAlpha=s.opacity*(o.tool==='marker'?(s.markerAlpha ?? .34):1);
    switch(o.tool) {
    case 'pen':case 'marker':brush(ctx,o.points,o.chunks,region);break;
    case 'text':ctx.font=`${s.fontSize}px "${font}"`;ctx.textBaseline='top';o.text.split('\n').forEach((line,i)=>ctx.fillText(line,a.x,a.y+i*s.fontSize*1.25));break;
    case 'rectangle': {
        const x=Math.min(a.x,b.x),y=Math.min(a.y,b.y),w=Math.abs(b.x-a.x),h=Math.abs(b.y-a.y);
        if(s.shapeFill>0){ctx.globalAlpha=s.opacity*s.shapeFill;ctx.fillRect(x,y,w,h);ctx.globalAlpha=s.opacity;}
        ctx.strokeRect(x,y,w,h);break;}
    case 'ellipse':{
        const x=Math.min(a.x,b.x),y=Math.min(a.y,b.y),w=Math.abs(b.x-a.x),h=Math.abs(b.y-a.y);
        if(w>0&&h>0){ctx.beginPath();ctx.ellipse(x,y,w,h);if(s.shapeFill>0){ctx.globalAlpha=s.opacity*s.shapeFill;ctx.fill();ctx.globalAlpha=s.opacity;}ctx.stroke();}break;}
    case 'line':case 'arrow':{
        ctx.beginPath();ctx.moveTo(a.x,a.y);ctx.lineTo(b.x,b.y);
        if(o.tool==='arrow'){const angle=Math.atan2(b.y-a.y,b.x-a.x),len=Math.min(Math.hypot(b.x-a.x,b.y-a.y)*0.5,Math.max(12,s.width*3.5));for(const sign of [-1,1]){ctx.moveTo(b.x,b.y);ctx.lineTo(b.x-len*Math.cos(angle+sign*Math.PI/6),b.y-len*Math.sin(angle+sign*Math.PI/6));}}ctx.stroke();break;}
    }
    ctx.restore();
}
