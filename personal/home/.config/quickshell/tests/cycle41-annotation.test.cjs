const test=require('node:test'),assert=require('node:assert/strict'),fs=require('node:fs'),path=require('node:path'),vm=require('node:vm');
const read=f=>fs.readFileSync(path.join(__dirname,'..',f),'utf8');
function load(f){const c=vm.createContext({});vm.runInContext(read(f),c);return c;}
const ink=load('annotation/InkPolicy.js'),paint=load('annotation/InkPaint.js');
function shape(tool,x,y,X,Y,opts={}){const d=ink.begin(tool,x,y,0,opts);ink.append(d,X,Y,100,true);return ink.seal(d);}
const p=(x,y)=>({x,y});
test('swept eraser catches intervening geometry even when neither endpoint hits',()=>{
    const line=shape('line',100,20,100,180),other=shape('line',100,300,100,350);
    assert.equal(ink.hit(line,p(0,100),2),false);assert.equal(ink.hit(line,p(200,100),2),false);
    assert.equal(ink.sweptHit(line,p(0,100),p(200,100),2),true);
    const res=ink.eraseSweep([line,other],p(0,100),p(200,100),2);
    assert.equal(res.objects.length,1);assert.equal(res.objects[0],other);assert.equal(res.dirty,line.box);
    assert.equal(ink.eraseSweep([other],p(0,100),p(200,100),2).dirty,null);
    const doc=ink.document();ink.commit(doc,[line,other]);ink.commit(doc,res.objects);ink.undo(doc);assert.equal(doc.objects[0],line);
});
test('segment gaps cover crossings, touching, parallel, and point-like segments',()=>{
    assert.equal(ink.segmentGap(p(0,0),p(10,10),p(0,10),p(10,0)),0);
    assert.equal(ink.segmentGap(p(0,0),p(10,0),p(10,0),p(20,0)),0);
    assert.equal(ink.segmentGap(p(0,0),p(10,0),p(3,5),p(9,5)),5);
    assert.equal(ink.segmentGap(p(0,0),p(0,0),p(3,4),p(3,4)),5);
});
test('sweeps handle strokes, ellipse edges, rectangle outlines, arrowheads and text',()=>{
    for(const tool of ['pen','marker','line','arrow','rectangle','ellipse']) {
        const o=shape(tool,50,50,150,150,{width:2,smoothing:0});
        assert.ok(ink.sweptHit(o,p(-100,100),p(300,100),0),tool);
        assert.ok(!ink.sweptHit(o,p(-100,500),p(300,500),0),tool);
    }
    const t=ink.begin('text',20,30,0,{});t.text='hello';const text=ink.seal(t);
    assert.ok(ink.sweptHit(text,p(-100,40),p(300,40),0));
    const rect=shape('rectangle',0,0,200,200,{width:2});
    assert.equal(ink.sweptHit(rect,p(80,100),p(120,100),0),false);
    const filled=shape('rectangle',0,0,200,200,{width:2,shapeFill:.3});
    assert.equal(ink.sweptHit(filled,p(80,100),p(120,100),0),true);
});
test('chunk-aware erasing finds remote crossings in a long stroke',()=>{
    const s=ink.begin('pen',0,0,0,{smoothing:0,width:2});for(let i=1;i<3000;i++)ink.append(s,i*3,0,i*20,true);
    const o=ink.seal(s);assert.ok(ink.sweptHit(o,p(5000,-100),p(5000,100),0));assert.ok(!ink.sweptHit(o,p(5000,30),p(5000,100),0));
});
test('duplicate, nudge, and layer ordering keep immutable objects and undo history',()=>{
    const d=ink.document(),a=shape('line',10,10,20,20),b=shape('line',40,40,50,50);
    ink.commit(d,[a,b]);let i=ink.editObject(d,0,'duplicate',0,0);assert.equal(i,1);assert.equal(d.objects.length,3);assert.equal(d.objects[1].points[0].x,26);assert.equal(a.points[0].x,10);
    i=ink.editObject(d,i,'front',0,0);assert.equal(i,2);assert.equal(d.objects[1],b);
    i=ink.editObject(d,i,'move',-1,10);assert.equal(d.objects[i].points[0].x,25);assert.equal(d.objects[i].points[0].y,36);
    i=ink.editObject(d,i,'back',0,0);assert.equal(i,0);ink.undo(d);assert.equal(d.objects[2].points[0].x,25);ink.undo(d);assert.equal(d.objects[2].points[0].x,26);
    assert.equal(ink.editObject(d,100,'duplicate',0,0),-1);
    const full=ink.document();ink.commit(full,Array.from({length:256},()=>a));assert.equal(ink.editObject(full,0,'duplicate',0,0),0);assert.equal(full.objects.length,256);
});
test('brush presets preserve color and validate new alpha controls',()=>{
    const base=ink.settings({color:'#123456',markerAlpha:99,shapeFill:-2});assert.equal(base.markerAlpha,1);assert.equal(base.shapeFill,0);
    const fine=ink.preset('fine',base);assert.equal(fine.width,2);assert.equal(fine.color,'#123456');assert.equal(fine.markerAlpha,1);
    const fallback=ink.preset('constructor',fine);assert.equal(fallback.width,2);
    assert.equal(ink.preset('highlight',base).thinning,0);
});
test('filled shapes paint fill and outline at their independently controlled opacity',()=>{
    const o=shape('rectangle',0,0,100,100,{shapeFill:.25,opacity:.8});const calls=[];
    const ctx={save(){},restore(){},fillRect(){calls.push(['fill',this.globalAlpha]);},strokeRect(){calls.push(['stroke',this.globalAlpha]);}};
    paint.draw(ctx,o,'sans-serif');assert.deepEqual(calls,[['fill',.2],['stroke',.8]]);
    const marker=shape('marker',0,0,100,100,{markerAlpha:.5,opacity:.6});let alpha;
    const m={};for(const k of ['save','restore','beginPath','moveTo','lineTo','closePath','arc'])m[k]=()=>{};m.fill=()=>alpha=m.globalAlpha;
    paint.draw(m,marker,'sans-serif');assert.equal(alpha,.3);
});
test('new preferences are persistent, indexed, and bound to actual UI',()=>{
    const svc=read('services/SettingsService.qml'),ann=read('annotation/AnnotationOverlay.qml'),util=read('settings/IslandUtilitySettings.qml'),launcher=read('bar/island/LauncherPanel.qml'),appearance=read('settings/LauncherSection.qml'),search=read('components/SettingsSearch.js');
    for(const key of ['annotationOled','annotationToolLabels','annotationToolbar','annotationHints','launcherSelectionStrength','launcherResultIcons','launcherSourceLabels','launcherPinnedMarks']) {
        assert.ok(svc.includes(`alias ${key}: config.${key}`));assert.ok(search.includes(`"id": "${key}"`));
        assert.ok((key.startsWith('annotation')?util:appearance).includes(`setting:${key}`));assert.ok((key.startsWith('annotation')?ann:launcher).includes(`SettingsService.${key}`));
    }
    assert.match(ann,/Ink\.eraseSweep\(erased,eraseOrigin/);assert.match(ann,/Ink\.editObject\(doc,selected/);assert.match(ann,/event\.isAutoRepeat/);
    assert.match(launcher,/source: badge\.artwork \? badge\.iconSource : ""/);
});
