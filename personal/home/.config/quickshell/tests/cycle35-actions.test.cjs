const test = require('node:test');
const assert = require('node:assert/strict');
const A = require('../components/IslandActions.js');
const path = '/home/l/project with spaces';
const live = {panel:'files', enabled:true, locked:false, picking:false,
    directory:path, filesReady:true, canStartTerminal:true, filesWriting:false,
    hasSession:true, verifiedDirectory:path, directoryGrant:true};

test('contextual handoff refuses stale sources, locked sessions and picker requests', () => {
    const id = 'files.openTerminal';
    assert.equal(A.available(id, live, {directory:path}), true);
    for (const override of [{locked:true},{enabled:false},{picking:true},{filesReady:false},
        {canStartTerminal:false},{panel:'launcher'},{directory:'/other'}])
        assert.equal(A.available(id, {...live,...override}, {directory:path}), false);
    for (const directory of ['', 'relative', '/bad\0path', '/'+ 'a'.repeat(4096), {}, null])
        assert.equal(A.available(id, {...live,directory}, {directory}), false);
    assert.equal(A.available('unknown', live, {directory:path}), false);
});

test('reverse action requires a freshly verified shell directory and one-use grant', () => {
    const id = 'terminal.browseDirectory';
    const state = {...live,panel:'terminal'};
    assert.equal(A.descriptor(id).destination, 'files');
    assert.equal(A.available(id,state,{directory:path}), true);
    assert.equal(A.available(id,{...state,filesWriting:true},{directory:path}), false);
    assert.equal(A.available(id,{...state,hasSession:false},{directory:path}), false);
    assert.equal(A.available(id,{...state,directoryGrant:false},{directory:path}), false);
    assert.equal(A.available(id,state,{directory:'/guessed/cwd'}), false);
});

test('explicit local release lookup is numeric, bounded and does not guess a version', () => {
    for (const query of ['cycle 35','changelog 035',' CYCLE 35 ']) assert.equal(A.releaseQuery(query),35);
    for (const query of ['cycle 0','cycle -1','changelog 10000','changelog 35 later','35','cycle 3.5',null]) assert.equal(A.releaseQuery(query),0);
});
