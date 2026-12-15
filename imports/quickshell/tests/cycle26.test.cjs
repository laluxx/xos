const test=require('node:test'),assert=require('node:assert/strict'),fs=require('node:fs'),path=require('node:path'),vm=require('node:vm');
const read=f=>fs.readFileSync(path.join(__dirname,'..',f),'utf8');
function load(f){const p=vm.createContext({});vm.runInContext(read(f),p);return p}
const p=load('desktop/SpectrumPolicy.js'),d=load('desktop/AudioDynamics.js');
const plain=x=>JSON.parse(JSON.stringify(x)), constant=x=>Array(64).fill(x);
const close=(a,b,t=1e-8)=>assert.ok(Math.abs(a-b)<=t,`${a} != ${b}`);
function advance(s,raw,o,n=1,dt=33.333,source=true){let r;for(let i=0;i<n;i++){r=d.advance(s,raw,o,dt,source);s=r.state}return r}
test('disabled dynamics preserves exact signal and state without per-band allocations',()=>{
    const raw=Array.from({length:64},(_,i)=>i/63),state=d.create(),r=d.advance(state,raw,p.normalise({}),33);
    assert.equal(r.bands,raw);assert.equal(r.state,state);assert.equal(r.onset,false);
});
test('gain is bounded, returns to unity during silence, and does not amplify noise below gate',()=>{
    const o=p.normalise({audioAdaptive:true,audioTarget:45,audioMaxGain:180,gate:3});
    let r=advance(d.create(),constant(.12),o,400);close(r.state.gain,1.8,.002);assert.ok(r.bands[0]>.12);
    r=advance(r.state,constant(.9),o,400);assert.ok(r.state.gain<1);assert.ok(r.bands[0]<.9);
    r=advance(r.state,constant(.02),o,400);close(r.state.gain,1,.002);assert.ok(r.bands.every(x=>x===0));
});
test('adaptive gain has approximately time-based settling',()=>{
    const o=p.normalise({audioAdaptive:true});
    const a=advance(d.create(),constant(.12),o,60,1000/30),b=advance(d.create(),constant(.12),o,120,1000/60);
    close(a.state.gain,b.state.gain);
});
test('positive flux fires once for a rise, not sustained tone, fall, or initial frame',()=>{
    const o=p.normalise({audioTransient:45});let s=d.create();let r=advance(s,constant(.7),o);assert.equal(r.onset,false);
    r=advance(r.state,constant(.08),o,45);const before=r.state.onsets;
    r=advance(r.state,constant(.7),o);assert.equal(r.onset,true);assert.equal(r.state.pulse,1);
    r=advance(r.state,constant(.7),o,50);assert.equal(r.state.onsets,before+1);assert.equal(r.state.pulse,0);
    r=advance(r.state,constant(.08),o);assert.equal(r.onset,false);
});
test('refractory window prevents immediate duplicate transients; artificial tails never fire',()=>{
    const o=p.normalise({audioTransient:60});let r=advance(d.create(),constant(.05),o,40);
    r=advance(r.state,constant(.9),o);assert.ok(r.onset);
    r=advance(r.state,constant(.05),o);r=advance(r.state,constant(1),o);assert.equal(r.onset,false);
    r=advance(r.state,constant(1),o,100,33,false);assert.equal(r.state.onsets,1);assert.equal(r.state.warm,0);assert.equal(r.state.pulse,0);
});
test('frequency remap preserves endpoint bands and monotonic input',()=>{
    const raw=Array.from({length:64},(_,i)=>i/63);
    for(const exponent of [50,75,100,135,200]){const o=p.normalise({audioRemap:exponent,gate:0}),r=advance(d.create(),raw,o);close(r.bands[0],0);close(r.bands[63],1);assert.ok(r.bands.every((v,i)=>i===0||v>=r.bands[i-1]));}
});
test('stress: bounded finite response across dynamic gain, transients, remap and invalid frames',()=>{
    let n=0;for(const focus of ['balanced','bass','treble'])for(const remap of [50,100,200])for(const max of [100,180,300])for(const target of [10,45,80]){
        const o=p.normalise({audioAdaptive:true,audioFocus:focus,audioRemap:remap,audioMaxGain:max,audioTarget:target,audioTransient:100});let state=d.create();
        for(let i=0;i<120;i++){const raw=Array.from({length:64},(_,j)=>i%17===0?NaN:Math.abs(Math.sin(i*.17+j*.09))*(i%11)/10);const r=d.advance(state,raw,o,i%3===0?250:8);state=r.state;assert.ok(r.bands.every(x=>Number.isFinite(x)&&x>=0&&x<=1));assert.ok(state.gain>=.35&&state.gain<=max/100);assert.ok(state.pulse>=0&&state.pulse<=1);n++;}
    }assert.equal(n,9720);
});
test('built-in profiles are distinct, normalized and preserve topology',()=>{
    const original=p.normalise({enabled:false,top:false,bottom:true,scope:'focused',gain:205});const ids=vm.runInContext('visualProfiles.map(x=>x.id)',p);assert.equal(ids.length,6);
    for(const id of ids){const next=p.profileOptions(original,id);for(const k of ['enabled','top','bottom','left','right','scope'])assert.equal(next[k],original[k]);assert.equal(p.activeProfile(next),id);assert.equal(next.contourBackend,'shape');assert.deepEqual(plain(p.normalise(next)),plain(next));}
    assert.equal(p.profileOptions(original,'__proto__'),null);assert.equal(p.activeProfile(original),'custom');assert.equal(p.nextProfile(original,1),'aurora');assert.equal(p.nextProfile(original,-1),'economy');assert.equal(p.nextProfile(p.profileOptions(original,'economy'),1),'aurora');
});
test('custom preset identity includes overrides, and legacy exports default new audio keys',()=>{
    const a=p.snapshot({audioAdaptive:true},[{monitor:'DP-1',edge:'top',values:{depth:44}}]);const lib=p.savePreset([],'Ocean',a);assert.equal(p.namedProfile(a.base,a.overrides,lib),'Ocean');assert.equal(p.namedProfile(a.base,[],lib),'');
    const old=JSON.parse(p.exportPreset('Ocean',a));for(const k of vm.runInContext('audioKeys',p))delete old.base[k];const restored=p.importPreset(JSON.stringify(old));assert.ok(restored);assert.equal(restored.base.audioAdaptive,false);
    old.base.audioTarget=900;assert.equal(p.importPreset(JSON.stringify(old)),null);
});
test('cyclic phase retarget chooses shortest route and exact equivalent endpoints',()=>{
    for(let current=-200;current<=200;current+=5)for(let requested=0;requested<=100;requested+=5){const next=p.phaseTarget(current,requested);assert.ok(Math.abs(next-current)<=50);close(((next%100)+100)%100,requested%100);}
    assert.equal(p.phaseTarget(90,0),100);assert.equal(p.phaseTarget(5,95),-5);
});
test('profile commands, guarded undo, named snapshots and audio controls are wired to shared policy',()=>{
    const settings=read('services/SettingsService.qml'),cmd=read('Commands.qml'),shell=read('shell.qml'),controls=read('services/ControlsService.qml'),cava=read('services/CavaService.qml'),contour=read('desktop/SpectrumContour.qml');
    assert.match(settings,/Spectrum\.sameSnapshot\(root\.visualizerUndo\.after/);assert.match(settings,/root\.visualizerUndo = null\s*const next = root\.complete/);assert.match(settings,/root\.set\("spectrumOverrides", previous\.overrides\)/);
    for(const src of [cmd,shell,controls])assert.match(src,/SettingsService\.visualizerProfileAction/);
    assert.match(cmd,/SettingsService\.applyVisualizerPreset\(name\)/);assert.match(cava,/Spectrum\.response\(shaped\.bands/);assert.match(cava,/root\.lastFrame : interval, false/);assert.match(contour,/Policy\.phaseTarget\(phaseMotion\.value, requestedPhase\)/);
    assert.match(contour,/contourRadius: radiusMotion\.value/);
});
