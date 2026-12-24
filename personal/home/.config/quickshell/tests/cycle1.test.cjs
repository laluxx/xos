const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');
const path = require('node:path');

const root = path.join(__dirname, '..');
const read = file => fs.readFileSync(path.join(root, file), 'utf8');
function load(file) {
    const context = vm.createContext({});
    vm.runInContext(read(file), context, { filename: file });
    return context;
}
const menu = load('components/MenuKeys.js');
const artwork = load('components/ArtworkState.js');
const qt = { ControlModifier: 4, ShiftModifier: 1, Key_N: 78, Key_P: 80, Key_F: 70, Key_B: 66 };
const slot = (requested = '', ready = false, failed = false) => ({ requested, ready, failed });

for (const [key, direction] of [['N','down'], ['P','up'], ['F','right'], ['B','left']]) {
    test(`Ctrl+${key} dispatches only ${direction}`, () => {
        let calls = 0;
        const event = { key: qt[`Key_${key}`], modifiers: qt.ControlModifier, accepted: false };
        assert.equal(menu.handle(event, qt, { [direction]: () => calls++ }), true);
        assert.equal(event.accepted, true);
        assert.equal(calls, 1);
        for (const modifiers of [0, qt.ShiftModifier, 5, 8, 16]) {
            const other = { ...event, modifiers, accepted: false };
            assert.equal(menu.handle(other, qt, { [direction]: () => calls++ }), false);
            assert.equal(other.accepted, false);
        }
        assert.equal(calls, 1);
    });
}
test('unimplemented direction is not swallowed', () => {
    const event = {key: qt.Key_N, modifiers: 4, accepted: false};
    assert.equal(menu.handle(event, qt, {left: () => assert.fail()}), false);
    assert.equal(event.accepted, false);
});

const cases = [
    ['initial empty', '', '', slot(), slot(), false, 'discard'],
    ['initial artwork', 'A', '', slot(), slot(), false, 'load'],
    ['loading preserves old cover', 'B', '', slot('A',true), slot('B'), false, 'wait'],
    ['ready cover crossfades', 'B', '', slot('A',true), slot('B',true), false, 'fade-in'],
    ['same album does not animate', 'A', '', slot('A',true), slot(), false, 'discard'],
    ['stale pending image replaced', 'C', '', slot('A',true), slot('B',true), false, 'load'],
    ['new request waits for active fade', 'C', '', slot('A',true), slot('B',true), true, 'wait'],
    ['latest request after fade', 'C', '', slot('B',true), slot(), false, 'load'],
    ['return to current discards pending image', 'A', '', slot('A',true), slot('B'), false, 'discard'],
    ['stop fades to base wallpaper', '', '', slot('A',true), slot('B'), false, 'fade-out'],
    ['decode error recorded', 'B', '', slot('A',true), slot('B',false,true), false, 'fail'],
    ['failed URL fades to base, no retry loop', 'B', 'B', slot('A',true), slot('B',false,true), false, 'fade-out'],
    ['failed initial URL clears', 'B', 'B', slot(), slot('B',false,true), false, 'discard'],
    ['new URL recovers after error', 'C', 'B', slot(), slot(), false, 'load'],
    ['disable waits for in-flight fade', '', '', slot('A',true), slot('B',true), true, 'wait'],
];
for (const [name, ...args] of cases) {
    const expected = args.pop();
    test(name, () => assert.equal(artwork.plan(...args), expected));
}

test('wallpaper settings are registered and consumed by both desktop and preview', () => {
    const settings = read('services/SettingsService.qml');
    const desktop = read('desktop/Desktop.qml');
    const studio = read('settings/MusicWallpaperSettings.qml');
    for (const key of ['musicWallpaper', 'musicWallpaperBlur', 'musicWallpaperSaturation', 'musicWallpaperBrightness', 'musicWallpaperDuration']) {
        assert.ok(settings.includes(`alias ${key}: config.${key}`));
        assert.ok(settings.match(new RegExp(`property (bool|real|int) ${key}:`)));
        assert.ok(desktop.includes(`SettingsService.${key}`));
        assert.ok(studio.includes(`SettingsService.${key}`));
    }
    assert.match(desktop, /visible: !root\.editing/);
    assert.match(desktop, /MediaService\.spotifyArtUrl/);
    assert.match(studio, /ArtworkBackdrop/);
    assert.match(read('settings/AppearanceSection.qml'), /MusicWallpaperSettings \{\}/);
});

test('native default launcher and explicit apps IPC share island', () => {
    assert.match(read('shell.qml'), /name: "launcher"\s+description: [^\n]+\s+onPressed: root\.runShellAction\("launcher"\)/);
    assert.match(read('shell.qml'), /case "launcher": \{\s+root\.island\?\.openDefaultLauncher\(\)/);
    assert.match(read('Commands.qml'), /function apps\(\): string \{\s+root\.island\?\.openLauncherMode\("apps"\)/);
    assert.match(read('bar/widgets/DynamicIsland.qml'), /function toggleApps\(\)/);
    assert.match(read('services/ShortcutService.qml'), /"Shell · Open the launcher": "SUPER \+ X"/);
    assert.match(read('services/ShortcutService.qml'), /"Session · Session menu": "SUPER \+ C"/);
});

test('session confirmation ignores autorepeat', () => {
    const source = read('bar/island/SessionPanel.qml');
    assert.match(source, /Keys\.onReturnPressed: event => \{ if \(!root\.helpOpen && !event\.isAutoRepeat\)/);
    assert.match(source, /Keys\.onEnterPressed: event => \{ if \(!root\.helpOpen && !event\.isAutoRepeat\)/);
    assert.match(source, /if \(!result\.run\) return/);
    assert.match(source, /onSelectedChanged:/);
});
