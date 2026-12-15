const test=require('node:test'),assert=require('node:assert/strict'),fs=require('node:fs'),path=require('node:path'),vm=require('node:vm');
const read=f=>fs.readFileSync(path.join(__dirname,'..',f),'utf8');
function load(f){const p=vm.createContext({});vm.runInContext(read(f),p);return p}
const d=load('components/RenderDemand.js'),p=load('desktop/SpectrumPolicy.js');
test('hidden bar retains a controller but no face or window, edge sensor only for autohide',()=>{
    assert.equal(d.barFace(true,true,1,-80,-80,35),false);
    assert.equal(d.barWindow(false,false,false),false);
    assert.equal(d.barFace(false,true,.5,-80,-80,35),false);
    assert.equal(d.barWindow(false,true,false),true);
    assert.equal(d.barFace(true,false,1,-80,-80,35),true);
    assert.equal(d.barFace(false,false,0,0,-80,35),false);
});
test('bar preserves outgoing monitor fade and closing geometry until actually offscreen',()=>{
    assert.equal(d.barFace(false,false,.001,0,-80,35),true);
    assert.equal(d.barFace(true,true,1,-79,-80,35),true);
    assert.equal(d.barFace(true,true,1,-80,-80,90),true);
    assert.equal(d.barFace(true,true,1,-80,-80,35),false);
    assert.equal(d.barFace(true,false,0,-80,-80,35),true);
});
test('shadow band is bounded, quantized and contains both current and target extent',()=>{
    let cases=0;for(const h of [180,720,1080,1440,2160])for(let a=0;a<=800;a+=20)for(let b=0;b<=800;b+=20)for(const pad of [32,64,128]){
        const x=d.shadowHeight(h,a,b,pad);assert.ok(x<=h);assert.ok(x>=Math.min(h,Math.max(a,b)+pad));assert.ok(x===h||x%128===0);cases++;
    }assert.equal(cases,25215);
    assert.equal(d.shadowHeight(2160,40,40,90),256);
});
test('desktop and dock lifecycle truth tables preserve deliberate editing and transitions',()=>{
    for(const foreground of [false,true])for(const gaming of [false,true])for(const covered of [false,true])
        assert.equal(d.desktopContent(foreground,gaming,covered),foreground||(!gaming&&!covered));
    for(const mapped of [false,true])for(const requested of [false,true])for(const slide of [0,.5,.999,1])
        assert.equal(d.dockContent(mapped,requested,slide),mapped&&(requested||slide<.9999));
    assert.equal(d.statsDemand(true,false),false);assert.equal(d.statsDemand(true,true),true);assert.equal(d.statsDemand(false,false),true);
});
test('contour allocation optimization preserves previous coordinates and optional ribbon topology',()=>{
    for(const style of ['line','double','ribbon'])for(const detail of [64,192,384])for(const exponent of [20,55,200]){
        const o=p.normalise({contourStyle:style,contourDetail:detail,amplitudeCurve:exponent,contourDepth:100});
        const basis=p.contourBasis(1920,1080,o),bands=Array.from({length:64},(_,i)=>Math.abs(Math.sin(i*.3)));
        const mesh=p.contourMesh(basis,1920,1080,bands,o),levels=p.filteredContourBands(bands,o.contourSmoothing);
        for(let i=0;i<basis.length;i++){
            const q=basis[i],a=levels[q.index]+(levels[Math.min(63,q.index+1)]-levels[q.index])*q.fraction;
            const distance=100*Math.max(o.contourFloor/100,Math.pow(a,o.amplitudeCurve/100));
            const scale=q.r>0?Math.max(.2,1-distance/q.r):1;
            assert.ok(Math.abs(mesh.outer[i].x-(960+q.dx*scale))<1e-8);assert.ok(Math.abs(mesh.outer[i].y-(540+q.dy*scale))<1e-8);
        }
        const section=p.contourSections(basis).top;const a=p.sectionMesh(mesh,section,false),b=p.sectionMesh(mesh,section,true);
        assert.equal(a.ribbon.length,0);assert.equal(a.outer.length,b.outer.length);assert.equal(a.inner.length,b.inner.length);
    }
});
test('hidden visual children are demand-gated without removing the bar state or IPC wiring',()=>{
    const bar=read('bar/Bar.qml'),island=read('bar/widgets/DynamicIsland.qml'),shell=read('shell.qml'),dock=read('dock/Dock.qml'),desktop=read('desktop/Desktop.qml');
    assert.match(bar,/visible: Demand.barWindow/);assert.match(bar,/visible: root.faceNeeded/);assert.match(bar,/active: root.faceNeeded && Theme.barShadowShown/);
    assert.match(bar,/height: root.shadowHeight/);assert.match(bar,/entries: root.sideContentNeeded \?/);assert.match(bar,/presentationDemand: root.faceNeeded/);assert.match(bar,/MotionScalar \{\s+id: faceSlide/);
    assert.match(island,/active: root.presentationDemand && capsule.opacity > 0/);assert.match(island,/active: root.presentationDemand && islandState.expanded/);
    assert.match(shell,/island: root.island/);assert.match(dock,/values: root.shelfNeeded \? DockService.items : \[\]/);assert.match(desktop,/values: root.contentNeeded && !DesktopService.hidden/);
    assert.match(desktop,/source: root.foreground && root.contentNeeded/);
});
test('gaming stops passive audio and statistics while explicit panels remain available',()=>{
    const cava=read('services/CavaService.qml'),stats=read('services/StatsService.qml'),island=read('bar/island/IslandState.qml'),art=read('services/ArtworkService.qml');
    assert.match(cava,/if \(root.legacyWatchers === 0\) return/);assert.match(cava,/watchers === 1 && !SettingsService.gameMode\) root.linger.restart/);
    assert.match(stats,/if \(!root.demanded\) \{\s+sampler.running = false/);assert.match(stats,/onExited: if \(root.demanded\)/);
    assert.match(island,/root.openPanel !== "", !SettingsService.gameMode && NotificationService.active/);
    assert.match(art,/if \(enabled && !cancelled\) cache/);assert.match(read('Commands.qml'),/target: "performance"/);
});
test('inactive primary strip shaders and synthetic preview computation are absent',()=>{
    const s=read('desktop/PerimeterSpectrum.qml');assert.match(s,/specimen: !root.sample \? \[\]/);assert.match(s,/active: root.rendering && strip.visible\s+sourceComponent: Pass/);
});
