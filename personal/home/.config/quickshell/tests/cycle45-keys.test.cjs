const test = require('node:test'), assert = require('node:assert/strict');
const fs = require('node:fs'), path = require('node:path'), vm = require('node:vm');
const read = f => fs.readFileSync(path.join(__dirname, '..', f), 'utf8');
const k = vm.createContext({}); vm.runInContext(read('components/Keymap.js'), k);
const rows = [{heading:true}, {id:'a'}, {id:'b'}, {heading:true}, {id:'c'}];
const qt = {ControlModifier:1, AltModifier:2, NoModifier:0, Key_N:1, Key_P:2, Key_V:3, Key_H:4, Key_G:5};
test('help moves even when the viewport fits; skips headings and clamps at edges', () => {
    let at = -1; for (const expected of [1,2,4,4]) { at = k.guideStep(rows, at, 1); assert.equal(at, expected); }
    for (const expected of [2,1,1]) { at = k.guideStep(rows, at, -1); assert.equal(at, expected); }
    assert.equal(k.guideStep(rows, -1, -1), 4);
    assert.equal(k.guideStep([{heading:true}], -1, 1), -1);
    assert.equal(k.guideStep([], -1, 1), -1);
});
test('Emacs help movement repeats but dismissal does not', () => {
    for (const [key, modifiers, expected] of [[1,1,'down'],[2,1,'up'],[3,1,'page-down'],[3,2,'page-up']]) {
        const result = k.match(k.layout('help'), {key,modifiers,isAutoRepeat:true}, qt);
        assert.equal(result.id, expected); assert.equal(result.run, true);
    }
    assert.equal(k.match(k.layout('help'), {key:4,modifiers:1,isAutoRepeat:true}, qt).run, false);
});
test('guide acquires local focus and overrides competing keyboard shortcuts', () => {
    const guide = read('components/KeyGuide.qml');
    assert.match(guide, /function focusGuide\(\): void \{ root.forceActiveFocus/);
    assert.match(guide, /Keys.onShortcutOverride/);
    assert.match(guide, /Keymap.guideStep\(root.rows, root.currentRow, delta\)/);
    for (const file of ['bar/island/LauncherPanel.qml','bar/island/KeysPanel.qml','bar/island/SessionPanel.qml','settings/SettingsPanel.qml','dock/DockMenu.qml']) {
        const source = read(file); assert.match(source, /item.dismissed.connect\(root.toggleHelp\)\s+item.focusGuide\(\)/);
        assert.match(source, /root.helpOpen && keyGuide.item\) keyGuide.item.focusGuide\(\)/);
    }
});
test('Emacs navigation extends file list, changelog, read-only reader and keys overview', () => {
    assert.match(read('bar/island/FilesPanel.qml'), /MenuKeys.handle\(event, Qt, \{down: \(\) => root.moveFile\(1, false\)/);
    assert.match(read('bar/island/FilesPanel.qml'), /search.inputMethodComposing/);
    assert.match(read('bar/island/ChangelogPanel.qml'), /MenuKeys.handle\(event, Qt, \{down: \(\) => root.moveVisible\(1\)/);
    assert.match(read('components/IslandReader.qml'), /event.key === Qt.Key_N \|\| event.key === Qt.Key_P/);
    assert.match(read('bar/island/KeysWindow.qml'), /root.scrollCards\(event.key === Qt.Key_P/);
});
