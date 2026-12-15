const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const read = name => fs.readFileSync(path.join(__dirname,'..',name),'utf8');
const p = vm.createContext({});
vm.runInContext(read('desktop/SpectrumPolicy.js'),p);
const options = overrides => p.normalise({interpolation:"linear",...overrides});
const make = (level, peak = level, peaks = true) => p.frame(Array(64).fill(level),Array(64).fill(peak),peaks);
const close = (a,b) => assert.ok(Math.abs(a-b)<1e-9,`${a} != ${b}`);

test('presentation defaults preserve old shader values and reject invalid profile values',()=>{
    const o=options({renderRate:'999',interpolation:'elastic',blendTime:500,amplitudeCurve:-1,baseInk:NaN,tipInk:150});
    assert.equal(o.renderRate,'display');assert.equal(o.interpolation,'inertial');assert.equal(o.blendTime,80);
    assert.equal(o.amplitudeCurve,20);assert.equal(o.baseInk,95);assert.equal(o.tipInk,100);
    const d=options();assert.equal(d.blendTime,32);assert.equal(d.amplitudeCurve,55);assert.equal(d.baseInk,95);assert.equal(d.tipInk,25);
    assert.equal(vm.runInContext('Object.keys(defaults).length',p),77);
});
test('linear interpolation is bounded and settles to the exact target',()=>{
    const o=options({blendTime:40,peaks:true}), start=make(.1,.3), target=make(.9,1);
    let s=p.retarget(p.settled(start),target,o);
    assert.equal(s.shown,start);assert.equal(s.pending,true);
    s=p.advance(s,10,o);close(s.shown.bands[0],.3);close(s.shown.peaks[0],.475);
    s=p.advance(s,30,o);assert.equal(s.shown,target);assert.equal(s.pending,false);
    assert.equal(p.advance(s,1000,o),s);
});
test('retargeting starts from the actual published frame, not the previous target',()=>{
    const o=options({blendTime:40,peaks:true}), target=make(1);
    let s=p.retarget(p.settled(make(0)),target,o);
    s=p.advance(s,10,o);const shown=s.shown;close(shown.bands[0],.25);
    const next=make(.1,.2);s=p.retarget(s,next,o);assert.equal(s.from,shown);assert.equal(s.shown,shown);
    s=p.advance(s,20,o);close(s.shown.bands[0],.175);s=p.advance(s,20,o);assert.equal(s.shown,next);
});
test('unchanged target does not restart in-flight transition',()=>{
    const o=options({blendTime:40});let s=p.retarget(p.settled(),make(.8),o);
    s=p.advance(s,10,o);assert.equal(p.retarget(s,make(.8),o),s);
    const returned=p.retarget(s,s.shown,o);assert.equal(returned.pending,false);assert.equal(returned.shown.bands[0],s.shown.bands[0]);
});
test('source mode, direct mode, zero blend and reduced motion publish immediately',()=>{
    for(const [o,motion] of [[{renderRate:'source'},true],[{interpolation:'direct'},true],[{blendTime:0},true],[{},false]]){
        const target=make(.5), s=p.retarget(p.settled(),target,options(o),motion);
        assert.equal(s.shown,target);assert.equal(s.pending,false);
    }
    const o=options(),s=p.retarget(p.settled(),make(.5),o);
    assert.equal(p.advance(s,1,o,false).shown,s.target);
});
test('smooth interpolation has eased endpoints and no overshoot',()=>{
    const o=options({blendTime:40,interpolation:'smooth'}), start=p.settled(make(0)),target=make(1);
    let s=p.retarget(start,target,o);s=p.advance(s,10,o);close(s.shown.bands[0],.15625);
    s=p.advance(s,20,o);close(s.shown.bands[0],.84375);
    s=p.advance(s,10,o);assert.equal(s.shown,target);
});
test('capped updates retain fractional scheduling credit and preserve published identity on skipped ticks',()=>{
    const o=options({renderRate:'60',blendTime:80});let s=p.retarget(p.settled(),make(1),o);
    const start=s.shown;
    s=p.advance(s,10,o);assert.equal(s.shown,start);
    s=p.advance(s,10,o);close(s.shown.bands[0],.25);close(s.credit,20-1000/60);
    const published=s.shown;s=p.advance(s,10,o);assert.equal(s.shown,published);
    s=p.advance(s,10,o);close(s.shown.bands[0],.5);
    s=p.advance(s,1000,o);assert.equal(s.pending,false);assert.equal(s.shown.bands[0],1);
});
test('fractional credit survives continuous retargeting without exceeding configured average publication rate',()=>{
    for(const refresh of [60,75,90,120,144,165,240])for(const rate of ['60','90','120']){
        const o=options({renderRate:rate,blendTime:80,peaks:true});let s=p.settled(),updates=0;
        const dt=1000/refresh;
        for(let i=0;i<refresh*5;i++){
            if(i%2===0)s=p.retarget(s,make((i%50)/50),o);
            const old=s.shown;s=p.advance(s,dt,o);if(old!==s.shown)updates++;
        }
        assert.ok(updates<=Math.min(refresh,Number(rate))*5+1,`${refresh}/${rate}: ${updates}`);
    }
});
test('peak interpolation never drops below bands; disabled peaks do not invalidate hidden data',()=>{
    const o=options({peaks:true,blendTime:80});let s=p.retarget(p.settled(make(.9,1)),make(.1,.2),o);
    for(let i=0;i<80;i++){s=p.advance(s,1,o);assert.ok(s.shown.peaks.every((v,j)=>v>=s.shown.bands[j]&&v<=1));}
    const a=p.frame(Array(64).fill(.3),Array(64).fill(.9),false), b=p.frame(Array(64).fill(.3),Array(64).fill(.8),false);
    assert.ok(p.sameFrame(a,b));assert.equal(a.peaks,a.bands);
});
test('jitter, missed frames, rapid reversals and silence always produce bounded samples and terminate',()=>{
    let count=0;
    for(const rate of ['source','60','90','120','display'])for(const interpolation of ['linear','smooth','direct'])for(const blendTime of [0,2,16,32,80]){
        const o=options({renderRate:rate,interpolation,blendTime,peaks:true});let s=p.settled();
        for(let i=0;i<110;i++){
            if(i%3===0)s=p.retarget(s,make((i%19)/19,1),o);
            s=p.advance(s,[0,1,5,8,16,33,100,NaN,-10][i%9],o);
            assert.ok(s.shown.bands.every(v=>Number.isFinite(v)&&v>=0&&v<=1));
            assert.ok(s.shown.peaks.every((v,j)=>v>=s.shown.bands[j]&&v<=1));count++;
        }
        s=p.retarget(s,make(0),o);s=p.advance(s,250,o);assert.equal(s.pending,false);assert.equal(s.shown.audible,false);
    }
    assert.equal(count,8250);
});
test('native integration has one animation clock, separate published state and unchanged capture shader',()=>{
    const c=read('services/CavaService.qml'),r=read('desktop/SpectrumBars.qml'),q=read('desktop/PerimeterSpectrum.qml');
    assert.equal((c.match(/: FrameAnimation\s*\{/g)||[]).length,1);
    assert.match(c,/running: root.active && root.perimeterWatchers > 0 && root.presentation.pending/);
    assert.match(c,/frameTime \* 1000/);assert.match(c,/if \(!Spectrum.sameFrame\(root.publishedFrame, next.shown\)\)/);
    assert.match(c,/root.commitPresentation\(Spectrum.settled\(\)\)/);
    assert.match(r,/CavaService.displayBands/);assert.match(r,/revision: 3/);
    assert.match(q,/curve: config.amplitudeCurve \/ 100/);
    assert.match(q,/tip: config.tipInk \/ 100/);assert.match(read('scripts/cava.conf'),/framerate = 30/);
    const cmd=read('Commands.qml');assert.match(cmd,/target: "visualizer"/);assert.match(cmd,/clockRunning: CavaService.presenter.running/);
});
