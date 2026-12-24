const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

const source = fs.readFileSync(path.join(__dirname, '../components/WallpaperPreviewState.js'), 'utf8');
const policy = vm.createContext({});
vm.runInContext(source, policy);
const plain = value => JSON.parse(JSON.stringify(value));

test('wallpaper preview starts fully revealed and keeps the image continuous at fade resets', () => {
    const initial = plain(policy.initial());
    assert.deepEqual(initial, { showing: 0, progress: 1, pass: 0 });

    const first = plain(policy.advance(initial.showing, initial.pass));
    assert.deepEqual(first, { showing: 1, progress: 0, pass: 1 });
    assert.equal(1 - initial.showing, first.showing);

    const second = plain(policy.advance(first.showing, first.pass));
    assert.deepEqual(second, { showing: 0, progress: 0, pass: 2 });
    assert.equal(1 - first.showing, second.showing);
});
