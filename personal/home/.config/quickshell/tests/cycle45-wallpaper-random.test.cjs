const {test} = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

const source = fs.readFileSync(path.join(__dirname, '../components/WallpaperSelection.js'), 'utf8');
const selection = vm.createContext({});
vm.runInContext(source, selection);

test('random wallpaper selection excludes the current item and is deterministic at both ends', () => {
    const entries = [{path: 'one'}, {path: 'current'}, {path: 'three'}];
    assert.equal(selection.randomEntry(entries, 'current', 0).path, 'one');
    assert.equal(selection.randomEntry(entries, 'current', 0.999).path, 'three');
});

test('random wallpaper selection returns no candidate for empty or current-only collections', () => {
    assert.equal(selection.randomEntry([], '', 0.5), null);
    assert.equal(selection.randomEntry([{path: 'current'}], 'current', 0.5), null);
});
