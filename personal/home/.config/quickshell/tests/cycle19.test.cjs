const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const read = f => fs.readFileSync(path.join(__dirname,'..',f),'utf8');
const p = vm.createContext({});
vm.runInContext(read('desktop/SpectrumPolicy.js'),p);
const plain = x => JSON.parse(JSON.stringify(x));
const close = (a,b) => assert.ok(Math.abs(a-b)<1e-8,`${a} != ${b}`);
const frame = (v,h) => p.frame(Array(64).fill(v),Array(64).fill(h),true);

test('effect defaults preserve the existing rendering path and sanitize profile data',()=>{
    const o=p.normalise({glowStrength:150,glowRadius:-2,glowColor:'red',glowQuality:75,
        trailStrength:NaN,reflectionDepth:100,ribbonScale:-10,ribbonColor:null});
    assert.equal(o.glowStrength,100);assert.equal(o.glowRadius,4);assert.equal(o.glowColor,'primary');
    assert.equal(o.glowQuality,100);assert.equal(o.trailStrength,0);assert.equal(o.reflectionDepth,45);
    assert.equal(o.ribbonScale,10);assert.equal(o.ribbonColor,'secondary');
    const d=p.normalise();for(const k of ['glowStrength','trailStrength','reflectionStrength','ribbonStrength'])assert.equal(d[k],0);
    assert.equal(p.effectRecipeName(d),'clean');
});
test('reflection shares the baseline and stays inside each original strip',()=>{
    let cases=0;
    for(const edge of ['top','bottom','left','right'])for(const w of [0,1,2,5,24,100,320,1920,3840])for(const h of [0,1,2,5,24,100,320,1080,2160])for(const strength of [0,1,100])for(const depth of [10,25,45]){
        const r=p.effectPlan(edge,w,h,{reflectionStrength:strength,reflectionDepth:depth});
        const a=r.main,b=r.mirror;
        for(const x of [a,b]){assert.ok(x.x>=0&&x.y>=0&&x.width>=0&&x.height>=0);assert.ok(x.x+x.width<=w+1e-8&&x.y+x.height<=h+1e-8);}
        close(a.width*a.height+b.width*b.height,w*h);
        if(r.horizontal){close(a.height+b.height,h);if(edge==='top')close(a.y,b.y+b.height);else close(b.y,a.y+a.height);}
        else{close(a.width+b.width,w);if(edge==='left')close(a.x,b.x+b.width);else close(b.x,a.x+a.width);}
        assert.equal(r.reflect,strength>0&&(r.horizontal?h:w)>=2);
        cases++;
    }
    assert.equal(cases,2916);
});
test('all optional passes are independent and zero opacity takes no extra pass',()=>{
    for(let mask=0;mask<16;mask++){
        const r=p.effectPlan('bottom',1920,100,{glowStrength:mask&1?50:0,trailStrength:mask&2?50:0,reflectionStrength:mask&4?50:0,ribbonStrength:mask&8?50:0});
        assert.equal(r.glow,!!(mask&1));assert.equal(r.trail,!!(mask&2));assert.equal(r.reflect,!!(mask&4));assert.equal(r.ribbon,!!(mask&8));
        if(!r.reflect)assert.deepEqual(plain(r.main),{x:0,y:0,width:1920,height:100});
    }
});
test('ribbon reach remains linear in the requested fraction after the shader power curve',()=>{
    for(const curve of [20,55,100,150,200])for(const reach of [10,25,50,75,100])for(const v of [0,.001,.1,.5,1]){
        const scaled=p.scaledBands([v],reach,curve)[0];
        close(Math.pow(scaled,curve/100),Math.pow(v,curve/100)*reach/100);
    }
    assert.deepEqual(plain(p.scaledBands([NaN,Infinity,-1,2],100,55)),[0,0,0,1]);
});
test('afterimage tracking is independent of markers and decays to zero',()=>{
    const o=p.normalise({trailStrength:50,peaks:false,attack:0,release:0,peakDecay:1000});
    assert.equal(p.tracksPeaks(o),true);assert.equal(p.tracksPeaks(p.normalise()),false);
    const z=p.zero(),raw=Array(64).fill(1);let r=p.response(raw,z,z,o,33);
    r=p.response(z,r.bands,r.peaks,o,33);assert.ok(r.peaks[0]>0&&r.audible);assert.equal(r.bands[0],0);
    for(let i=0;i<40;i++)r=p.response(z,r.bands,r.peaks,o,33);
    assert.equal(r.audible,false);assert.ok(r.peaks.every(v=>v===0));
});
test('afterimage-only peak data survives presentation interpolation',()=>{
    const o=p.normalise({trailStrength:50,peaks:false,blendTime:40});
    let s=p.retarget(p.settled(frame(.1,.6)),frame(.2,.8),o);
    s=p.advance(s,20,o);close(s.shown.bands[0],.15);close(s.shown.peaks[0],.7);
    s=p.advance(s,20,o);assert.equal(s.pending,false);close(s.shown.peaks[0],.8);
});
test('recipes change only effect preferences and remain idempotent',()=>{
    const initial=p.normalise({depth:225,top:false,scope:'focused',gain:200,style:'dots',palette:'warm',peakDecay:2500});
    const keys=vm.runInContext('effectKeys',p);
    for(const name of ['clean','halo','echo','glass','ribbon']){
        const r=p.applyEffectRecipe(initial,name);
        for(const k of Object.keys(initial))if(!keys.includes(k))assert.equal(r[k],initial[k],k);
        assert.equal(p.effectRecipeName(r),name);assert.deepEqual(plain(p.applyEffectRecipe(r,name)),plain(r));
    }
    assert.deepEqual(plain(p.applyEffectRecipe(initial,'__proto__')),plain(initial));
    assert.equal(p.effectRecipeName({...initial,glowRadius:63}),'');
});
test('renderer keeps capture ownership on the perimeter surface and allocates optional effects lazily',()=>{
    const q=read('desktop/PerimeterSpectrum.qml'),c=read('services/CavaService.qml');
    assert.equal((q.match(/CavaService.registerPerimeter\(/g)||[]).length,1);
    assert.match(q,/listening: false/);assert.match(q,/active: strip.plan.trail/);assert.match(q,/active: strip.plan.ribbon/);assert.match(q,/active: strip.plan.reflect/);
    assert.match(q,/layer.enabled: strip.plan.glow && strip.visible && root.visible && root.opacity > 0/);
    assert.match(q,/xScale: strip.plan.horizontal \? 1 : -1/);assert.match(q,/yScale: strip.plan.horizontal \? -1 : 1/);
    assert.match(c,/Spectrum.tracksPeaks\(root.perimeterOptions\)/);
    assert.match(read('desktop/SpectrumBars.qml'),/root.inputBands !== null \? root.inputBands/);
});
