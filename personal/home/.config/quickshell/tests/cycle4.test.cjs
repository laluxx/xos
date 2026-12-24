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
const visual = load('theme/VisualTokens.js', ['reference','legacy','metrics','stateOpacity','preset','scale']);
const ref = read('tests/fixtures/caelestia/config/AppearanceConfig.qml');
for (const [component, group] of [['Rounding','rounding'],['Spacing','spacing'],['Padding','padding'],['FontSize','font']]) {
    const block = ref.split(`component ${component}:`)[1].split('\n    }')[0];
    for (const match of block.matchAll(/property int (\w+): (\d+) \* scale/g)) {
        test(`reference ${group}.${match[1]}`, () => assert.equal(visual.reference[group][match[1]], Number(match[2])));
    }
}
for (const match of ref.split('component FontFamily:')[1].split('\n    }')[0].matchAll(/property string (\w+): "([^"]+)"/g)) {
    test(`reference font family ${match[1]}`, () => assert.equal(visual.reference.family[match[1]], match[2]));
}
test('reference scales at 100% preserve exact numeric groups', () => {
    const m = visual.metrics('caelestia',100,100,100,100);
    for (const name of ['rounding','spacing','padding','font']) assert.deepEqual(plain(m[name]),plain(visual.reference[name]));
});
test('independent rounding scales support square geometry', () => {
    const m = visual.metrics('caelestia',0,100,100,100);
    assert.ok(Object.values(m.rounding).every(n=>n===0));
    assert.deepEqual(plain(m.font),plain(visual.reference.font));
    assert.deepEqual(plain(m.spacing),plain(visual.reference.spacing));
});
test('scale values clamp, reject nonnumbers and fall back safely', () => {
    const m = visual.metrics('caelestia',999,-100,999,0);
    assert.equal(m.rounding.small,18);
    assert.equal(m.spacing.large,15);
    assert.equal(m.padding.large,19);
    assert.equal(m.font.normal,11);
    assert.equal(visual.scale(NaN,0,150),1);
    assert.equal(visual.scale('50',0,150),1);
    assert.equal(visual.preset('__proto__'),'impasto');
});
test('legacy metrics at 100% match original shared sizes', () => {
    const m = visual.metrics('impasto',100,100,100,100);
    assert.deepEqual(plain(m.rounding),{small:8,normal:12,large:18,full:999});
    assert.deepEqual(plain(m.font),{small:10,smaller:11,normal:13,larger:14,large:16,extraLarge:30});
});
test('state layer opacities match reference and disabled controls are quiet', () => {
    assert.equal(visual.stateOpacity('caelestia',true,true,true),.1);
    assert.equal(visual.stateOpacity('caelestia',true,false,true),.08);
    assert.equal(visual.stateOpacity('caelestia',true,false,false),0);
    assert.equal(visual.stateOpacity('caelestia',false,true,true),0);
    assert.equal(visual.stateOpacity('impasto',true,true,true),.13);
});
const slider = load('components/SliderGeometry.js',['layout','step']);
test('split track endpoints and mirrored geometry', () => {
    assert.deepEqual(plain(slider.layout(100,8,4,0)),{x:0,thumb:8,left:0,right:12,rightWidth:88});
    assert.deepEqual(plain(slider.layout(100,8,4,1)),{x:92,thumb:8,left:88,right:100,rightWidth:0});
    assert.equal(slider.layout(100,8,4,.25).left,slider.layout(100,8,4,.75).rightWidth);
});
test('split track geometry is finite and disjoint over 12,672 samples', () => {
    for (let width=0;width<64;width++) for (let thumb of [0,4,12]) for (let gap of [0,2,10]) for(let i=0;i<=21;i++) {
        const g=slider.layout(width,thumb,gap,i/21);
        assert.ok(Object.values(g).every(v=>Number.isFinite(v)&&v>=0));
        assert.ok(g.left<=g.x+1e-9);
        assert.ok(g.x+g.thumb<=g.right+1e-9);
        assert.ok(g.right<=width+1e-9);
        assert.ok(Math.abs(g.right+g.rightWidth-width)<1e-9);
    }
});
test('invalid slider geometry fails closed', () => {
    assert.deepEqual(plain(slider.layout(NaN,Infinity,-5,NaN)),{x:0,thumb:0,left:0,right:0,rightWidth:0});
    assert.equal(slider.layout(2,8,10,1).thumb,2);
});
test('wheel and keyboard steps clamp both bounds', () => {
    assert.equal(slider.step(98,0,100,5,1),100);
    assert.equal(slider.step(2,0,100,5,-1),0);
    assert.equal(slider.step(50,0,100,5,0),50);
    assert.equal(slider.step(50,100,0,5,-1),45);
});
const choices = load('components/ChoiceNavigation.js',['adjacent']);
test('choice navigation is bounded and skips disabled choices', () => {
    const opts=[{id:'a'},{id:'b',enabled:false},{id:'c'}];
    assert.equal(choices.adjacent(opts,'a',1),'c');
    assert.equal(choices.adjacent(opts,'c',1),'c');
    assert.equal(choices.adjacent(opts,'c',-1),'a');
    assert.equal(choices.adjacent(opts,'a',-1),'a');
    assert.equal(choices.adjacent(opts,'unknown',-1),'c');
    assert.equal(choices.adjacent([],'a',1),null);
    assert.equal(choices.adjacent([{id:'x',enabled:false}],'x',1),null);
});
test('visual settings are independent profile fields and font bindings remain intact', () => {
    const s=read('services/SettingsService.qml'), theme=read('theme/Theme.qml'), ui=read('settings/VisualLanguageSettings.qml');
    for (const key of ['visualPreset','roundingScale','spacingScale','paddingScale','typeScale']) {
        assert.ok(s.includes(`property alias ${key}: config.${key}`));
        assert.ok(theme.includes(`SettingsService.${key}`));
        assert.ok(ui.includes(`SettingsService.set("${key}"`));
    }
    assert.ok(theme.includes('root.fontOf(SettingsService.fontFamily)'));
    assert.ok(theme.includes('root.fontOf(SettingsService.fontMono)'));
    assert.ok(read('settings/AppearanceSection.qml').includes('VisualLanguageSettings {}'));
});
test('shared controls use bounded motion, native slider and guarded activation', () => {
    for(const name of ['IconButton','PillButton','ToggleSwitch']) assert.match(read(`components/${name}.qml`),/ActionSurface\s*\{/);
    const action=read('components/ActionSurface.qml'), track=read('components/ValueSlider.qml'), setting=read('components/SettingSlider.qml');
    assert.match(action,/!event\.isAutoRepeat/);
    assert.match(action,/Accessible\.onPressAction/);
    assert.match(track,/T\.Slider\s*\{/);
    assert.match(track,/visualPosition/);
    assert.match(track,/wheelEnabled: false/);
    assert.match(setting,/when: !slider\.pressed/);
    assert.match(read('components/ToggleSwitch.qml'),/Math\.max\(0, Math\.min\(1, travel\)\)/);
});
