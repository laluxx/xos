const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const {test} = require('node:test');
const components = path.join(__dirname, '../personal/home/.config/quickshell/components');
function load(name) {
    const context = vm.createContext({});
    vm.runInContext(fs.readFileSync(path.join(components, name), 'utf8'), context);
    return context;
}
const preview = load('LauncherPreview.js');
const wallpaper = load('WallpaperSelection.js');

test('left row icons appear only without a visible preview and respect the icon setting', () => {
    for (const [width, height, enabled, expected] of [
        [900, 400, false, true], [900, 400, true, false],
        [600, 400, true, false], [600, 180, true, true],
        [200, 400, true, true],
    ]) {
        const geometry = preview.layout(width, height, enabled);
        assert.equal(preview.showRowIcons(true, geometry), expected);
        assert.equal(preview.showRowIcons(false, geometry), false);
    }
});

test('wallpapers cycle both ways, wrap and preserve the original collection', () => {
    const entries = Object.freeze([
        Object.freeze({path: 'a.jpg'}), Object.freeze({path: 'b.mp4'}),
        Object.freeze({path: 'c.png'}),
    ]);
    for (const [current, direction, expected] of [
        ['a.jpg', 1, 1], ['c.png', 1, 0], ['a.jpg', -1, 2],
        ['b.mp4', -1, 0], ['missing', 1, 0], ['missing', -1, 2],
    ]) assert.equal(wallpaper.adjacentEntry(entries, current, direction), entries[expected]);
    assert.equal(wallpaper.adjacentEntry([], '', -1), null);
    assert.equal(wallpaper.adjacentEntry([entries[0]], 'a.jpg', 1), null);
    assert.equal(wallpaper.adjacentEntry(entries, 'a.jpg', 0), null);
});
