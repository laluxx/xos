const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const root = path.join(__dirname, '..');
const read = file => fs.readFileSync(path.join(root, file), 'utf8');
function load(file, names) {
    const context = vm.createContext({});
    vm.runInContext(read(file), context, {filename: file});
    return Object.fromEntries(names.map(name => [name, vm.runInContext(name, context)]));
}
const plain = value => JSON.parse(JSON.stringify(value));
const m = load('theme/MotionTokens.js', ['curves','durations','roles','spline','milliseconds']);
const reference = read('tests/fixtures/caelestia/config/AppearanceConfig.qml');
for (const match of reference.matchAll(/property list<real> (\w+): (\[[^\n]+\])/g)) {
    test(`Caelestia spline ${match[1]} is exact`, () => {
        assert.equal(plain(m.curves[match[1]]).length % 6, 0);
        // Input is the checked-in reference; accept only numeric literals and arithmetic.
        assert.match(match[2], /^[\d.,\s/\[\]-]+$/);
        assert.deepEqual(plain(m.curves[match[1]]), plain(vm.runInNewContext(match[2])));
    });
}
const durationRef = reference.split('component AnimDurations:')[1].split('component Anim:')[0];
for (const match of durationRef.matchAll(/property int (\w+): (\d+) \* scale/g)) {
    test(`Caelestia duration ${match[1]} is exact`, () => assert.equal(m.durations[match[1]], +match[2]));
}
// Sample the cubic in parameter space. For bounded roles, all control point
// ordinates must remain in [0,1]; the convex hull then bounds the entire curve.
for (const [name, role] of Object.entries(m.roles)) {
    test(`motion role ${name} references valid, finite tokens`, () => {
        const c = m.spline(name);
        assert.ok(c.every(Number.isFinite));
        assert.deepEqual(plain(c.slice(-2)), [1,1]);
        assert.ok(m.durations[role.duration] > 0);
        assert.equal(m.milliseconds(name,0),0);
        assert.equal(m.milliseconds(name,0.5),m.durations[role.duration]/2);
        assert.equal(m.milliseconds(name,2),m.durations[role.duration]*2);
        if (!name.startsWith('spatial')) assert.ok(c.filter((_,i)=>i%2).every(y=>y>=0&&y<=1));
    });
}
test('expressive spatial roles preserve overshoot', () => {
    for (const name of ['spatial','spatialLarge']) {
        const c=m.spline(name);
        const values=Array.from({length:1001},(_,i)=>{const t=i/1000;return 3*(1-t)**2*t*c[1]+3*(1-t)*t*t*c[3]+t**3;});
        assert.ok(Math.max(...values)>1, `${name} must overshoot`);
    }
});
test('invalid role and pace are safe', () => {
    assert.deepEqual(plain(m.spline('__proto__')),plain(m.curves.standard));
    assert.equal(m.milliseconds('unknown',NaN),400);
    assert.equal(m.milliseconds('unknown',-1),0);
});
const w = load('components/WorkspaceNavigation.js',['bounds','group','step','wheel']);
for (const [id,base,max,per,expected] of [[1,0,10,false,{first:1,last:10}],[15,10,10,true,{first:11,last:20}],[25,10,10,true,{first:21,last:30}],[13,0,10,false,{first:1,last:13}]]) {
    test(`workspace bounds ${id}/${base}`,()=>assert.deepEqual(plain(w.bounds(id,base,max,per)),expected));
}
test('workspace groups preserve real IDs and partial tail',()=>{
    assert.deepEqual(plain(w.group(19,{first:11,last:20},4)),[19,20]);
    assert.deepEqual(plain(w.group(15,{first:11,last:20},4)),[15,16,17,18]);
});
test('workspace scroll clamps',()=>{ assert.equal(w.step(11,-5,{first:11,last:20}),11);assert.equal(w.step(20,2,{first:11,last:20}),20); });
test('workspace touchpad accumulates and reverses independently of wheel',()=>{
    let s=w.wheel({kind:'',remainder:0},24,0); assert.equal(s.steps,0);
    s=w.wheel(s,24,0); assert.equal(s.steps,-1);
    s=w.wheel(s,-20,0); assert.equal(s.remainder,-20);
    s=w.wheel(s,0,120); assert.equal(s.steps,-1); assert.equal(s.remainder,0);
    s=w.wheel(s,0,-240); assert.equal(s.steps,2);
});
const c=load('components/SessionConfirmation.js',['request','minimumMs','maximumMs']);
const destructive={id:'shutdown',destructive:true};
for (const [label,action,armed,at,now,result] of [
    ['ordinary action',{id:'lock',destructive:false},'',0,0,'run'],
    ['first destructive',destructive,'',0,1000,'arm'],
    ['bounce',destructive,'shutdown',1000,1100,'wait'],
    ['confirmation',destructive,'shutdown',1000,1250,'run'],
    ['expired',destructive,'shutdown',1000,4000,'arm'],
    ['different action',destructive,'reboot',1000,1400,'arm'],
    ['clock moved backwards',destructive,'shutdown',1000,999,'arm'],
    ['no action',null,'',0,0,'ignore'],
]) test(`session ${label}`,()=>assert.equal(c.request(action,armed,at,now),result));
test('motion primitives share policy; island preview uses same geometry timing',()=>{
    for (const name of ['MotionNumber','MotionColor']) {
        const s=read(`theme/${name}.qml`);
        assert.match(s,/Theme\.motionType\(root\.motionRole, root\.legacyEasing\)/);
        assert.match(s,/Theme\.motionSpline\(root\.motionRole\)/);
        assert.match(read('qmldir'),new RegExp(`${name}\\s+1\\.0`));
    }
    assert.match(read('components/IslandMotionPreview.qml'),/Theme\.previewSpline/);
    assert.match(read('theme/Theme.qml'),/MotionTokens\.spline\("geometry"\)/);
});
test('workspace preference and session cancellation are wired',()=>{
    assert.match(read('bar/widgets/WorkspacesWidget.qml'),/motionRole: "workspace"/);
    assert.match(read('bar/widgets/WorkspacesWidget.qml'),/onWheel: event => root\.scroll\(event\)/);
    assert.match(read('bar/island/SessionPanel.qml'),/onActiveFocusChanged: if \(!activeFocus\) root\.clearConfirmation\(\)/);
    assert.match(read('bar/widgets/DynamicIsland.qml'),/FocusScope\s*\{\s*id: panelScope/);
    assert.match(read('components/PanelFocus.qml'),/MenuKeys\.dismiss/);
});
