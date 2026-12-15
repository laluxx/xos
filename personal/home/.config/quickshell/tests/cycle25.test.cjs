const test=require('node:test'),assert=require('node:assert/strict');
const fs=require('node:fs'),path=require('node:path'),vm=require('node:vm');
const read=f=>fs.readFileSync(path.join(__dirname,'..',f),'utf8');
const p=vm.createContext({});vm.runInContext(read('desktop/SpectrumPolicy.js'),p);
const plain=x=>JSON.parse(JSON.stringify(x));
const close=(a,b,tol=1e-7)=>assert.ok(Math.abs(a-b)<=tol,`${a} != ${b}`);
const keys=['top','right','bottom','left'];
const bands=Array.from({length:64},(_,i)=>(i%17)/16);

test('stable sections own each segment exactly once and share endpoints',()=>{
    let count=0;
    for(const w of [120,400,1080,1920,3840])for(const h of [120,400,1080,2160])for(const radius of [8,36,180])for(const detail of [64,192,384]){
        const o=p.normalise({contourDetail:detail,contourRadius:radius,contourStyle:'double'});
        const basis=p.contourBasis(w,h,o),parts=p.contourSections(basis),seen=new Set();
        const mesh=p.contourMesh(basis,w,h,bands,o);
        for(const key of keys){const section=parts[key];assert.ok(section.length>=3);
            for(let i=1;i<section.length;i++){const a=section[i-1],b=section[i];assert.equal(b,(a+1)%basis.length);assert.ok(!seen.has(a));seen.add(a);}
            const part=p.sectionMesh(mesh,section);assert.equal(part.outer.length,section.length);assert.deepEqual(plain(part.outer[0]),plain(mesh.outer[section[0]]));
        }
        assert.equal(seen.size,basis.length);count++;
    }assert.equal(count,180);
});

test('all nonempty edge masks can use the contour, independent of strips',()=>{
    for(let mask=0;mask<16;mask++)for(const composition of ['strips','hybrid','contour']){
        const o=p.normalise(Object.assign({composition},Object.fromEntries(keys.map((e,i)=>[e,!!(mask&(1<<i))]))));
        assert.equal(p.contourAvailable(o,1920,1080),mask!==0&&composition!=='strips');
    }
});

test('analytic tile budget covers every sampled contour and is nonoverlapping',()=>{
    let count=0;
    for(const w of [120,640,1920,3840])for(const h of [100,480,1080,2160])for(const depth of [0,55,240])for(const halo of [2,12,48])for(const factor of [.25,1]){
        const o=p.normalise({contourDetail:64,contourDepth:depth,contourHaloWidth:halo,contourStyle:'double'}),tiles=p.contourTiles(w,h,o,factor);
        const mesh=p.contourMesh(p.contourBasis(w,h,o,factor),w,h,bands,o,factor);
        for(const a of tiles){assert.ok(a.x>=0&&a.y>=0&&a.x+a.width<=w+1e-7&&a.y+a.height<=h+1e-7);}
        for(let i=0;i<tiles.length;i++)for(let j=i+1;j<tiles.length;j++){const a=tiles[i],b=tiles[j];assert.ok(Math.min(a.x+a.width,b.x+b.width)<=Math.max(a.x,b.x)+1e-7||Math.min(a.y+a.height,b.y+b.height)<=Math.max(a.y,b.y)+1e-7);}
        for(const v of mesh.outer.concat(mesh.inner))assert.ok(tiles.some(a=>v.x>=a.x-1e-7&&v.x<=a.x+a.width+1e-7&&v.y>=a.y-1e-7&&v.y<=a.y+a.height+1e-7));
        assert.ok(tiles.reduce((a,b)=>a+b.width*b.height,0)<=w*h+1e-7);count++;
    }assert.equal(count,288);
});

// Numerical oracle of the analytic ray intersection in the GLSL source.
// This compares the mathematical model, not a compiled GPU implementation.
function ray(dx,dy,hx,hy,r){const norm=Math.hypot(dx,dy),vx=Math.abs(dx/norm),vy=Math.abs(dy/norm),cx=hx-r,cy=hy-r;let t=Math.min(hx/Math.max(vx,1e-6),hy/Math.max(vy,1e-6));if(t*vx>cx&&t*vy>cy){const d=vx*cx+vy*cy;t=d+Math.sqrt(Math.max(0,d*d-cx*cx-cy*cy+r*r));}return t;}
test('analytic radial boundary agrees with sampled rounded geometry',()=>{
    let count=0;
    for(const w of [320,1080,1920,3840])for(const h of [180,720,1080,2160])for(const r0 of [8,36,180]){
        const o=p.normalise({contourRadius:r0,contourDetail:192}),m=o.inset+o.contourWidth,hx=w/2-m,hy=h/2-m,r=Math.min(r0,hx,hy);
        for(const v of p.contourBasis(w,h,o)){close(ray(v.dx,v.dy,hx,hy,r),v.r,1e-5);count++;}
    }assert.equal(count,9216);
});

test('new style settings are bounded and old preset schemas import with defaults',()=>{
    const state=p.snapshot({},[]),exported=JSON.parse(p.exportPreset('Legacy',state));
    const extension=['contourBackend','contourInnerReach','contourFillOpacity','contourHaloStrength','contourHaloWidth','contourColorMix','contourFloor'];
    for(const k of extension)delete exported.base[k];
    const restored=p.importPreset(JSON.stringify(exported));assert.ok(restored);assert.equal(restored.base.contourBackend,'shape');
    for(const k of extension){const bad=JSON.parse(p.exportPreset('Bad',state));bad.base[k]='invalid';assert.equal(p.importPreset(JSON.stringify(bad)),null);}
    const flat=p.normalise({contourStyle:'double',contourFloor:30,contourInnerReach:100});const mesh=p.contourMesh(p.contourBasis(1920,1080,flat),1920,1080,p.zero(),flat);assert.deepEqual(plain(mesh.outer),plain(mesh.inner));
});

test('new action bank changes only its own field and clamps endpoints',()=>{
    const cases={'contour-style':'contourStyle','contour-halo':'contourHaloStrength','contour-fill':'contourFillOpacity','contour-depth-up':'contourDepth','contour-depth-down':'contourDepth','contour-width-up':'contourWidth','contour-width-down':'contourWidth','contour-phase':'contourPhase','contour-mapping':'contourMapping','contour-rate':'contourRate'};
    const original=p.normalise({contourDepth:235,contourWidth:12});
    for(const [action,key] of Object.entries(cases)){const result=p.visualizerAction(original,action);assert.ok(result);for(const k of Object.keys(original))if(k!==key)assert.equal(result[k],original[k]);}
    assert.equal(p.visualizerAction(original,'contour-depth-up').contourDepth,240);
    assert.equal(p.visualizerAction(original,'contour-width-up').contourWidth,12);
});

test('shader ABI matches QML uniforms and opt-in loader retains fallback',()=>{
    const shader=read('desktop/contour.frag'),qml=read('desktop/ContourShader.qml'),host=read('desktop/SpectrumContour.qml');
    const block=shader.match(/uniform buf\s*\{([\s\S]*?)\};/)[1];
    for(const name of [...block.matchAll(/\b(?:float|vec2|vec4|mat4)\s+(\w+)\s*;/g)].map(m=>m[1]).filter(n=>!n.startsWith('qt_')))assert.match(qml,new RegExp('property \\w+ '+name+'\\b'));
    assert.match(shader,/fwidth\(d\)/);assert.match(shader,/tileOrigin\+qt_TexCoord0\*tileSize/);
    assert.match(host,/active: root.shaderFileReady/);assert.match(host,/MotionScalar \{ id: innerMotion/);assert.match(host,/root.drawShape/);assert.match(host,/GraphicsInfo.Software/);
    assert.equal(p.visualizerAction(p.normalise({contourBackend:'shader'}),'contour-shape').contourBackend,'shape');
});
