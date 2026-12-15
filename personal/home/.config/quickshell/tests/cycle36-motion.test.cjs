const test=require('node:test'),assert=require('node:assert/strict');
const M=require('../theme/MorphGeometry.js'), P=require('../components/IslandMotion.js');
const size=(width,height)=>({width,height});
const close=(a,b,tolerance=1e-6)=>assert.ok(Math.abs(a-b)<tolerance,`${a} != ${b}`);
test('same destination retargets only on configuration changes, preserving feasible velocity',()=>{
    let state=M.retarget(M.stationary(size(100,40)),size(800,500),500,[],'Linear');
    state=M.tick(state,100);
    assert.strictEqual(M.retarget(state,state.to,500,[],'Linear'),state);
    const change=M.retarget(state,state.to,250,[],'OutQuint');
    assert.strictEqual(change.shown,state.shown);
    close(change.velocity.width,state.velocity.width);
    assert.equal(change.pending,true);
    assert.deepEqual(M.tick(change,500).shown,size(800,500));
    const reduced=M.retarget(change,change.to,0,[],'Linear');
    assert.equal(reduced.pending,false); assert.deepEqual(reduced.shown,size(800,500));
});
test('analytic easing matches finite differences away from clamping and joins',()=>{
    const curve=[.2,0,0,1,1,1];
    for(const [spline,legacy] of [[curve,'Linear'],[[],'OutCubic'],[[],'OutQuint'],[[],'OutBack']]) {
        for(let t=.03;t<.97;t+=.037) {
            const a=M.easingSample(t,spline,legacy),d=(M.easingAt(t+.0001,spline,legacy)-M.easingAt(t-.0001,spline,legacy))/.0002;
            assert.ok(a.value>=0&&a.value<=1); close(a.derivative,d,.025);
        }
    }
});
test('fade tracks reverse from current opacity and settle without a clock',()=>{
    let state=P.start(P.settled(1),0,180,false);
    state=P.advance(state,60);
    const reversed=P.start(state,1,180,false);
    assert.equal(reversed.value,state.value); close(reversed.velocity,state.velocity);
    assert.ok(P.advance(reversed,.01).value<state.value); assert.ok(P.advance(reversed,140).value>state.value);
    assert.deepEqual(P.advance(reversed,200),P.settled(1));
    assert.deepEqual(P.start(state,0,0,false),P.settled(0));
    assert.equal(P.start(state,1,200,true).value,0);
});
test('all presentation phases and directions remain bounded',()=>{
    assert.equal(P.phase(true,true,true,true,false),'opening');
    assert.equal(P.phase(true,false,true,true,true),'switching');
    assert.equal(P.phase(true,false,false,true,true),'expanded');
    assert.equal(P.phase(false,false,true,false,true),'closing');
    assert.equal(P.phase(false,false,false,false,true),'compact');
    assert.equal(P.offset(1,1,16),0);assert.equal(P.offset(0,-1,16),-16);
    assert.equal(P.offset(1.4,1,16),0);
});
test('frame telemetry retains only recent valid intervals and computes quantiles on request',()=>{
    const ring={values:[],cursor:0,count:0};
    for(const ms of [1,2,3,4,5,6,NaN,0]) P.record(ring,ms,4);
    assert.equal(ring.values.length,4);assert.deepEqual(P.statistics(ring),{count:4,medianMs:4,p95Ms:6,p99Ms:6,maxMs:6});
});
