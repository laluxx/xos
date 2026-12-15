const test=require('node:test'),assert=require('node:assert/strict'),fs=require('node:fs'),path=require('node:path'),vm=require('node:vm');
const read=f=>fs.readFileSync(path.join(__dirname,'..',f),'utf8');
const p=vm.createContext({});vm.runInContext(read('desktop/SpectrumPolicy.js'),p);
const plain=x=>JSON.parse(JSON.stringify(x));
const opts=x=>p.normalise(x);
test('perimeter defaults enable all four edges on all screens, invalid profile values are sanitized',()=>{
    const o=opts({enabled:'false',depth:Infinity,style:'unknown',gain:-3,attack:999});
    assert.equal(o.enabled,true);assert.equal(o.scope,'all');assert.equal(o.depth,100);assert.equal(o.style,'rounded');assert.equal(o.gain,0);assert.equal(o.attack,250);
    assert.deepEqual(plain(p.boxes(1920,1080,o).map(b=>b.edge)),['top','bottom','left','right']);
    assert.equal(opts({top:false}).top,false);
});
test('all screen/edge combinations are bounded and never overlap, including tiny outputs',()=>{
    for(let mask=0;mask<16;mask++)for(const w of [0,1,10,79,100,300,640,1920,3840])for(const h of [0,1,10,79,100,300,640,1080,2160])for(const depth of [16,100,400])for(const inset of [0,5,80])for(const scale of [.32,1]){
        const o={top:!!(mask&1),bottom:!!(mask&2),left:!!(mask&4),right:!!(mask&8),depth,inset};
        const b=p.boxes(w,h,o,scale);
        for(let i=0;i<b.length;i++){
            const a=b[i];assert.ok(o[a.edge]);assert.ok(a.width>0&&a.height>0&&a.x>=-1e-8&&a.y>=-1e-8&&a.x+a.width<=w+1e-8&&a.y+a.height<=h+1e-8);
            for(const c of b.slice(i+1))assert.ok(a.x+a.width<=c.x+1e-8||c.x+c.width<=a.x+1e-8||a.y+a.height<=c.y+1e-8||c.y+c.height<=a.y+1e-8);
        }
    }
});
test('top and bottom own corners and preview scale preserves logical proportions',()=>{
    const b=p.boxes(1920,1080,{depth:100,inset:5});assert.equal(b[0].height,100);assert.equal(b[2].y,105);assert.equal(b[2].height,870);
    assert.equal(p.boxes(600,300,{depth:16,inset:0},.25)[0].height,4);
});
test('scope falls back to primary when focus is unknown',()=>{
    assert.equal(p.onScreen('all','DP-1','',''),true);assert.equal(p.onScreen('all','','',''),false);assert.equal(p.onScreen('primary','DP-1','HDMI','DP-1'),false);assert.equal(p.onScreen('focused','DP-1','DP-1',''),true);
});
test('Cava frames require 64 valid values and permit a trailing delimiter',()=>{
    const frame=Array.from({length:64},(_,i)=>String(i*2)).join(';');assert.equal(p.parseFrame(frame+';\r')[63],1);assert.equal(p.parseFrame(frame)[1],.02);
    for(const x of ['', '1;2','NaN;'+frame,frame+';0',frame.replace('0;','x;')])assert.equal(p.parseFrame(x),null);
});
test('instant response respects gate, gain and frequency weighting',()=>{
    const o={attack:0,release:0,gain:100,bass:200,mid:100,treble:0,gate:0};
    const result=p.response(new Array(64).fill(.4),p.zero(),p.zero(),o,33);
    assert.equal(result.bands[0],.8);assert.equal(result.bands[63],0);assert.ok(result.bands[31]>.4&&result.bands[31]<.42);
    assert.equal(p.response(new Array(64).fill(.02),p.zero(),p.zero(),{attack:0,gate:3},33).audible,false);
});
test('attack and release have time-based, monotonic envelopes and bounded peaks',()=>{
    const raw=new Array(64).fill(1), z=p.zero(), o={attack:100,release:200,gain:100,bass:100,mid:100,treble:100,gate:0,peaks:true};
    const a=p.response(raw,z,z,o,100);assert.ok(Math.abs(a.bands[0]-(1-Math.exp(-1)))<1e-9);
    const b=p.response(raw,a.bands,a.peaks,o,100);assert.ok(b.bands[0]>a.bands[0]);
    const c=p.response(z,b.bands,b.peaks,o,200);assert.ok(Math.abs(c.bands[0]-b.bands[0]*Math.exp(-1))<1e-9);assert.ok(c.peaks[0]>=c.bands[0]);
    let d=c;for(let i=0;i<200;i++)d=p.response(z,d.bands,d.peaks,o,33);assert.equal(d.audible,false);assert.ok(d.bands.every(x=>x===0)&&d.peaks.every(x=>x===0));
});
test('response remains finite and bounded across extreme profile values and time steps',()=>{
    for(const gain of [0,100,300])for(const bass of [0,100,300])for(const attack of [0,35,250])for(const dt of [-1,0,1,33,250,Infinity]){
        const z=p.response(p.sample(),p.zero(),p.zero(),{gain,bass,attack},dt);assert.ok(z.bands.every(v=>Number.isFinite(v)&&v>=0&&v<=1));assert.ok(z.peaks.every((v,i)=>v>=z.bands[i]&&v<=1));
    }
});
test('all perimeter profile preferences have a searchable actual control and inspector reading',()=>{
    const s=read('settings/WidgetsSection.qml'),q=read('components/SettingsSearch.js'),l=read('bar/island/LauncherPanel.qml');
    const keys=vm.runInContext('Object.keys(defaults)',p);assert.ok(keys.length>=27);
    for(const k of keys){const id='visualizer-'+k.toLowerCase();assert.ok(s.includes('setting:'+id),id);assert.ok(q.includes('"id": "'+id+'"'),id);assert.ok(l.includes('case "'+id+'"'),id);}
});
test('desktop loader preserves legacy rows and respects focus, lock, game mode and capture',()=>{
    const s=read('desktop/Desktop.qml');assert.match(s,/source: Qt.resolvedUrl\("PerimeterSpectrum.qml"\)/);assert.match(s,/!LockService.locked && !SettingsService.gameMode/);assert.match(s,/!CaptureService.active/);assert.match(s,/root.focusedDesktop \|\| !DesktopService.spectrumAwayOn/);assert.match(s,/root.editing \|\| !root.perimeterOwnsEdges/);
    assert.match(read('desktop/EdgeSpectrum.qml'),/listening: root.visible &&/);
});
test('shared renderer uses the existing shader, one capture service and explicit preview sample',()=>{
    const s=read('desktop/PerimeterSpectrum.qml'),r=read('desktop/SpectrumBars.qml'),c=read('services/CavaService.qml');assert.match(s,/rotation: screenEdge === "top" \? 180 : 0/);assert.match(r,/spectrum.frag.qsb/);assert.match(r,/CavaService.displayBands/);assert.match(r,/CavaService.subscribe\(root.subscriptionKind\)/);assert.equal((c.match(/command: \["cava"/g)||[]).length,1);assert.match(c,/root.tail.stop\(\)/);assert.match(read('settings/WidgetsSection.qml'),/item.sample = Qt.binding\(\(\) => !root.liveSpectrumPreview\)/);
});
