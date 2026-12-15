const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const root = path.join(__dirname, '..');
const read = name => fs.readFileSync(path.join(root, name), 'utf8');
const load = name => {
    const scope = vm.createContext({});
    vm.runInContext(read(name), scope, { filename: name });
    return scope;
};
const spatial = load('components/SpatialNavigation.js');
const launcher = load('components/LauncherNavigation.js');
const rect = (x,y,width=20,height=20) => ({x,y,width,height});
const plain = value => JSON.parse(JSON.stringify(value));

test('intersection clips against both sides of a scroll viewport', () => {
    assert.deepEqual(plain(spatial.intersection(rect(-10,5),rect(0,0,15,15))),rect(0,5,10,10));
    assert.equal(spatial.intersection(rect(0,0),rect(20,0)),null);
    assert.equal(spatial.intersection(rect(0,0,0,1),rect(0,0)),null);
});
test('directional selection chooses aligned controls before diagonals', () => {
    const layout = [rect(0,0),rect(30,21),rect(80,0),rect(0,35),rect(-30,0)];
    assert.equal(spatial.choose(layout,0,'right'),2);
    assert.equal(spatial.choose(layout,0,'down'),3);
    assert.equal(spatial.choose(layout,0,'left'),4);
    assert.equal(spatial.choose(layout,0,'up'),-1);
});
test('spatial navigation selects the nearest eligible control with stable ties', () => {
    const layout=[rect(0,0),rect(50,0),rect(25,0),rect(25,0),rect(5,0,0,10)];
    assert.equal(spatial.choose(layout,0,'right'),2);
    assert.equal(spatial.choose(layout,2,'left'),0);
    assert.equal(spatial.choose(layout,2,'right'),1);
});
test('spatial entry uses the appropriate end when no item owns focus', () => {
    const layout=[null,rect(0,0),rect(0,30),null];
    assert.equal(spatial.choose(layout,-1,'down'),1);
    assert.equal(spatial.choose(layout,-1,'up'),2);
    assert.equal(spatial.choose([],0,'left'),-1);
    assert.equal(spatial.choose(layout,-1,'unknown'),-1);
});
test('invalid geometry is excluded from spatial navigation', () => {
    for (const r of [null,rect(NaN,0),rect(0,Infinity),rect(0,0,-1,20)]) {
        assert.equal(spatial.choose([rect(0,0),r],0,'right'),-1);
    }
});
test('emoji grid never crosses a row edge horizontally', () => {
    assert.equal(spatial.gridStep(3,9,4,'right'),3);
    assert.equal(spatial.gridStep(4,9,4,'left'),4);
    assert.equal(spatial.gridStep(7,9,4,'down'),8);
    assert.equal(spatial.gridStep(8,9,4,'up'),4);
    assert.equal(spatial.gridStep(8,9,4,'right'),8);
});
test('grid navigation is bounded and directional across all small layouts', () => {
    let cases=0;
    for(let count=1;count<=64;count++) for(let columns=1;columns<=16;columns++) for(let i=0;i<count;i++) {
        for(const dir of ['left','right','up','down']) {
            const n=spatial.gridStep(i,count,columns,dir);
            assert.ok(n>=0&&n<count);
            if(dir==='left'||dir==='right') {
                assert.equal(Math.floor(n/columns),Math.floor(i/columns));
                assert.ok(Math.abs(n-i)<=1);
                assert.ok(dir==='left'?n<=i:n>=i);
            } else {
                const delta=Math.floor(n/columns)-Math.floor(i/columns);
                assert.ok(dir==='up'?delta===0||delta===-1:delta===0||delta===1);
            }
            cases++;
        }
    }
    assert.equal(cases,133120);
});
test('invalid grid models fail closed', () => {
    assert.equal(spatial.gridStep(0,0,4,'down'),-1);
    assert.equal(spatial.gridStep(0,5,0,'right'),-1);
    assert.equal(spatial.gridStep(-1,5,3,'up'),4);
    assert.equal(spatial.gridStep(-1,5,3,'down'),0);
});
const app = id => ({kind:'app',id});
test('same-query model refresh restores identity rather than numeric index', () => {
    const key=launcher.resultKey(app('b'));
    assert.equal(launcher.restoreIndex([app('c'),app('a'),app('b')],'fire','fire',key),2);
    assert.equal(launcher.restoreIndex([app('c'),app('a')],'fire','fire',key),0);
    assert.equal(launcher.restoreIndex([],'fire','fire',key),-1);
});
test('new query starts at the best match regardless of prior selection', () => {
    const key=launcher.resultKey(app('b'));
    assert.equal(launcher.restoreIndex([app('a'),app('b')],'fire','firefox',key),0);
});
test('identity distinguishes modes and rejects duplicates or anonymous rows', () => {
    const key=launcher.resultKey(app('b'));
    assert.notEqual(key,launcher.resultKey({kind:'window',id:'b'}));
    assert.equal(launcher.resultKey({kind:'timer',id:''}),'');
    assert.equal(launcher.restoreIndex([app('a'),app('b'),app('b')],'','',key),0);
});
test('pointer motion at unchanged scene coordinates never overrides selection', () => {
    const point={x:150,y:150};
    assert.equal(launcher.pointerMoved(point,150,150,false).select,false);
    assert.equal(launcher.pointerMoved(point,155,150,true).select,false);
    assert.equal(launcher.pointerMoved(point,155,150,false).select,true);
    for(const name of ['LauncherPanel','SessionPanel']) {
        assert.match(read(`bar/island/${name}.qml`),/mapToItem\(null, event\.x, event\.y\)/);
    }
});
test('focus scope is driven by the existing compositor ownership policy', () => {
    const bar=read('bar/Bar.qml'), island=read('bar/widgets/DynamicIsland.qml'), scope=read('components/PanelFocus.qml');
    assert.match(bar,/keyboardAllowed: root\.holdsKeyboard/);
    assert.match(bar,/onCleared: \{ if \(root\.holdsKeyboard\) root\.dismiss\(\) \}/);
    assert.match(island,/contentRoot: panelLoader\.item/);
    assert.match(island,/spatialEnabled: root\.spatialNavigation/);
    assert.match(scope,/focus: keyboardAllowed/);
    assert.match(read('components/SpatialNavigation.js'),/ticket !== scope\.generation/);
    assert.match(read('components/SpatialNavigation.js'),/!scope\.contentRoot\.activeFocus && !hasFocusedChild/);
});
test('spatial fallback yields to child controls, text editing and panel editing', () => {
    const scope=read('components/PanelFocus.qml');
    assert.match(scope,/Keys\.priority: Keys\.AfterItem/);
    assert.match(read('components/SpatialNavigation.js'),/typeof item\.inputMethodComposing === 'boolean'/);
    assert.match(read('components/SpatialNavigation.js'),/editorFocused\(content\)\) return false/);
    assert.match(read('components/SpatialNavigation.js'),/item\.activeFocusOnTab/);
    assert.match(read('components/SpatialNavigation.js'),/if \(parent\.clip\)/);
    assert.match(read('bar/widgets/DynamicIsland.qml'),/openPanel === "controls"\s*&& !ControlsService\.editing/);
});
test('quick tiles distinguish Enter from Space through a single activation handler', () => {
    const tile=read('components/QuickTile.qml'), surface=read('components/ActionSurface.qml');
    assert.match(tile,/ActionSurface\s*\{/);
    assert.match(tile,/keyboardFocusable: root\.available/);
    assert.match(tile,/separateSpaceAction: true/);
    assert.match(tile,/onSpaceClicked: \{ if \(root\.available\) root\.toggled\(\) \}/);
    assert.match(surface,/event\.key === Qt\.Key_Space && root\.separateSpaceAction/);
    assert.match(surface,/if \(!event\.isAutoRepeat\)/);
});
test('control centre power buttons share the session confirmation policy', () => {
    const buttons=read('bar/island/controls/TopButtons.qml');
    assert.match(buttons,/Confirmation\.request\(entry, root\.armed, root\.armedAt, now\)/);
    assert.match(buttons,/if \(!activeFocus && button\.isArmed\) root\.clearConfirmation\(\)/);
    assert.match(buttons,/button\.forceActiveFocus\(Qt\.MouseFocusReason\)/);
});
test('settings and control editor have local cancellation before panel dismissal', () => {
    const settings=read('settings/SettingsPanel.qml'), controls=read('bar/island/ControlsPanel.qml');
    assert.match(settings,/if \(MenuKeys\.dismiss\(event, Qt\)\) \{\s*event\.accepted = true\s*if \(search\.text !== ""\)/);
    assert.match(settings,/Keys\.onEscapePressed: root\.closed\(\)/);
    assert.match(controls,/root\.editing && MenuKeys\.dismiss\(event, Qt\)/);
});
test('runtime focus diagnostic contains no query or artwork information', () => {
    const body=read('Commands.qml').split('function focus(): string {')[1].split('function toggle')[0];
    assert.match(body,/root\.island\.focusStatus/);
    assert.doesNotMatch(body,/query|artUrl|metadata/);
});
