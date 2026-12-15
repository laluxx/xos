const test = require('node:test');
const assert = require('node:assert/strict');
const R = require('../components/ReaderPolicy.js');
const fs = require('node:fs');
const path = require('node:path');
const read = name => fs.readFileSync(path.join(__dirname,'..',name),'utf8');
test('literal find uses rendered UTF-16 offsets and never treats punctuation as regex', () => {
    assert.deepEqual(R.matches('😀 a.b A.B axb','a.b',false).ranges, [[3,6],[7,10]]);
    assert.deepEqual(R.matches('😀 a.b A.B axb','a.b',true).ranges, [[3,6]]);
    for (const ch of ['[',']','*','\\','(',')','?','$']) assert.equal(R.matches(ch,ch,false).ranges.length,1);
    assert.deepEqual(R.matches('x','',false).ranges,[]);
    assert.equal(R.matches('x','x'.repeat(257),false).ranges.length,0);
});
test('find remains bounded and cycles in both directions', () => {
    const result = R.matches('a'.repeat(2001),'a',false);
    assert.equal(result.ranges.length,2000); assert.equal(result.limited,true);
    assert.equal(R.matches('a'.repeat(2000),'a',false).limited,false);
    assert.equal(R.step(-1,3,1),0); assert.equal(R.step(-1,3,-1),2);
    assert.equal(R.step(2,3,1),0); assert.equal(R.step(0,3,-1),2); assert.equal(R.step(0,0,1),-1);
});
test('document reveal scrolls only when needed and clamps to visible bounds', () => {
    assert.equal(R.reveal(100,1000,200,150,170,12),100);
    assert.equal(R.reveal(100,1000,200,90,110,12),78);
    assert.equal(R.reveal(100,1000,200,310,330,12),142);
    assert.equal(R.reveal(500,1000,200,990,1000,12),800);
    assert.equal(R.position(-12,100,200),0); assert.equal(R.atEnd(790,1000,200),true);
    assert.equal(R.atEnd(600,1000,200),false);
});
test('all island document and log consumers use the single reader', () => {
    for (const panel of ['ChangelogPanel','ReloadLogPanel','CommandPanel']) {
        const source = read(`bar/island/${panel}.qml`);
        assert.match(source,/IslandReader\s*\{/);
        assert.doesNotMatch(source,/Text(?:Edit|Area)\s*\{/);
    }
});

test('archived notes use a demand-loaded reader and reading preferences are discoverable', () => {
    const notes = read('bar/island/NotesPanel.qml');
    assert.match(notes,/active: sheet.archived; visible: active/);
    assert.match(notes,/sourceComponent: IslandReader/);
    const catalogue = read('components/SettingsSearch.js'), settings = read('settings/IslandUtilitySettings.qml');
    for (const id of ['reader-log-size','reader-follow-tail']) {
        assert.ok(catalogue.includes(id)); assert.ok(settings.includes(`setting:${id}`));
    }
});
