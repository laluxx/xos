const {test} = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');
const policy = vm.createContext({});
vm.runInContext(fs.readFileSync('components/AssistantPolicy.js', 'utf8').replace(/^\.pragma library\s*/m, ''), policy);

test('only explicit HTTP links and supported action types cross the UI boundary', () => {
    for (const url of ['javascript:alert(1)', 'file:///tmp/x', 'data:text/html,x', 'https://u:p@example.com', 'https://example.com\nnext'])
        assert.equal(policy.safeUrl(url), false, url);
    assert.equal(policy.safeUrl('https://example.com/path?q=a&b=c'), true);
    assert.equal(policy.action({kind: 'shell', value: 'echo bad', label: 'Run'}), null);
    assert.equal(policy.action({kind: 'panel', value: 'session', label: 'Power'}), null);
    assert.equal(policy.action({kind: 'prompt', value: 'Tell me more', label: 'More'}).kind, 'prompt');
});

test('partial structured output reveals answer text without JSON framing', () => {
    assert.equal(policy.partialBody('{"title":"Next","body":"First\\nThen \\u263a'), 'First\nThen ☺');
    assert.equal(policy.partialBody('{"title":"Next","body":"unfinished\\'), 'unfinished');
    assert.equal(policy.partialBody('{"title":"Next"'), '');
});
