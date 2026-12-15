const test = require('node:test');
const assert = require('node:assert/strict');
const R = require('../components/ReaderPolicy.js');

test('rolling logs retain only positions in the shared suffix and prefix', () => {
    const previous = 'discarded\n' + 'keep 😀\n'.repeat(20);
    const next = 'keep 😀\n'.repeat(20) + 'new output\n';
    const retained = R.overlap(previous, next);
    const dropped = previous.length - retained;
    assert.equal(dropped, 'discarded\n'.length);
    assert.equal(R.retainedOffset(dropped + 5, dropped, retained), 5);
    assert.equal(R.retainedOffset(dropped - 1, dropped, retained), -1);
    assert.equal(R.retainedOffset(previous.length, dropped, retained), retained);
    assert.equal(R.overlap('abc', 'xyz'), 0);
    assert.equal(R.overlap('a'.repeat(262144), 'a'.repeat(262143) + 'b'), 262143);
});

test('outline uses rendered UTF-16 offsets and ignores fenced headings', () => {
    const source = '# Hello **world**\n\n😀 introduction\n\n```js\n# Not a heading\n```\n\n## [Details](https://example.com)\n\nLast\n----';
    const rendered = 'Hello world\u2029😀 introduction\u2029# Not a heading\u2029Details\u2029Last';
    const items = R.outline(source, rendered);
    assert.deepEqual(items, [
        {level:1, title:'Hello world', offset:0},
        {level:2, title:'Details', offset:rendered.indexOf('Details')},
        {level:2, title:'Last', offset:rendered.indexOf('Last')}
    ]);
    assert.equal(R.sectionAt(items, rendered.indexOf('Details') - 1), 0);
    assert.equal(R.sectionAt(items, rendered.indexOf('Details')), 1);
    assert.equal(R.outline('# A\n'.repeat(101), 'A\u2029'.repeat(101)).length,100);
});

test('reading progress and exact search selection stay bounded', () => {
    assert.equal(R.progress(0, 50, 100), 1);
    assert.equal(R.progress(-10, 500, 100), 0);
    assert.equal(R.progress(200, 500, 100), 0.5);
    assert.equal(R.progress(500, 500, 100), 1);
    assert.equal(R.exactMatch([[0,3],[10,13]], 10, 13), 1);
    assert.equal(R.exactMatch([[0,3],[10,13]], 10, 12), -1);
});
