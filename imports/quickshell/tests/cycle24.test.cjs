const test=require('node:test'), assert=require('node:assert/strict'), fs=require('node:fs'), path=require('node:path'), vm=require('node:vm');
const read=f=>fs.readFileSync(path.join(__dirname,'..',f),'utf8');
function load(f){const c=vm.createContext({});vm.runInContext(read(f),c);return c;}
const p=load('desktop/SpectrumPolicy.js'),m=load('theme/MorphGeometry.js');
const plain=x=>JSON.parse(JSON.stringify(x));
const close=(a,b,tol=1e-7)=>assert.ok(Math.abs(a-b)<tol,`${a} != ${b}`);
const size=(width,height)=>({width,height});
const frame=x=>p.frame(Array(64).fill(x),Array(64).fill(x),true);
test('continuous composition defaults and all legacy presets remain importable',()=>{
    const o=p.normalise({});assert.equal(o.composition,'hybrid');assert.equal(o.interpolation,'inertial');assert.equal(o.contourRate,'60');
    const old=JSON.parse(p.exportPreset('Legacy',p.snapshot({composition:'strips',interpolation:'linear'},[])));
    for(const key of vm.runInContext('contourKeys',p))delete old.base[key];
    const imported=p.importPreset(JSON.stringify(old));assert.ok(imported);assert.equal(imported.base.interpolation,'linear');assert.equal(imported.base.composition,'hybrid');
    const invalid=JSON.parse(p.exportPreset('Bad',p.snapshot({},[])));invalid.base.contourDetail=900;assert.equal(p.importPreset(JSON.stringify(invalid)),null);
});
test('closed contours are bounded, finite, star-shaped and exactly closed across aspect ratios',()=>{
    let count=0;
    for(const w of [1,20,120,400,1080,1920,3840])for(const h of [1,20,120,400,1080,2160])for(const factor of [.25,1])for(const radius of [8,36,180])for(const style of ['line','double','ribbon'])for(const depth of [0,55,240]){
        const o=p.normalise({contourRadius:radius,contourStyle:style,contourDepth:depth,contourDetail:64});
        const basis=p.contourBasis(w,h,o,factor),mesh=p.contourMesh(basis,w,h,Array.from({length:64},(_,i)=>(i%9)/8),o,factor);
        assert.equal(basis.length,p.contourAvailable(o,w,h,factor)?64:0);
        if(basis.length){assert.equal(mesh.outer.length,65);assert.deepEqual(plain(mesh.outer[0]),plain(mesh.outer.at(-1)));for(const v of mesh.outer){assert.ok(Number.isFinite(v.x)&&Number.isFinite(v.y)&&v.x>=0&&v.x<=w&&v.y>=0&&v.y<=h);}
            for(let i=0;i<64;i++){const a=basis[i],b=mesh.outer[i];close((a.x-w/2)*(b.y-h/2),(a.y-h/2)*(b.x-w/2),1e-5);}
            if(style==='ribbon')assert.equal(mesh.ribbon.length,131);
        } count++;
    } assert.equal(count,2268);
});
test('periodic band mapping is seamless and smoothing preserves flat spectra',()=>{
    for(const mode of ['mirror','cycle'])for(const phase of [0,13,50,99,100])for(const smooth of [0,35,100]){
        const o=p.normalise({contourMapping:mode,contourPhase:phase,contourSmoothing:smooth});const raw=Array.from({length:64},(_,i)=>i/63);
        close(p.contourSignal(raw,0,o),p.contourSignal(raw,1,o));close(p.contourSignal(Array(64).fill(.4),.63,o),.4);
    }
    for(const mode of ['hybrid','contour'])assert.equal(p.contourAvailable(p.normalise({composition:mode,left:false}),1920,1080),true);
});
test('inertial spectrum keeps published position and outgoing derivative when feasible',()=>{
    const o=p.normalise({interpolation:'inertial',blendTime:80,peaks:true});
    let s=p.retarget(p.settled(frame(.2)),frame(.8),o);s=p.advance(s,20,o);
    const position=s.shown.bands[0],velocity=s.velocity.bands[0];
    const reversed=p.retarget(s,frame(.1),o);assert.equal(reversed.shown,s.shown);
    const atStart=p.inertialFrame(reversed,0,o);close(atStart.frame.bands[0],position);close(atStart.velocity.bands[0],velocity);
    const tiny=p.advance(reversed,.01,o);assert.ok(tiny.shown.bands[0]>position);close(p.advance(reversed,80,o).shown.bands[0],.1);
});
test('rapid retargeting and invalid intervals cannot exceed audio bounds',()=>{
    let count=0;
    for(const rate of ['60','90','120','display'])for(const duration of [2,16,32,80]){
        const o=p.normalise({interpolation:'inertial',blendTime:duration,renderRate:rate,peaks:true});let s=p.settled();
        for(let i=0;i<400;i++){if(i%2===0)s=p.retarget(s,frame((i%21)/20),o);s=p.advance(s,[.1,1,7,14,40,NaN,-1][i%7],o);assert.ok(s.shown.bands.every(v=>v>=0&&v<=1&&Number.isFinite(v)));assert.ok(s.shown.peaks.every((v,j)=>v>=s.shown.bands[j]&&v<=1));count++;}
        s=p.retarget(s,frame(0),o);s=p.advance(s,250,o);assert.equal(s.pending,false);assert.equal(s.shown.bands[0],0);
    }assert.equal(count,6400);
});
test('motion settings retarget instead of snapping and direct mode remains immediate',()=>{
    const o=p.normalise({interpolation:'inertial',blendTime:80});let s=p.retarget(p.settled(frame(.2)),frame(.8),o);s=p.advance(s,20,o);
    const next=p.reconfigure(s,frame(.8),p.normalise({interpolation:'inertial',blendTime:40}),true);assert.equal(next.shown,s.shown);assert.equal(p.reconfigure(s,frame(.8),o,false).shown.bands[0],.8);
});
test('geometry reversal preserves feasible velocity and arrives exactly',()=>{
    let s=m.segment(m.stationary(size(100,40)),size(800,500),500,[],'Linear');s=m.tick(s,200);
    const reversed=m.segment(s,size(100,40),200,[],'Linear');assert.equal(reversed.shown,s.shown);close(reversed.velocity.width,s.velocity.width);
    const tiny=m.tick(reversed,.01);assert.ok(tiny.shown.width>s.shown.width);close((tiny.shown.width-s.shown.width)/.01,s.velocity.width,.001);
    assert.deepEqual(plain(m.tick(reversed,200).shown),size(100,40));
});
test('bounded geometry remains inside previous and new endpoints during repeated reversals',()=>{
    let count=0;
    for(const curve of ['Linear','OutCubic','OutQuint','OutBack'])for(const dt of [1,6,16,48]){
        let s=m.stationary(size(80,20));
        for(let i=0;i<250;i++){if(i%3===0)s=m.segment(s,size(80+(i%31)*20,20+(i%23)*10),150,[],curve);const before=s;s=m.tick(s,dt);for(const k of ['width','height']){const lo=Math.min(before.from[k],before.to[k],before.shown[k],before.from[k]+(before.tangent?.[k]??0)/3),hi=Math.max(before.from[k],before.to[k],before.shown[k],before.from[k]+(before.tangent?.[k]??0)/3);assert.ok(s.shown[k]>=lo-1e-7&&s.shown[k]<=hi+1e-7);}count++;}
    }assert.equal(count,4000);
});
test('contour scheduler limits work without starving final frames or clock rollback',()=>{
    assert.equal(p.publishContour(100,101,'60',false),false);assert.equal(p.publishContour(100,101,'60',true),true);assert.equal(p.publishContour(100,99,'30',false),true);
    assert.equal(p.publishContour(null,0,'30',false),true);assert.equal(p.publishContour(0,10,'display',false),true);
    let count=0,last=null;for(let i=0;i<1440;i++){const t=i*1000/144;if(p.publishContour(last,t,'60',false)){last=t;count++;}}assert.ok(count<=601&&count>400);
});
test('all visualizer actions preserve unrelated preferences, reject unknown actions, and clamp gain',()=>{
    const o=p.normalise({gain:299,palette:'artwork',composition:'contour',contourDetail:320,depth:220});
    for(const action of ['toggle','composition','style','palette','glow','peaks','motion','gain-up','gain-down']){const next=p.visualizerAction(o,action);assert.ok(next);assert.equal(next.contourDetail,320);assert.equal(next.depth,220);assert.equal(o.gain,299);}
    assert.equal(p.visualizerAction(o,'gain-up').gain,300);assert.equal(p.visualizerAction(o,'__proto__'),null);
});
test('native wiring uses stable edge identities, shared contour publications and searchable settings',()=>{
    const q=read('desktop/PerimeterSpectrum.qml'),settings=read('settings/WidgetsSection.qml'),search=read('components/SettingsSearch.js'),panel=read('bar/island/LauncherPanel.qml');
    assert.match(q,/root.strips.find\(b => b.edge === modelData\)/);assert.match(q,/CavaService.contourBands/);assert.match(q,/MotionScalar/);
    assert.match(read('desktop/Desktop.qml'),/active: permitted && \(requested \|\| retiring\)/);assert.match(read('desktop/SpectrumContour.qml'),/PathPolyline/);
    for(const key of vm.runInContext('contourKeys',p)){const id='visualizer-'+key.toLowerCase();assert.ok(settings.includes('setting:'+id));assert.ok(search.includes('"id": "'+id+'"'));assert.ok(panel.includes('case "'+id+'"'));}
    assert.match(read('services/CavaService.qml'),/root.publishContour\(!next.pending\)/);assert.match(read('Commands.qml'),/function visualizer\(action: string\)/);
});
