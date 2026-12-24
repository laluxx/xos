const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const P = require('../components/FilePreview.js');
const A = vm.createContext({}); vm.runInContext(fs.readFileSync(path.join(__dirname, '..', 'components/ShortcutActions.js'), 'utf8'), A);
const read = p => fs.readFileSync(path.join(__dirname, '..', p), 'utf8');
const row = {path:'/tmp/sample', identity:['1','2','3','4','5'], directory:false, symlink:false};

test('preview identity is copied and must match a visible regular-file row', () => {
    const request = P.request(row,[row]);
    assert.deepEqual(request,{path:row.path,identity:row.identity});
    assert.notStrictEqual(request.identity,row.identity);
    assert.equal(P.current(row,[row],request),true);
    for (const changed of [{...row,symlink:true},{...row,directory:true},{...row,identity:null},{...row,identity:['1','2','4','4','5']},{...row,path:'/other'}])
        assert.equal(P.current(row,[changed],request),false);
    assert.equal(P.request(row,[]),null);
    assert.equal(P.request({...row,path:'relative'},[{...row,path:'relative'}]),null);
});
test('file type icons are presentation hints, not preview authorization', () => {
    assert.notEqual(P.icon({...row,name:'photo.png'}),P.icon({...row,name:'main.qml'}));
    assert.equal(P.icon({...row,name:'photo.png',directory:true}),P.icon({...row,name:'main.qml',directory:true}));
    assert.equal(P.request({...row,symlink:true},[{...row,symlink:true}]),null);
});
test('preview reply validation rejects unbounded or malformed results', () => {
    assert.equal(P.valid({kind:'text',text:'hello',truncated:false}),true);
    assert.equal(P.valid({kind:'text',text:'a'.repeat(131073),truncated:false}),false);
    assert.equal(P.valid({kind:'text',text:'hello'}),false);
    const image={kind:'image',png:'iVBORw0KGgo=',width:2000,height:1000,previewWidth:960,previewHeight:480};
    assert.equal(P.valid(image),true);
    for (const change of [{width:16000001},{previewWidth:961},{png:'<svg>'},{png:'A'.repeat(5592409)},{height:0}])
        assert.equal(P.valid({...image,...change}),false);
    assert.equal(P.valid({kind:'error',message:'x'.repeat(257)}),false);
});
test('deferred focus uses the entry editor and never steals an already focused child', () => {
    const spatial=vm.createContext({}); vm.runInContext(read('components/SpatialNavigation.js'),spatial);
    const jobs=[], calls=[];
    const content={activeFocus:true,children:[],focusEntry:()=>calls.push('editor'),forceActiveFocus:()=>calls.push('container')};
    const scope={generation:0,keyboardAllowed:true,activeFocus:true,contentRoot:content};
    const qt={callLater:fn=>jobs.push(fn)};
    spatial.scheduleFallback(scope,qt); spatial.scheduleFallback(scope,qt); jobs.splice(0).forEach(fn=>fn());
    assert.deepEqual(calls,['editor']);
    content.children=[{activeFocus:true}]; spatial.scheduleFallback(scope,qt); jobs.splice(0).forEach(fn=>fn());
    assert.deepEqual(calls,['editor']);
    content.children=[]; spatial.scheduleFallback(scope,qt); scope.keyboardAllowed=false; jobs.splice(0).forEach(fn=>fn());
    assert.deepEqual(calls,['editor']);
});
test('launcher focus ownership is independent of animation and consumes Super chords', () => {
    assert.match(read('bar/Bar.qml'), /root.holdsKeyboard \? WlrKeyboardFocus.OnDemand : WlrKeyboardFocus.None/);
    const island=read('bar/widgets/DynamicIsland.qml');
    assert.match(island,/enabled: root.keyboardAllowed && active && \(islandState.openPanel === "launcher" \|\| root.panelTrack.value > 0.08\)/);
    assert.match(island,/function toggleApps\(\): void \{\s*if \(LockService.locked\) return\s*if \(HyprlandService.superAt > 0\) HyprlandService.superAt = -1/);
    assert.match(read('bar/island/LauncherPanel.qml'),/function focusEntry\(\): void \{[\s\S]*?else searchField.forceActiveFocus\(/);
});
test('workspace bindings are executable from Keys with exact command identities', () => {
    for (const [label,action,suffix] of [['Launcher search','launcherOpen','launch'],['File workspace','islandFiles','open files'],['Keyboard workspace','keys','toggle keys'],['Board workspace','board','toggle board']]) {
        const row={description:`Quickshell · ${label} (direct IPC)`,dispatcher:'exec',arg:`qs ipc call panel ${suffix}`};
        assert.deepEqual(JSON.parse(JSON.stringify(A.plan(row,[],[row]))),{kind:'shell',action});
        const wrong={...row,arg:'other'}; assert.equal(A.plan(wrong,[],[wrong]).reason,'Different command');
    }
});

test('launcher semantic ink is consistent and meets contrast on representative light and dark surfaces', () => {
    const V = require('../components/LauncherVisual.js');
    assert.equal(V.role('mode','calculate',''),'green');
    assert.equal(V.role('calculation','',''),'green');
    assert.equal(V.role('window','',''),'blue');
    assert.equal(V.role('clip','',''),'violet');
    assert.equal(V.role('panel','now-playing',''),'media');
    assert.equal(V.role('panel','files',''),'teal');
    assert.equal(V.role('app','',''),'accent');
    const dark={r:.07,g:.07,b:.07}, light={r:.96,g:.96,b:.96};
    for (const base of [{r:.04,g:.52,b:1},{r:.69,g:.53,b:.98},{r:1,g:.84,b:.04},{r:.24,g:.76,b:.69}]) {
        assert.ok(V.contrast(V.ink(base,dark,light),dark)>=4.5);
        assert.ok(V.contrast(V.ink(base,light,dark),light)>=4.5);
    }
});
test('launcher Files action is discoverable in the real local keymap and dispatch path', () => {
    const K=vm.createContext({}); vm.runInContext(read('components/Keymap.js'),K);
    const qt={Key_E:69, ControlModifier:1, AltModifier:2, NoModifier:0};
    const keys=K.layout('launcher',{});
    assert.equal(K.match(keys,{key:69,modifiers:1},qt).id,'files');
    assert.equal(K.match(keys,{key:69,modifiers:1,isAutoRepeat:true},qt).run,false);
    assert.equal(K.match(K.layout('context',{}),{key:69,modifiers:1},qt),null);
    const panel=read('bar/island/LauncherPanel.qml');
    assert.match(panel,/id === "files"\) root.panelRequested\("files"\)/);
    assert.match(panel,/onClicked: root.panelRequested\("files"\)/);
    assert.match(panel,/searchField.activeFocus \? Qt.alpha\(root.modeInk/);
    assert.match(panel,/row.modelData.appIcon/);
});
