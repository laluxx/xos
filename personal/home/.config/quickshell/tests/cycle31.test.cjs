const test=require('node:test'),assert=require('node:assert/strict'),fs=require('node:fs'),path=require('node:path'),vm=require('node:vm');
const read=f=>fs.readFileSync(path.join(__dirname,'..',f),'utf8');
function load(f){const c=vm.createContext({});vm.runInContext(read(f),c);return c;}
const ink=load('annotation/InkPolicy.js'),paint=load('annotation/InkPaint.js');
function stroke(tool='pen',n=100,options={}){const s=ink.begin(tool,0,0,0,options);for(let i=1;i<n;i++)ink.append(s,i*3,Math.sin(i/10)*40,i*4,false);return s;}
test('validated brush settings and finite bounds under adversarial input',()=>{
 const options=ink.settings({color:'red;bad',width:Infinity,opacity:-1,smoothing:99,thinning:-1,fontSize:1000});assert.equal(options.color,'#ff637d');assert.equal(options.width,5);assert.equal(options.opacity,.1);assert.equal(options.smoothing,.85);assert.equal(options.thinning,0);assert.equal(options.fontSize,96);
 for(const tool of ['pen','marker','line','arrow','rectangle','ellipse','text']){const s=stroke(tool,100);s.text='Hello\nworld';const o=ink.seal(s);assert.ok(Object.values(o.box).every(Number.isFinite));assert.ok(o.points.every(p=>Number.isFinite(p.r)&&p.r>0));}
});
test('velocity thinning, release endpoint, deduplication and hard point limit',()=>{
 const slow=ink.begin('pen',0,0,0,{width:10,thinning:.8,smoothing:0}),fast=ink.begin('pen',0,0,0,{width:10,thinning:.8,smoothing:0});
 for(let i=1;i<200;i++){ink.append(slow,i*2,0,i*20,false);ink.append(fast,i*25,0,i*4,false);}
 assert.ok(fast.points.at(-1).r<slow.points.at(-1).r);ink.append(slow,450,25,4050,true);assert.equal(slow.points.at(-1).x,450);assert.equal(slow.points.at(-1).y,25);
 const cap=stroke('pen',6000,{smoothing:0});assert.equal(cap.points.length,4096);assert.equal(ink.append(cap,1e5,0,30000,true),false);
});
test('chunks share exact endpoints, cover all segments and conservative bounds',()=>{
 for(const n of [1,2,31,32,33,63,64,65,257,4096]){const s=stroke('pen',n,{smoothing:0}),o=ink.seal(s);let end=0;for(const c of o.chunks){assert.ok(c.end-c.start<=32);assert.equal(c.start,end===0?0:end-1);assert.ok(c.end>end);for(let i=c.start;i<c.end;i++){const p=o.points[i],b=ink.pointBox(p);assert.ok(c.box.x<=b.x+1e-8&&c.box.y<=b.y+1e-8&&c.box.x+c.box.w>=b.x+b.w-1e-8&&c.box.y+c.box.h>=b.y+b.h-1e-8);}end=c.end;}assert.equal(end,o.points.length);}
});
test('dirty-region rendering prunes distant geometry without alpha stacking',()=>{
 const o=ink.seal(stroke('marker',4096,{smoothing:0}));let arcs=0,fills=0;const ctx={};for(const k of ['save','restore','beginPath','moveTo','lineTo','closePath','stroke'])ctx[k]=()=>{};ctx.arc=()=>arcs++;ctx.fill=()=>fills++;
 paint.draw(ctx,o,'sans-serif',{x:1000,y:-100,w:40,h:200});assert.ok(arcs>0&&arcs<100);assert.equal(fills,1);assert.equal(ctx.globalAlpha,.34);
});
test('history is transactional, undoable clear, bounded and redo invalidated',()=>{
 const doc=ink.document(),a=ink.seal(stroke('pen',10)),b=ink.translated(a,50,40);assert.ok(ink.commit(doc,[a]));assert.ok(ink.commit(doc,[a,b]));assert.ok(ink.commit(doc,[]));assert.ok(ink.undo(doc));assert.equal(doc.objects[1],b);assert.ok(ink.redo(doc));assert.equal(doc.objects.length,0);ink.undo(doc);assert.ok(ink.commit(doc,[a]));assert.equal(doc.redo.length,0);
 for(let i=0;i<100;i++)ink.commit(doc,[ink.translated(a,i,i)]);assert.ok(doc.undo.length<=64);
 const big=ink.seal(stroke('pen',4096,{smoothing:0}));for(let i=0;i<40;i++)ink.commit(doc,[ink.translated(big,i,i)]);
 const unique=new Set([doc.objects,...doc.undo,...doc.redo].flat());assert.ok([...unique].reduce((sum,o)=>sum+o.points.length,0)<=65536);
});
test('shape hit-testing, move and shift constraints preserve geometry',()=>{
 const rect=ink.begin('rectangle',100,100,0,{});ink.append(rect,200,150,4,true);const o=ink.seal(rect);assert.ok(ink.hit(o,{x:100,y:125},0));assert.ok(!ink.hit(o,{x:150,y:125},0));const b=ink.translated(o,-50,20);assert.equal(b.points[0].x,50);assert.equal(o.points[0].x,100);
 const q=ink.constrained({x:0,y:0},10,5,'rectangle');assert.equal(q.x,10);assert.equal(q.y,10);assert.equal(ink.pick([o,b],{x:50,y:130},0),1);
});
test('same-workspace toggle is distinct from explicit open and remote summons',()=>{
 const s=load('components/SettingsSummon.js'),toggle=s.request(321,true),summon=s.request(321,false);assert.match(toggle,/if true and target.workspace and target.workspace.id == workspace.id then/);assert.match(toggle,/hl.dsp.window.close\(\{ window = target \}\)/);assert.match(summon,/if false and/);assert.match(toggle,/target.workspace.id ~= workspace.id/);assert.match(read('settings/SettingsWindow.qml'),/function open\(\): void \{ root.present\(false\) \}/);assert.match(read('shell.qml'),/settingsWindow.toggle\(\)/);
});
test('annotation has no hidden canvas, timers, capture or font network request',()=>{
 const c=read('annotation/AnnotationController.qml'),o=read('annotation/AnnotationOverlay.qml'),shell=read('shell.qml');assert.match(c,/model: root.active && root.output !== null \? \[root.output\] : \[\]/);assert.match(c,/onLockedChanged.*clearAll/);assert.match(c,/onPendingCaptureChanged.*clearAll/);assert.doesNotMatch(c,/\bTimer\s*\{/);assert.doesNotMatch(o,/\bTimer\s*\{/);assert.match(o,/canvas.markDirty/);assert.match(o,/WlrLayer.Overlay/);assert.match(o,/keyboardFocus: controller.passive \? WlrKeyboardFocus.None/);assert.match(o,/mask: controller.passive \? emptyInput/);assert.match(o,/FontLoader/);assert.doesNotMatch(o,/https?:\/\//);assert.match(shell,/name: "annotation"/);assert.match(read('Commands.qml'),/annotationController\?\.snapshot\(\)/);assert.match(read('services/LauncherService.qml'),/id:"annotation"/);
});
