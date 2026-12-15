const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const read = name => fs.readFileSync(path.join(__dirname, '..', name), 'utf8');
function load(name) { const ctx = vm.createContext({}); vm.runInContext(read('components/'+name+'.js'), ctx); return ctx; }
const actions = load('ShortcutActions'), selection = load('ShortcutSelection');
const plain = x => JSON.parse(JSON.stringify(x));
const catalogue = [{name:'launcher',description:'Shell · Open the launcher'},{name:'superTap',description:'Shell · Tap Super'}];
const base = {description:catalogue[0].description, key:'X', modmask:64, dispatcher:'__lua', arg:'123'};
const plan = (bind, all=[bind]) => plain(actions.plan(bind,catalogue,all));
test('known Lua binding resolves to the shared shell action',()=> assert.deepEqual(plan(base),{kind:'shell',action:'launcher'}));
test('opaque unknown Lua action stays unavailable',()=> assert.equal(plan({...base,description:'Custom: editor'}).reason,'Lua callback is not exposed'));
test('known global requires the matching action name',()=>{
    assert.equal(plan({...base,dispatcher:'global',arg:'quickshell:launcher'}).action,'launcher');
    assert.equal(plan({...base,dispatcher:'global',arg:'quickshell:session'}).reason,'Different global action');
});
test('direct runtime bindings select the same authoritative actions',()=>{
    assert.equal(plan({...base,description:'Quickshell · Applications (direct IPC)'}).action,'launcher');
    assert.equal(plan({...base,description:'Quickshell · Session (direct IPC)'}).action,'session');
    assert.equal(plan({...base,description:'Quickshell · Applications (direct IPC)',dispatcher:'exec',arg:'kitty'}).reason,'Different command');
});
test('duplicate identity and duplicate shell descriptions cannot execute',()=>{
    assert.equal(plan(base,[base,base]).reason,'Ambiguous binding');
    assert.equal(plan(base,[base,{...base,key:'Y'}]).reason,'Ambiguous shell action');
});
test('release, mouse, device-like gestures and submaps are refused',()=>{
    for (const fields of [{release:true},{mouse:true},{longPress:true},{long_press:true},{click:true},{drag:true},{device:"keyboard"},{key:'mouse:272'},{key:'switch:lid'}])
        assert.equal(plan({...base,...fields}).reason,'Requires physical input');
    assert.equal(plan({...base,submap:'resize'}).reason,'Requires its keymap');
    assert.equal(plan({...base,description:catalogue[1].description}).reason,'Use the original shortcut');
});
test('legacy command is preserved verbatim as one argv value and requires confirmation',()=>{
    const arg='kitty --title "a; b"';
    assert.deepEqual(plan({...base,description:'Custom: kitty',dispatcher:'exec',arg}),{kind:'legacy',args:['hyprctl','dispatch','exec',arg],confirm:true});
    assert.equal(plan({...base,dispatcher:'workspace',arg:'3'}).kind,'legacy');
    assert.ok(plan({...base,dispatcher:'killactive',arg:''}).reason);
    assert.ok(plan({...base,dispatcher:'workspace',arg:'3; exit'}).reason);
});
test('explicitly registered Lua action emits a restricted identifier only',()=>{
    const desc='Apps: Kitty [qs-action:kitty_1]';
    const bind={...base,description:desc};
    const result=plan(bind);
    assert.equal(result.kind,'registered'); assert.equal(result.confirm,true);
    assert.equal(result.args[2],'assert(_G.quickshell_actions, "action registry missing").run("kitty_1")');
    assert.equal(plan({...bind,description:'Apps [qs-action:x";exit]'}).reason,'Lua callback is not exposed');
    assert.equal(plan(bind,[bind,{...bind,key:'Y'}]).reason,'Ambiguous registered action');
});
test('identity is sensitive to actual command, chord and submap',()=>{
    for (const fields of [{arg:'456'},{key:'Y'},{modmask:65},{submap:'resize'},{release:true},{mouse:true}])
        assert.notEqual(actions.identity(base),actions.identity({...base,...fields}));
});
const rows=[{heading:true},{id:'a'},{id:'b'},{heading:true},{id:'c'}];
test('selection skips headings and wraps in both directions',()=>{
    assert.equal(actions.step(rows,'a',-1),'c'); assert.equal(actions.step(rows,'c',1),'a');
    assert.equal(actions.step(rows,'a',1),'b'); assert.equal(actions.step(rows,'',-1),'c');
    assert.equal(actions.step([{heading:true}],'a',1),'');
});
test('refresh preserves exact identity but changed search resets',()=>{
    assert.equal(actions.select(rows,'c',false),'c'); assert.equal(actions.select(rows,'c',true),'a');
    assert.equal(actions.select(rows,'missing',false),'a'); assert.equal(actions.select([],'a',false),'');
});
test('confirmation rejects rapid clicks, expiry and changed selection',()=>{
    const first=selection.request({id:'a',armed:0},'a',true,1000);
    assert.equal(first.run,false); assert.equal(first.state.armed,1000);
    assert.equal(selection.request(first.state,'a',true,1100).run,false);
    assert.equal(selection.request(first.state,'a',true,1250).run,true);
    assert.equal(selection.request(first.state,'a',true,4001).run,false);
    assert.equal(selection.request(first.state,'b',true,1300).run,false);
    assert.equal(selection.request(first.state,'a',false,1001).run,true);
});
test('activation chord is exact, with ordinary Enter also accepted',()=>{
    const qt={Key_K:75,Key_Return:13,Key_Enter:14,ControlModifier:4,NoModifier:0,KeypadModifier:8};
    assert.equal(actions.activation({key:75,modifiers:4},qt),true);
    assert.equal(actions.activation({key:75,modifiers:5},qt),false);
    assert.equal(actions.activation({key:13,modifiers:0},qt),true);
    assert.equal(actions.activation({key:14,modifiers:8},qt),true);
});
test('both browsers share executable rows while settings remains a rebind editor',()=>{
    const panel=read('bar/island/KeysPanel.qml'), window=read('bar/island/KeysWindow.qml'), service=read('services/ShortcutService.qml');
    assert.match(panel,/Actions\.activation\(event, Qt\)/); assert.match(panel,/!event\.isAutoRepeat/);
    assert.match(panel,/TapHandler/); assert.match(panel,/LauncherScrollBar/); assert.match(panel,/ListView/);
    assert.match(window,/source: "KeysPanel.qml"/); assert.match(window,/Overview/);
    assert.match(service,/Actions\.identity\(candidate\) === id/); assert.match(service,/LockService\.locked/);
    assert.doesNotMatch(read('settings/ShortcutRow.qml'),/ShortcutService\.invoke/);
});
test('each replayable catalogue action has one shared global implementation',()=>{
    const shell=read('shell.qml'), service=read('services/ShortcutService.qml');
    const entries=[...service.split('readonly property var catalogue:')[1].split('    ]')[0].matchAll(/\{ name: "(\w+)"/g)].map(x=>x[1]);
    for (const name of entries.filter(n=>!['superTap','workspaceNumber','capture','captureRegion','captureWindow','captureScreen','captureEdit','captureText','record','picker'].includes(n))) {
        assert.match(shell,new RegExp(`case "${name}":`));
        assert.match(shell,new RegExp(`name: "${name}"\\s+description: [^\\n]+\\s+onPressed: root\\.runShellAction\\("${name}"\\)`));
    }
});
