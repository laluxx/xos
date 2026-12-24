const test=require('node:test'), assert=require('node:assert/strict');
const fs=require('node:fs'), path=require('node:path'), vm=require('node:vm');
const read=f=>fs.readFileSync(path.join(__dirname,'..',f),'utf8');
const k=vm.createContext({});vm.runInContext(read('components/Keymap.js'),k);
const qt={ControlModifier:1, AltModifier:2, NoModifier:0, ShiftModifier:4, MetaModifier:8};
for(const [i,name] of [...'ABCDEFGHIJKLMNOPQRSTUVWXYZ123456789','Escape','Period','Up','Down','PageUp','PageDown','Home','End','Return','Space'].entries())qt['Key_'+name]=i+10;
const event=(key,modifier=0,isAutoRepeat=false)=>({key:qt['Key_'+key],modifiers:modifier,isAutoRepeat});
const full={count:9,context:true,pin:true,universal:true,clipboard:true,searching:true,directAnnotation:true};
const command=(scope,key,modifier=0,repeat=false,state=full,composing=false)=>k.match(k.layout(scope,state),event(key,modifier,repeat),qt,composing);
const ids=rows=>Array.from(rows,r=>r.id);
test('all active scopes have collision-free key descriptors',()=>{
 for(const scope of ['launcher','context','dock','session','keys','settings','settings-search','help']){
  const rows=k.layout(scope,full),chords=Array.from(rows,r=>r.modifier+':'+r.key);
  assert.equal(new Set(chords).size,chords.length,scope);
  for(const r of rows){const m=r.modifier==='C'?1:r.modifier==='M'?2:0;assert.equal(command(scope,r.key,m).id,r.id);}
 }
});
test('every action rejects auto-repeat unless it explicitly represents movement',()=>{
 for(const scope of ['launcher','context','dock','session','keys','help']) for(const row of k.layout(scope,full)){
  const m=row.modifier==='C'?1:row.modifier==='M'?2:0;
  assert.equal(command(scope,row.key,m,true).run,row.repeat);
  if(row.repeat) assert.ok(['up','down','left','right','page-up','page-down','next-group','previous-group'].includes(row.id));
 }
});
test('composing input and extra modifiers remain outside the local keymap',()=>{
 for(const scope of ['launcher','context','keys','settings-search']) for(const row of k.layout(scope,full)){
  const m=row.modifier==='C'?1:row.modifier==='M'?2:0;
  assert.equal(command(scope,row.key,m,false,full,true),null);
  assert.equal(command(scope,row.key,m|qt.MetaModifier),null);
 }
});
test('context help shows only capabilities that currently exist',()=>{
 const base=ids(k.layout('launcher',{}));
 for(const id of ['pin','context','source','next-group','mode:clipboard'])assert.ok(!base.includes(id));
 for(const id of ['help','recent','refine','mode:universal'])assert.ok(base.includes(id));
 const expanded=ids(k.layout('launcher',full));for(const id of ['pin','context','source','next-group','mode:clipboard'])assert.ok(expanded.includes(id));
 assert.equal(command('launcher','O',1,false,{}),null);
});
test('numbered actions are bounded by the live row count and correct modifier',()=>{
 for(let count=0;count<=15;count++)for(let i=1;i<=9;i++){
  for(const scope of ['context','dock','session']){
   const mod=scope==='session'?0:2;
   assert.equal(command(scope,String(i),mod,false,{count})?.id??null,i<=count?'number:'+(i-1):null);
   assert.equal(command(scope,String(i),mod===0?2:0,false,{count}),null);
  }
 }
});
test('help scope only scrolls and dismisses; action commands do not leak through',()=>{
 for(const [key,mod] of [['K',1],['O',1],['Period',1],['1',2],['Return',0],['S',1]])assert.equal(command('help',key,mod),null);
 assert.equal(command('help','H',1).id,'help');assert.equal(command('help','G',1).id,'cancel');
 assert.equal(command('help','PageDown').id,'page-down');
});
test('guide groups reflect descriptors, merge aliases and compact numbered actions',()=>{
 const rows=k.guideRows(k.layout('context',full));
 assert.equal(rows.find(r=>r.id==='cancel').keys,'C-g / Esc');
 assert.equal(rows.find(r=>r.id==='number').keys,'M-1 … M-9');
 for(const [i,row] of rows.entries())if(!row.heading) assert.ok(rows.slice(0,i).some(r=>r.heading&&r.label===row.group));
 assert.equal(new Set(ids(rows)).size,rows.length);
});
test('settings search does not claim activation outside search or steal horizontal editing',()=>{
 assert.equal(command('settings','K',1,false,{}),null);
 assert.equal(command('settings-search','K',1).id,'activate');
 assert.equal(command('settings-search','F',1),null);
 assert.equal(command('settings','F',1).id,'right');
});
test('session activation and help use shared descriptors and existing confirmation',()=>{
 assert.equal(command('session','K',1).id,'activate');
 const qml=read('bar/island/SessionPanel.qml');
 assert.match(qml,/if \(root\.helpOpen\) \{ root\.handleHelp\(event\); return \}/);
 assert.match(qml,/else if \(id === "activate"\) root\.activate/);
 assert.match(qml,/Confirmation\.request\(action/);
 assert.match(qml,/Component\.onDestruction: SessionService\.helpOpen = false/);
});
test('five guides load explicit QML URLs and retain existing focus owners',()=>{
 for(const file of ['bar/island/LauncherPanel.qml','bar/island/KeysPanel.qml','bar/island/SessionPanel.qml','dock/DockMenu.qml','settings/SettingsPanel.qml']){
  const qml=read(file);assert.match(qml,/source: "(?:\.\.\/)+components\/KeyGuide\.qml"/);
  assert.match(qml,/Keymap\.guideRows\(root\.keyRows\)/);
  assert.match(qml,/event\.accepted = true\s*if \(!result \|\| !result\.run\) return/);
  assert.match(qml,/Keyboard help · C-h/);
 }
 assert.match(read('bar/island/LauncherPanel.qml'),/privateExit \? "" : request\.term/);
 assert.match(read('bar/widgets/DynamicIsland.qml'),/LauncherService\.helpOpen = false/);
});
