const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const root = path.join(__dirname, '..');
const read = f => fs.readFileSync(path.join(root,f),'utf8');
const nav = vm.createContext({});
vm.runInContext(read('components/LauncherNavigation.js'),nav);
const qt={ControlModifier:4,Key_K:75,Key_O:79};
test('context commands respect exact modifier and input composition',()=>{
    assert.equal(nav.command({key:75,modifiers:4},qt,false),'activate');
    assert.equal(nav.command({key:79,modifiers:4},qt,false),'pin');
    for (const modifiers of [0,1,2,5,6,8])
        assert.equal(nav.command({key:75,modifiers},qt,false),'');
    assert.equal(nav.command({key:79,modifiers:4},qt,true),'');
});
test('only a real selected desktop entry supports the pin operation',()=>{
    assert.equal(nav.pinTarget({kind:'app',id:'kitty.desktop'}),'kitty.desktop');
    for (const row of [null,{}, {kind:'clip',id:'a'}, {kind:'app',id:' '}, {kind:'app',id:42}])
        assert.equal(nav.pinTarget(row),'');
});
test('launcher reuses activation and authoritative dock pin action',()=>{
    const qml=read('bar/island/LauncherPanel.qml');
    assert.match(qml,/Keymap\.match\(root\.keyRows, event, Qt\)/);
    assert.match(qml,/if \(!result\.run\) return[\s\S]*?if \(id === "activate"\)[\s\S]*?root\.confirm/);
    assert.match(qml,/DockService\.togglePin\(root\.selectedPinTarget\)/);
    assert.match(qml,/DockService\.isPinned\(row\.modelData\.id\)/);
    assert.match(qml,/onClicked: root\.toggleSelectedPin\(\)/);
});
