const test = require('node:test'), assert = require('node:assert/strict');
const fs = require('node:fs'), path = require('node:path'), vm = require('node:vm');
const read = f => fs.readFileSync(path.join(__dirname, '..', f), 'utf8');
const p = vm.createContext({}), d = vm.createContext({});
vm.runInContext(read('desktop/SpectrumPolicy.js'), p);
vm.runInContext(read('desktop/SpectrumDiagnostics.js'), d);
const plain = x => JSON.parse(JSON.stringify(x));
const report = (options={}, rendering=true, dpr=1) => d.resources(p.studioBoxes(1920,1080,options,[],'DP-1'),rendering,dpr,p.effectPlan);
test('one report represents four edges, without allocating effect resources in silence', () => {
    const o={glowStrength:60,trailStrength:30,ribbonStrength:40,reflectionStrength:50};
    const live=report(o), idle=report(o,false);
    assert.equal(live.strips,4); assert.equal(live.shaderPasses,16); assert.equal(live.glowLayers,4);
    assert.equal(idle.strips,4); assert.equal(idle.shaderPasses,0); assert.equal(idle.glowSourcePixels,0);
});
test('texture area estimate distinguishes automatic DPR and explicit texture size', () => {
    const a=report({glowStrength:50},true,1), b=report({glowStrength:50},true,2);
    assert.equal(b.glowSourcePixels,4*a.glowSourcePixels);
    const c=report({glowStrength:50,glowQuality:50},true,2);
    assert.equal(c.glowSourcePixels,a.glowSourcePixels/4);
});
test('resource estimates match pass plans over all edge/effect masks', () => {
    let cases=0;
    for(let mask=0;mask<16;mask++)for(let effects=0;effects<16;effects++)for(const quality of [25,50,100]){
        const o={top:!!(mask&1),bottom:!!(mask&2),left:!!(mask&4),right:!!(mask&8),glowStrength:effects&1?50:0,trailStrength:effects&2?50:0,ribbonStrength:effects&4?50:0,reflectionStrength:effects&8?50:0,glowQuality:quality};
        const r=report(o);assert.equal(r.shaderPasses,r.strips*(1+Number(!!(effects&2))+Number(!!(effects&4))+Number(!!(effects&8))));
        assert.equal(r.glowLayers,effects&1?r.strips:0);assert.ok(r.glowSourcePixels>=0);cases++;
    }assert.equal(cases,768);
});
test('surface tokens cannot overwrite each other or resurrect removed registrations', () => {
    const s=d.create(), a=d.register(s,report()), b=d.register(s,report({left:false}));
    assert.notEqual(a,b); assert.equal(d.summary(s,0).resources.strips,7);
    d.update(s,a,report({},false));assert.equal(d.summary(s,0).resources.shaderPasses,3);
    d.remove(s,a);d.remove(s,a);d.update(s,a,report());assert.equal(d.summary(s,0).resources.surfaces,1);
    d.remove(s,b);assert.equal(d.summary(s,0).resources.strips,0);
});
test('clock diagnostics maintain a fixed-size histogram and distinguish overflow', () => {
    const s=d.create();for(let i=0;i<95;i++)d.observeClock(s,6.94);for(let i=0;i<5;i++)d.observeClock(s,33);
    for(const bad of [0,-1,NaN,Infinity])d.observeClock(s,bad);
    let r=d.summary(s,0);assert.equal(r.clock.samples,100);assert.equal(r.clock.p95UpperMs,8);assert.equal(r.counters.invalidIntervals,4);
    for(let i=0;i<20;i++)d.observeClock(s,300);r=d.summary(s,0);assert.equal(r.clock.p95UpperMs,null);assert.equal(r.clock.maxMs,300);assert.equal(r.clock.histogram.length,10);
});
test('status snapshot is detached, excludes private data and handles wall clock rollback', () => {
    const s=d.create();s.lastSource=100;d.count(s,'sourceFrames');d.register(s,report());const a=d.summary(s,90);
    assert.equal(a.sourceAgeMs,0);a.counters.sourceFrames=999;a.clock.histogram[0]=999;a.resources.surfaces=999;
    const b=d.summary(s,120);assert.equal(b.counters.sourceFrames,1);assert.equal(b.clock.histogram[0],0);assert.equal(b.resources.surfaces,1);assert.equal(b.sourceAgeMs,20);
    assert.equal(d.summary(d.create(),0).sourceAgeMs,null);assert.ok(!JSON.stringify(b).includes('DP-1'));
});
test('oversized and malformed input is rejected before tokenization', () => {
    assert.equal(p.parseFrame('9'.repeat(3000)),null);assert.equal(p.parseFrame(Array(64).fill('1e3').join(';')),null);
    assert.equal(p.parseFrame(Array(64).fill('100').join(';')+';').length,64);
});
test('native wiring keeps capture active in silence and tears down optional passes only after fade', () => {
    const q=read('desktop/PerimeterSpectrum.qml'), c=read('services/CavaService.qml');
    assert.match(q,/hearing: root.listening && root.visible && !root.sample && root.strips.length > 0/);
    assert.match(q,/rendering: root.visible && root.opacity > 0/);
    for(const name of ['trail','ribbon','reflect'])assert.ok(q.includes('active: strip.plan.'+name+' && root.rendering'));
    assert.match(q,/Component.onDestruction: if \(root.subscription\) CavaService.unregisterPerimeter/);
    assert.match(c,/if \(!root.active\) \{\s*Diagnostics.count\(root.diagnostics, "inactiveFrames"\)/);
    assert.match(c,/Diagnostics.observeClock/);assert.match(read('Commands.qml'),/diagnostics: CavaService.statusSnapshot\(\)/);
});
