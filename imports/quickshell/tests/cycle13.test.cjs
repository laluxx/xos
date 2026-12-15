const test=require('node:test'), assert=require('node:assert/strict');
const fs=require('node:fs'), path=require('node:path'), vm=require('node:vm');
const read=f=>fs.readFileSync(path.join(__dirname,'..',f),'utf8');
const load=f=>{const c=vm.createContext({});vm.runInContext(read(f),c);return c};
const a=load('components/SurfaceActions.js'), c=load('components/LauncherContext.js'), u=load('components/UniversalSearch.js'), confirm=load('components/SessionConfirmation.js');
const ids=rows=>Array.from(rows,r=>r.id);
const item=(windows=[],pinned=false)=>({key:'kitty.desktop',id:'kitty.desktop',running:windows.length>0,pinned,windows});
const w=(address,minimized=false)=>({address,title:'Kitty',workspace:2,minimized});
test('dock capabilities follow window count, availability, and pin state',()=>{
 assert.deepEqual(ids(a.dockRows(item())),['launch','pin','copy-id']);
 assert.deepEqual(ids(a.dockRows(item([w('0x1')]))),['window:0x1','launch','pin','copy-id','minimize','close']);
 assert.ok(ids(a.dockRows(item([w('0x1',true)]))).includes('restore'));
 assert.equal(a.exact(a.dockRows(item([],true)),'pin').label,'Remove from the dock');
 assert.deepEqual(ids(a.dockRows({key:'class:abc',id:'',windows:[w('0x3')]})),['window:0x3','minimize','close']);
});
test('dock identity is preserved across reorder and stale actions are rejected',()=>{
 const rows=a.dockRows(item([w('0x1'),w('0x2')]));
 assert.equal(a.restore(rows,'window:0x2'),1);
 assert.equal(a.restore(a.dockRows(item([w('0x2'),w('0x1')])),'window:0x2'),0);
 assert.equal(a.exact(a.dockRows(item([w('0x2')])),'window:0x1'),null);
 assert.equal(a.exact([{id:'x'},{id:'x'}],'x'),null);
 assert.equal(a.restore([],'x'),-1);
});
test('close confirmation is tied to exact window membership, not list order',()=>{
 const key=windows=>a.confirmationKey(a.exact(a.dockRows(item(windows)),'close'));
 const x=key([w('0x1'),w('0x2')]);
 assert.equal(x,key([w('0x2'),w('0x1')]));
 assert.notEqual(x,key([w('0x1'),w('0x3')]));
 assert.equal(confirm.request({id:key([w('0x1'),w('0x3')]),destructive:true},x,1000,1500),'arm');
 assert.equal(confirm.request({id:x,destructive:true},x,1000,1100),'wait');
 assert.equal(confirm.request({id:x,destructive:true},x,1000,1500),'run');
});
test('malformed addresses and duplicate targets cannot expose destructive actions',()=>{
 for(const x of ['',null,'0x','0x1";','address:0x1','0x1\n']) assert.equal(a.addressValid(x),false);
 for(const x of ['0x1','0xABC','0xabc123']) assert.equal(a.addressValid(x),true);
 for(const windows of [[w('bad')],[w('0x1'),w('0x1')],[w('0x1'),w('bad')]]) assert.equal(a.exact(a.dockRows(item(windows)),'close'),null);
});
test('notification keys distinguish reused ids and reject ambiguous objects',()=>{
 const first={id:1,time:100,body:'private'}, second={id:1,time:200};
 const key=a.notificationKey(first);
 assert.notEqual(key,a.notificationKey(second));assert.equal(a.notificationTarget([second,first],key),first);
 assert.equal(a.notificationTarget([first,{...first}],key),null);
 assert.equal(a.notificationTarget([second],key),null);
 assert.equal(a.notificationKey({id:1}), '');
});
test('private notification search requires explicit narrowing and never records recent actions',()=>{
 const n={kind:'notification',id:'[1,100]',name:'secret',searchText:'secret'};
 assert.equal(u.parse('notif: secret').source,'notifications');
 assert.equal(u.collect({notifications:[n]},u.parse('secret'),[]).length,0);
 assert.equal(u.collect({notifications:[n]},u.parse('notifications: secret'),[]).length,1);
 assert.equal(u.remember([],n).length,0);
 let source='all'; do {source=u.cycle(source,true);assert.notEqual(source,'notifications')}while(source!=='all');
 assert.equal(u.cycle('notifications',true),'all');
});
test('notification context permits opening only when available and confirms deletion',()=>{
 const n={kind:'notification',id:'[1,100]'};
 assert.deepEqual(ids(c.actions(n,false)),['notification-copy','notification-forget']);
 assert.deepEqual(ids(c.actions({...n,opens:true},false)),['primary','notification-copy','notification-forget']);
 assert.equal(c.actions(n,false)[1].destructive,true);
});
test('window and workspace context actions are capability-gated',()=>{
 const win={kind:'window',id:'0x1',windowActions:true};
 assert.deepEqual(ids(c.actions(win,false)),['primary','copy-name','minimize-window','float-window','close-window']);
 assert.deepEqual(ids(c.actions({...win,minimized:true},false)),['primary','copy-name','restore-window','close-window']);
 const ws={kind:'workspace',id:'2',canMove:true,moveAddress:'0x1'};
 assert.equal(c.choose([ws],c.identity(ws),'move-window',false).action.target,'0x1');
 assert.ok(!ids(c.actions({...ws,canMove:false},false)).includes('move-window'));
});
test('media capabilities expose only supported transport operations',()=>{
 const m={kind:'panel',id:'now-playing',mediaKey:'player-track',canToggle:true,playing:true,canNext:true};
 assert.deepEqual(ids(c.actions(m,false)),['primary','media-toggle','media-next','media-copy','copy-name']);
 assert.equal(c.actions(m,false)[1].label,'Pause');
 assert.equal(c.actions({...m,playing:false},false)[1].label,'Play');
});
test('native surface integrations reuse exact targets and existing services',()=>{
 const dock=read('dock/DockMenu.qml'), launcher=read('bar/island/LauncherPanel.qml');
 assert.match(dock,/Actions\.exact\(Actions\.dockRows\(target\), id\)/);
 assert.match(dock,/Confirmation\.request\(\{id:key/);
 assert.match(dock,/flickable: list/);
 assert.match(read('dock/Dock.qml'),/WlrKeyboardFocus\.OnDemand/);
 assert.match(launcher,/root\.contextMediaKey !== LauncherService\.mediaKey\(\)/);
 assert.match(launcher,/root\.contextMoveAddress !== HyprlandService\.focusedAddress/);
 assert.match(launcher,/SurfaceActions\.notificationTarget\(NotificationService\.history, entry\.id\)/);
 for(const f of ['bar/widgets/WorkspacesWidget.qml','bar/island/MediaPanel.qml','bar/island/controls/NotificationList.qml']) assert.match(read(f),/ModuleService\.contextRequested/);
 assert.match(read('bar/Bar.qml'),/if \(root\.live && !LockService\.locked\)/);
});
test('persisted notifications cannot dismiss a different live toast with reused id',()=>{
 const service=read('services/NotificationService.qml');
 assert.match(service,/const wasCurrent = open !== null && root.current === open/);
 assert.match(service,/if \(wasCurrent && root.current === open\)/);
});
