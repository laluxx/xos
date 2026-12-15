const test=require('node:test'),assert=require('node:assert/strict'),fs=require('node:fs'),path=require('node:path'),vm=require('node:vm');
const read=f=>fs.readFileSync(path.join(__dirname,'..',f),'utf8');
const p=vm.createContext({});vm.runInContext(read('desktop/SpectrumPolicy.js'),p);
const plain=x=>JSON.parse(JSON.stringify(x));
const rows=[{monitor:'',edge:'top',values:{depth:150,bar:8,style:'dots'}},{monitor:'DP-1',edge:'',values:{depth:80,opacity:60}},{monitor:'DP-1',edge:'top',values:{depth:45,reverse:true}}];
test('override precedence and isolation across monitor and edge identities',()=>{
    const base={depth:100,gain:200};const a=p.edgeOptions(base,rows,'DP-1','top');assert.equal(a.depth,45);assert.equal(a.bar,8);assert.equal(a.opacity,60);assert.equal(a.reverse,true);assert.equal(a.gain,200);
    assert.equal(p.edgeOptions(base,rows,'DP-1','left').depth,80);assert.equal(p.edgeOptions(base,rows,'DP-2','top').depth,150);assert.equal(p.edgeOptions(base,rows,'DP-2','left').depth,100);
});
test('overrides are sparse, bounded and cannot replace capture or artwork configuration',()=>{
    const x=p.overrides([{monitor:'',edge:'left',values:{depth:999,bar:'8',enabled:false,gain:999,palette:'artwork',reverse:false}},{monitor:'',edge:'left',values:{depth:55}},{monitor:'a/b',edge:'top',values:{depth:20}},{monitor:'',edge:'',values:{depth:20}}]);
    assert.deepEqual(plain(x),[{monitor:'',edge:'left',values:{depth:400,reverse:false}}]);assert.equal(p.overrides(Array.from({length:100},(_,i)=>({monitor:`DP-${i}`,edge:'',values:{depth:22}}))).length,64);
});
test('explicit equal values pin inheritance; removing fields and resetting target is immutable',()=>{
    const a=p.editOverride(rows,'DP-1','top','bar',8);assert.equal(p.targetPatch(a,'DP-1','top').bar,8);assert.equal(p.targetPatch(rows,'DP-1','top').bar,undefined);
    const b=p.editOverride(a,'DP-1','top','bar',undefined);assert.deepEqual(plain(b),plain(p.overrides(rows)));
    const c=p.replaceOverride(b,'DP-1','top',{});assert.equal(p.edgeOptions({},c,'DP-1','top').depth,80);assert.equal(c.length,2);
});
test('studio geometry matches legacy coordinates without overrides',()=>{
    for(const w of [0,10,200,1920])for(const h of [0,30,400,1080])for(const scale of [.32,1])for(const mask of Array.from({length:16},(_,i)=>i)){
        const o={depth:100,top:!!(mask&1),bottom:!!(mask&2),left:!!(mask&4),right:!!(mask&8)};
        const a=p.boxes(w,h,o,scale),b=p.studioBoxes(w,h,o,[],'DP-1',scale);assert.equal(a.length,b.length);
        for(let i=0;i<a.length;i++)for(const key of ['x','y','width','height'])assert.ok(Math.abs(a[i][key]-b[i][key])<1e-8);
    }
});
test('asymmetric geometry remains bounded and non-overlapping at all masks and small outputs',()=>{
    let count=0;
    for(const w of [0,1,30,100,300,1920])for(const h of [0,1,30,100,300,1080])for(const scale of [.32,1])for(let mask=0;mask<16;mask++)for(const d of [16,100,400]){
        const o={depth:d,inset:5,top:!!(mask&1),bottom:!!(mask&2),left:!!(mask&4),right:!!(mask&8)};
        const boxes=p.studioBoxes(w,h,o,rows,'DP-1',scale);for(let i=0;i<boxes.length;i++){const a=boxes[i];assert.ok(o[a.edge]);assert.ok(a.x>=-1e-8&&a.y>=-1e-8&&a.x+a.width<=w+1e-8&&a.y+a.height<=h+1e-8);for(const b of boxes.slice(i+1))assert.ok(a.x+a.width<=b.x+1e-8||b.x+b.width<=a.x+1e-8||a.y+a.height<=b.y+1e-8||b.y+b.height<=a.y+1e-8);}count++;
    }assert.equal(count,3456);
});
test('preset library replaces by case-insensitive name, keeps snapshots independent, caps at 16',()=>{
    let l=[];const a=p.snapshot({gain:150},rows);for(let i=0;i<16;i++)l=p.savePreset(l,`Look ${i}`,a);
    assert.equal(p.savePreset(l,'New',a),null);assert.equal(p.savePreset(l,'  ',a),null);assert.equal(p.savePreset(l,'x\ny',a),null);
    const b=p.savePreset(l,'LOOK 0',p.snapshot({gain:250},[]));assert.equal(b.length,16);assert.equal(b[0].base.gain,250);assert.equal(l[0].base.gain,150);assert.equal(l[0].overrides.length,3);
});
test('versioned JSON roundtrips and rejects malformed, duplicate, oversized or invalid inputs',()=>{
    const a=p.snapshot({palette:'artwork'},rows),text=p.exportPreset('Aurora',a),b=p.importPreset(text);assert.equal(b.name,'Aurora');assert.ok(p.sameSnapshot(a,b));
    for(const bad of ['', '[]','x'.repeat(65537),text.replace('"schema":1','"schema":2'),text.replace('"depth":100','"depth":999'),text.replace('"bar":8','"gain":8')])assert.equal(p.importPreset(bad),null);
    const duplicate=JSON.parse(text);duplicate.overrides.push(duplicate.overrides[0]);assert.equal(p.importPreset(JSON.stringify(duplicate)),null);
});
test('snapshot comparisons ignore record ordering but detect external modifications',()=>{
    assert.ok(p.sameSnapshot(p.snapshot({},rows),p.snapshot({},rows.slice().reverse())));assert.equal(p.sameSnapshot(p.snapshot({},rows),p.snapshot({gain:250},rows)),false);assert.equal(p.sameSnapshot(p.snapshot({},rows),p.snapshot({},[])),false);
});
test('synthetic preview is deterministic, bounded and animated independently of capture',()=>{
    assert.deepEqual(plain(p.animatedSample(1)),plain(p.animatedSample(1)));assert.notDeepEqual(plain(p.animatedSample(1)),plain(p.animatedSample(2)));for(const t of [0,1,1000,NaN,Infinity])assert.ok(p.animatedSample(t).every(v=>v>=0&&v<=1));
});
test('native integration gates draft writes, shares renderer, and indexes actual controls',()=>{
    const w=read('settings/WidgetsSection.qml'),r=read('desktop/PerimeterSpectrum.qml'),d=read('desktop/Desktop.qml'),s=read('services/SettingsService.qml');
    assert.match(w,/if \(!studioEditing \|\| studioConflict \|\| !SettingsService.arrived\) return/);assert.match(w,/!Spectrum.sameSnapshot\(studioCommitted,studioCurrent\)/);assert.match(w,/item.options = Qt.binding\(\(\) => root.studioView.base\)/);assert.match(w,/item.sample = true/);assert.match(r,/Policy.studioBoxes/);assert.match(r,/root.sample && root.animateSample && Theme.lively/);assert.match(d,/item.monitorName = Qt.binding\(\(\) => root.screenName\)/);assert.match(s,/"launcherKeepRecent", "spectrumPresets"/);
    for(const id of ['studio','studiomonitor','studioedge','studiopresets','studioimport']){const k='visualizer-'+id;assert.ok(w.includes('setting:'+k));assert.ok(read('components/SettingsSearch.js').includes('"id": "'+k+'"'));assert.ok(read('bar/island/LauncherPanel.qml').includes('case "'+k+'"'));}
});
