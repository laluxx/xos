const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const read = file => fs.readFileSync(path.join(__dirname,'..',file),'utf8');
const load = file => { const c = vm.createContext({}); vm.runInContext(read(file),c); return c; };
const P = load('components/PomodoroPolicy.js');
const K = load('components/TerminalKeys.js');
const S = load('components/SettingsSearch.js');
const plain = obj => JSON.parse(JSON.stringify(obj));

test('focus completion counts exactly once and long breaks occur at the configured round', () => {
    assert.deepEqual(plain(P.next('focus',0,4)), {phase:'break',completed:1});
    assert.deepEqual(plain(P.next('focus',3,4)), {phase:'long',completed:4});
    assert.deepEqual(plain(P.next('long',4,4)), {phase:'focus',completed:4});
    assert.equal(P.duration('focus',25,5,15),1500000);
    assert.equal(P.duration('break',25,5,15),300000);
    assert.equal(P.duration('long',25,5,15),900000);
});
test('checkpoint schema rejects invalid, nonfinite or incompatible values', () => {
    const v = {version:1,running:true,paused:false,pomodoro:true,phase:'focus',completed:0,endsAt:1000,duration:500,remaining:500,label:'Focus'};
    assert.equal(P.validSnapshot(v),true);
    for (const patch of [{version:2},{duration:Infinity},{completed:-1},{phase:'other'},{endsAt:-1},{label:42}])
        assert.equal(P.validSnapshot({...v,...patch}),false);
});
test('terminal translates input without executing or interpolating shell commands', () => {
    const qt = {ControlModifier:1, AltModifier:2, MetaModifier:4, Key_A:65, Key_Z:90, Key_C:67, Key_Up:100, Key_Return:101, Key_Escape:102};
    assert.equal(K.input({key:67,modifiers:1,text:'c'},qt),'\x03');
    assert.equal(K.input({key:100,modifiers:0,text:''},qt),'\x1b[A');
    assert.equal(K.input({key:101,modifiers:0,text:''},qt),'\r');
    assert.equal(K.input({key:102,modifiers:0,text:''},qt),'\x1b');
    assert.equal(K.input({key:65,modifiers:2,text:'a'},qt),'\x1ba');
    assert.equal(K.input({key:65,modifiers:4,text:'a'},qt),'');
});
test('every utility participates in settings discovery and island routing', () => {
    const island = read('bar/widgets/DynamicIsland.qml'), command = read('Commands.qml'), launcher = read('services/LauncherService.qml');
    const settings = read('settings/IslandUtilitySettings.qml');
    for (const id of ['terminal','files','changelog']) {
        assert.ok(island.includes(id+':')); assert.ok(command.includes('"'+id+'"')); assert.ok(launcher.includes('id:"'+id+'"'));
        for (const suffix of ['width','height']) {
            const target = id+'-'+suffix;
            assert.equal(S.destination(target).tab,'utilities');
            assert.ok(settings.includes('setting:'+target));
        }
    }
});
test('file browsing gates stale publication and picker results on lifecycle', () => {
    const q = read('services/IslandFilesService.qml');
    assert.match(q,/root.launched !== root.generation/);
    assert.match(q,/if \(picking\) cancel\(\)/);
    assert.match(q,/LockService.locked/);
    assert.match(q,/root.ticket = ""; root.result = null/);
});
