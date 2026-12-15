const test = require('node:test');
const assert = require('node:assert/strict');
const {initial, reduce} = require('../components/IslandNavigation.js');

const open = (state, panelId, context, limit) =>
    reduce(state, {type:'open', panelId, context}, limit);
const push = (state, panelId, context, limit) =>
    reduce(state, {type:'push', panelId, context}, limit);

test('opening starts a new route, except for a bare open of the current panel', () => {
    const empty = initial();
    assert.deepEqual(empty, {current:null, history:[], serial:0});
    const files = open(empty, 'files', {directory:'/tmp'});
    assert.deepEqual(files.current, {
        panelId:'files', instanceId:1, context:{directory:'/tmp'}, focusKey:''
    });
    assert.deepEqual(empty, initial());
    const terminal = push(files, 'terminal');
    assert.strictEqual(open(terminal, 'terminal'), terminal);
    const another = open(terminal, 'terminal', {sessionId:2});
    assert.equal(another.current.instanceId, 3);
    assert.deepEqual(another.history, []);
    assert.deepEqual(another.current.context, {sessionId:2});
    const launcher = open(terminal, 'launcher');
    assert.deepEqual(launcher.history, []);
    assert.equal(launcher.serial, 3);
});

test('push and replace allocate visits; back restores the exact earlier entry', () => {
    const files = open(initial(), 'files', {directory:'/tmp', query:'foo'});
    const focused = reduce(files, {type:'focus', instanceId:1, focusKey:'file:/tmp/foo'});
    const terminal = push(focused, 'terminal', {sessionId:1});
    const changelog = reduce(terminal, {type:'replace', panelId:'changelog', context:{cycle:35}});
    assert.equal(changelog.current.instanceId, 3);
    assert.strictEqual(changelog.history, terminal.history);
    assert.strictEqual(changelog.history[0], focused.current);
    const restored = reduce(changelog, {type:'back'});
    assert.strictEqual(restored.current, focused.current);
    assert.equal(restored.current.focusKey, 'file:/tmp/foo');
    assert.deepEqual(restored.current.context, {directory:'/tmp', query:'foo'});
    assert.equal(restored.serial, 3);
    assert.strictEqual(reduce(restored, {type:'back'}), restored);
    assert.equal(push(restored, 'terminal').current.instanceId, 4);
});

test('context admits only own, correctly typed primitive fields and is copied', () => {
    const context = Object.assign(Object.create({query:'inherited'}), {
        directory:'/home/l', cycle:35, sessionId:2, delegate:{id:1}, extra:'discard'
    });
    const state = open(initial(), 'files', context);
    assert.deepEqual(state.current.context, {directory:'/home/l', cycle:35, sessionId:2});
    context.directory = '/other';
    assert.equal(state.current.context.directory, '/home/l');
    const invalid = open(initial(), 'files', {
        directory:{path:'/tmp'}, query:1, cycle:'35', sessionId:0
    });
    assert.deepEqual(invalid.current.context, {});
    assert.deepEqual(open(initial(), 'files', []).current.context, {});
    assert.deepEqual(open(initial(), 'files', {query:'', cycle:0}).current.context,
        {query:'', cycle:0});
    for (const bad of [-1, 1.5, Infinity, NaN, Number.MAX_SAFE_INTEGER + 1])
        assert.deepEqual(open(initial(), 'changelog', {cycle:bad}).current.context, {});
});

test('focus updates are immutable and scoped to the active visit', () => {
    const first = open(initial(), 'files');
    Object.freeze(first.current.context);
    Object.freeze(first.current);
    Object.freeze(first.history);
    Object.freeze(first);
    const second = push(first, 'files');
    assert.notEqual(second.current.instanceId, first.current.instanceId);
    for (const action of [
        {type:'focus', instanceId:first.current.instanceId, focusKey:'stale'},
        {type:'focus', focusKey:'missing-id'},
        {type:'focus', instanceId:second.current.instanceId, focusKey:1},
        {type:'focus', instanceId:second.current.instanceId, focusKey:''}
    ]) assert.strictEqual(reduce(second, action), second);
    const focused = reduce(second, {
        type:'focus', instanceId:second.current.instanceId, focusKey:'search'
    });
    assert.equal(focused.current.focusKey, 'search');
    assert.equal(second.current.focusKey, '');
    assert.equal(focused.serial, second.serial);
    assert.strictEqual(focused.history, second.history);
    assert.strictEqual(reduce(focused, {type:'back'}).current, first.current);
    const cleared = reduce(focused, {
        type:'focus', instanceId:second.current.instanceId, focusKey:''
    });
    assert.equal(cleared.current.focusKey, '');
});

test('history keeps the newest visits and respects dynamic limits from zero to sixteen', () => {
    let state = open(initial(), 'panel-0');
    for (let i = 1; i <= 24; i++)
        state = push(state, 'panel-' + i, undefined, 100);
    assert.equal(state.history.length, 16);
    assert.equal(state.history[0].panelId, 'panel-8');
    assert.equal(state.history.at(-1).panelId, 'panel-23');
    const trimmed = reduce(state, {type:'trim'}, 2.9);
    assert.deepEqual(trimmed.history.map(entry => entry.panelId), ['panel-22', 'panel-23']);
    assert.strictEqual(trimmed.current, state.current);
    assert.equal(trimmed.serial, state.serial);
    assert.strictEqual(reduce(trimmed, {type:'trim'}, 2), trimmed);
    const disabled = push(trimmed, 'terminal', undefined, -1);
    assert.deepEqual(disabled.history, []);
    assert.equal(disabled.current.panelId, 'terminal');
    const noBack = reduce(trimmed, {type:'back'}, 0);
    assert.strictEqual(noBack.current, trimmed.current);
    assert.deepEqual(noBack.history, []);
    assert.equal(state.history.length, 16);
});

test('close clears the route without recycling instance IDs; invalid actions do nothing', () => {
    const state = push(open(initial(), 'files'), 'terminal');
    const closed = reduce(state, {type:'close'});
    assert.deepEqual(closed, {current:null, history:[], serial:2});
    assert.strictEqual(reduce(closed, {type:'close'}), closed);
    assert.strictEqual(reduce(closed, {type:'focus', instanceId:2, focusKey:'late'}), closed);
    for (const action of [null, {}, {type:'unknown'}, {type:'open', panelId:''},
        {type:'push', panelId:12}, {type:'replace', panelId:'   '}])
        assert.strictEqual(reduce(state, action), state);
    assert.equal(open(closed, 'terminal').current.instanceId, 3);
});

test('visit context patches preserve identity and reject stale, oversized or invalid values', () => {
    const first = open(initial(), 'terminal', {directory:'/tmp', sessionId:1});
    const updated = reduce(first, {type:'focus', instanceId:1, focusKey:'terminal', context:{sessionId:2, delegate:{}}});
    assert.equal(updated.current.instanceId, 1);
    assert.deepEqual(updated.current.context, {directory:'/tmp',sessionId:2});
    assert.equal(first.current.context.sessionId,1);
    assert.strictEqual(reduce(updated, {type:'focus', instanceId:0, context:{sessionId:3}}),updated);
    assert.strictEqual(reduce(updated, {type:'focus', instanceId:1, focusKey:'x'.repeat(129),context:{directory:'/bad\0path',query:'x'.repeat(1025)}}),updated);
    const next = push(updated, 'changelog', {cycle:35});
    assert.strictEqual(reduce(next, {type:'back'}).current,updated.current);
});
