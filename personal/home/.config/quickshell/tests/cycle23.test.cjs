const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const root = path.join(__dirname, '..');
const read = name => fs.readFileSync(path.join(root, name), 'utf8');
function load(file, names) {
    const c = vm.createContext({});
    vm.runInContext(read(file), c);
    return Object.fromEntries(names.map(n => [n, vm.runInContext(n, c)]));
}
const motion = load('theme/MotionTokens.js', ['roles','curves','spline','milliseconds','normalizedOverrides','editOverride','resolvedSpline','resolvedDuration']);
const morph = load('theme/MorphGeometry.js', ['phase','coordinate','distance','duration']);
const plain = x => JSON.parse(JSON.stringify(x));
const size = (width,height) => ({width,height});

test('every role inherits original timing and curves with absent overrides', () => {
    for (const role of Object.keys(motion.roles)) {
        for (const pace of [0,.25,1,2]) {
            assert.equal(motion.resolvedDuration(role,true,pace,140,{}),motion.milliseconds(role,pace));
            assert.equal(motion.resolvedDuration(role,false,pace,140,{}),pace ? 140 : 0);
        }
        assert.deepEqual(plain(motion.resolvedSpline(role,true,{})),plain(motion.spline(role)));
        assert.deepEqual(plain(motion.resolvedSpline(role,false,{})),[]);
    }
});
test('role overrides are sparse, isolated and removable', () => {
    let v = motion.editOverride({},'geometry','scale',50);
    v = motion.editOverride(v,'feedback','curve','standard');
    assert.deepEqual(plain(v),{geometry:{scale:50},feedback:{curve:'standard'}});
    assert.equal(motion.resolvedDuration('geometry',true,1,380,v),250);
    assert.equal(motion.resolvedDuration('feedback',true,1,140,v),200);
    assert.deepEqual(plain(motion.resolvedSpline('feedback',false,v)),plain(motion.curves.standard));
    assert.deepEqual(plain(motion.editOverride(v,'geometry','scale',null)),{feedback:{curve:'standard'}});
});
test('invalid or hostile override values cannot change the motion contract', () => {
    for (const v of [null,undefined,[],42,'x',{geometry:{scale:Infinity}},{geometry:{scale:-1}},{geometry:{curve:'__proto__'}},JSON.parse('{"__proto__":{"scale":0}}')]) {
        assert.deepEqual(plain(motion.normalizedOverrides(v)),{});
        assert.equal(motion.resolvedDuration('geometry',true,1,380,v),500);
    }
    assert.deepEqual(plain(motion.normalizedOverrides({geometry:{scale:75,curve:'standard',other:'bad'}})),{geometry:{scale:75,curve:'standard'}});
});
test('all role and curve combinations obey zero global motion and bounded durations', () => {
    let combinations=0;
    for (const role of Object.keys(motion.roles)) for (const curve of Object.keys(motion.curves))
        for (const scale of [0,25,50,100,150,200]) for (const pace of [0,.25,.5,1,2]) for (const caelestia of [false,true]) {
            const v={[role]:{scale,curve}};
            const duration=motion.resolvedDuration(role,caelestia,pace,380*pace,v);
            assert.ok(Number.isInteger(duration)&&duration>=0&&duration<=4000);
            if (!pace||!scale) assert.equal(duration,0);
            assert.deepEqual(plain(motion.resolvedSpline(role,caelestia,v)),plain(motion.curves[curve]));
            combinations++;
        }
    assert.equal(combinations,6480);
});
test('interrupted geometry is continuous and reaches exact endpoints', () => {
    let cases=0;
    for(const w of [32,100,600,980,1560]) for(const h of [32,180,400,614])
        for(const w2 of [48,340,720,900]) for(const h2 of [40,196,330,580]) for(const t of [0,.01,.2,.5,.8,.99,1]) {
            const a=size(w,h),b=size(w2,h2);
            const current=size(morph.coordinate(w,w2,t),morph.coordinate(h,h2,t));
            assert.equal(morph.coordinate(current.width,w,0),current.width);
            assert.equal(morph.coordinate(current.height,h,0),current.height);
            assert.equal(morph.coordinate(current.width,w,1),w);
            assert.equal(morph.coordinate(current.height,h,1),h);
            const time=morph.duration(current,a,a,b,500,true);
            assert.ok(time>=0&&time<=500);
            if(t===0) assert.equal(time,0);
            else assert.equal(time,Math.round(500*Math.max(.2,t)));
            cases++;
        }
    assert.equal(cases,2240);
});
test('geometry clamps overshoot without changing original decorative curves',()=>{
    for(const t of [-Infinity,-.5,0,1,1.2,Infinity,NaN]){
        const v=morph.coordinate(50,600,t);
        assert.ok(v>=50&&v<=600);
        assert.ok(morph.coordinate(600,50,t)>=50&&morph.coordinate(600,50,t)<=600);
    }
    assert.equal(morph.coordinate(42, 600, (2.3 + 1) - 2.3),600);
    assert.equal(morph.coordinate(42, 600, 1 - Number.EPSILON),600);
    assert.equal(morph.duration(size(100,100),size(200,200),size(50,50),size(100,100),0,true),0);
    assert.equal(morph.duration(size(100,100),size(200,200),size(50,50),size(100,100),500,false),500);
});
test('integration shares geometry phase and uses effective capture budget',()=>{
    const island=read('bar/widgets/DynamicIsland.qml');
    assert.match(island,/width: root\.animated \? root\.morphSegment\.shown\.width/);
    assert.match(island,/height: root\.animated \? root\.morphSegment\.shown\.height/);
    assert.doesNotMatch(island,/Behavior on (width|height)\s*\{/);
    assert.match(island,/const old = root\.morphSegment/);
    assert.match(island,/root\.morphSegment = Morph\.retarget\(old,target/);
    assert.match(read('theme/Theme.qml'),/durationIslandGone: root\.motionDuration\("geometry", root\.durationMorph\) \+ 40/);
    assert.match(read('services/LockService.qml'),/interval: Math\.max\(Theme\.durationMorph, Theme\.motionDuration\("geometry", Theme\.durationMorph\)\)/);
});
