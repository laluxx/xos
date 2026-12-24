const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const read = p => fs.readFileSync(path.join(__dirname,'..',p),'utf8');
const plain = v => JSON.parse(JSON.stringify(v));
function context(file, vars={}) { const sandbox=vm.createContext(vars); vm.runInContext(read(file),sandbox); return sandbox; }

// Execute the actual QML function body after removing its type annotations.
// This tests duplicate dispatch and preservation, not compositor timing.
test('native and IPC launcher opens preserve typed input on duplicate dispatch', () => {
    const source=read('bar/widgets/DynamicIsland.qml');
    const body=source.slice(source.indexOf('    function openLauncherMode('),source.indexOf('    function openDefaultLauncher(')).replace('mode: string): bool','mode)');
    const state={openPanel:''}; const jobs=[]; let opens=0, focus=0;
    const service={modes:[{id:'apps'},{id:'windows'}],modeFor:q=>({id:q.startsWith('@')?'windows':'apps'}),inMode(m){return this.modeFor(this.query).id===m},queryForMode:m=>m==='windows'?'@':'',query:'',helpOpen:false,contextOpen:false};
    const superState={superAt:100}; const lock={locked:false};
    const scope=vm.createContext({islandState:state, LauncherService:service, HyprlandService:superState, LockService:lock, SettingsService:{launcherPrefix:m=>m==='windows'?'@':'',clipboardHistory:true}, Qt:{callLater:f=>jobs.push(f)},root:{open:panel=>{opens++;state.openPanel=panel},focusPanelEntry:()=>focus++}});
    vm.runInContext(body,scope);
    assert.equal(scope.openLauncherMode('apps'),true); assert.equal(superState.superAt,-1);
    service.query='firefox';
    for (let i=0;i<20;i++) assert.equal(scope.openLauncherMode('apps'),true);
    assert.equal(service.query,'firefox'); assert.equal(opens,1); assert.equal(focus,20);
    jobs.splice(0).forEach(f=>f()); assert.equal(focus,21);
    assert.equal(scope.openLauncherMode('windows'),true); assert.equal(service.query,'@');
    lock.locked=true; assert.equal(scope.openLauncherMode('apps'),false);
    state.openPanel=''; jobs.splice(0).forEach(f=>f()); assert.equal(focus,21);
});
test('Super tap only consumes a matched press, never toggles the launcher closed', () => {
    const source=read('shell.qml');
    const start=source.indexOf('            const pressed = HyprlandService.superAt');
    const end=source.indexOf('\n        }',start);
    const action=source.slice(start,end);
    let opens=0; const state={superAt:0}; const settings={superTapLauncher:true};
    const ctx=vm.createContext({HyprlandService:state, SettingsService:settings, Date:{now:()=>1000}, root:{tapMinimum:40,tapLimit:600,island:{openDefaultLauncher:()=>{opens++}}}});
    for (const [pressed,enabled,expected] of [[0,true,0],[-1,true,0],[999,true,0],[900,true,1],[900,false,1],[300,true,1]]) {
        state.superAt=pressed;settings.superTapLauncher=enabled;vm.runInContext(`{${action}}`,ctx);assert.equal(opens,expected);assert.equal(state.superAt,-1);
    }
    assert.match(source,/superAtClear.stop\(\)\s+HyprlandService.superAt = Date.now\(\)/);
    assert.match(read('bar/Bar.qml'),/keyboardFocus: root.holdsKeyboard \? WlrKeyboardFocus.OnDemand : WlrKeyboardFocus.None/);
    assert.doesNotMatch(read('bar/Bar.qml'),/WlrKeyboardFocus.Exclusive/);
    assert.match(read('bar/widgets/DynamicIsland.qml'),/if \(activeFocus && islandState.openPanel === "launcher"\)/);
});
test('operation operands are immutable and changed paths are removed from selection',()=>{
    const W=context('components/FileWorkspace.js');
    const row={path:'/a/f',operationIdentity:['1','2','3','4','5']};
    const captured=W.operands([row],[row.path]);
    assert.deepEqual(plain(captured),[{path:row.path,identity:row.operationIdentity}]);
    row.operationIdentity[1]='99';
    assert.equal(captured[0].identity[1],'2');
    assert.equal(W.sameOperands(captured,W.operands([row],[row.path])),false);
    assert.deepEqual(plain(W.retainOperands([row],captured)),[]);
    assert.equal(W.operands([row,row],[row.path]),null);
    assert.equal(W.operands([row],[row.path,row.path]),null);
    assert.equal(W.operands([row],['/unknown']),null);
});
test('launcher rail and keyboard actions share a single mode switch and measured chrome',()=>{
    const panel=read('bar/island/LauncherPanel.qml');
    assert.match(panel,/onClicked: root.switchMode\(modelData\)/);
    assert.match(panel,/root.switchMode\(id.slice\(5\)\)/);
    assert.match(read('services/LauncherService.qml'),/root.modeStripHeight \+ root.gap/);
    assert.match(panel,/entryFocused: searchField.activeFocus/);
    const K=context('components/Keymap.js');
    const qt={Key_T:84,Key_J:74,ControlModifier:1,AltModifier:2,NoModifier:0};
    for(const [key,id] of [[84,'terminal'],[74,'keys']]) {
        assert.equal(K.match(K.layout('launcher',{}),{key,modifiers:1},qt).id,id);
        assert.equal(K.match(K.layout('launcher',{}),{key,modifiers:1,isAutoRepeat:true},qt).run,false);
        assert.equal(K.match(K.layout('context',{}),{key,modifiers:1},qt),null);
    }
});
test('new workspace bindings resolve to the exact executable keys actions',()=>{
    const A=context('components/ShortcutActions.js');
    for(const [label,action,suffix] of [['Notes workspace','notes','toggle notes'],['Pomodoro workspace','pomodoro','open pomodoro'],['Control workspace','controls','toggle controls'],['Universal search','search-universal','search universal'],['Window search','search-windows','search windows']]) {
        const row={description:`Quickshell · ${label} (direct IPC)`,dispatcher:'exec',arg:`qs ipc call panel ${suffix}`};
        assert.deepEqual(plain(A.plan(row,[],[row])),{kind:'shell',action});
        assert.equal(A.plan({...row,arg:'wrong'},[],[{...row,arg:'wrong'}]).reason,'Different command');
    }
});
test('file prompts pin operands and Escape cancels locally; paste does not rebind identities',()=>{
    const panel=read('bar/island/FilesPanel.qml'), service=read('services/IslandFilesService.qml');
    assert.match(panel,/promptOperands.map\(row => row.path\), nameField.text, promptOperands/);
    assert.match(panel,/if \(root.promptAction\) \{ root.dismissPrompt\(\); event.accepted = true/);
    assert.match(service,/action === "paste" \? clipboard : Workspace.operands/);
    assert.match(service,/Workspace.sameOperands\(captured, expected\)/);
    const P=require('../components/FilePreview.js');
    assert.notEqual(P.role({name:'a.png'}),P.role({name:'a.js'}));
    assert.notEqual(P.role({directory:true}),P.role({symlink:true}));
});
