const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');
const path = require('node:path');
const root = path.join(__dirname, '..');
const read = file => fs.readFileSync(path.join(root, file), 'utf8');
const load = file => {
    const context = vm.createContext({});
    vm.runInContext(read(file), context, {filename: file});
    return context;
};
const nav = load('components/LauncherNavigation.js');
const scroll = load('components/LauncherScroll.js');
const modes = [{id:'desk',prefix:'>'}, {id:'windows',prefix:'@'}, {id:'apps',prefix:''}];

for (const [name, i, delta, count, grid, expected] of [
    ['empty list',0,1,0,false,-1],
    ['first selection',-1,1,4,false,0],
    ['reverse first selection',-1,-1,4,false,3],
    ['next row',0,1,4,false,1],
    ['last wraps to first',3,1,4,false,0],
    ['first wraps to last',0,-1,4,false,3],
    ['large negative step wraps',0,-9,4,false,3],
    ['grid does not wrap forward',3,1,4,true,3],
    ['grid does not wrap backward',0,-1,4,true,0],
    ['grid advances by row',1,4,8,true,5],
]) test(name, () => assert.equal(nav.next(i,delta,count,grid), expected));

test('pointer selection does not follow stationary pointer through moving content', () => {
    const previous = {x:10,y:20};
    assert.equal(nav.pointerMoved(previous,10,20,false).select,false);
    assert.equal(nav.pointerMoved(previous,10.2,20.2,false).select,false);
    assert.equal(nav.pointerMoved(previous,10,23,true).select,false);
    assert.equal(nav.pointerMoved(previous,10,23,false).select,true);
});

test('slash actions preserve existing desk prefix and configured collision priority', () => {
    assert.equal(nav.modeFor('/wallpaper',modes,true,true).id,'desk');
    assert.equal(nav.termFor('/wallpaper',modes,true,true),'wallpaper');
    assert.equal(nav.modeFor('>wallpaper',modes,true,true).id,'desk');
    assert.equal(nav.modeFor('/wallpaper',modes,false,true).id,'apps');
    const custom = [{id:'timer',prefix:'/'},...modes];
    assert.equal(nav.modeFor('/5:00',custom,true,true).id,'timer');
});

for (const field of 'icdewgkt') test(`Caelestia @${field} qualifier`, () => {
    assert.equal(nav.qualifier(`@${field} firefox`,modes,true),field);
    assert.equal(nav.modeFor(`@${field} firefox`,modes,true,true).id,'apps');
    assert.equal(nav.termFor(`@${field} firefox`,modes,true,true),'firefox');
});

test('window search and configured prefix take precedence outside reserved tokens', () => {
    assert.equal(nav.modeFor('@firefox',modes,true,true).id,'windows');
    assert.equal(nav.modeFor('@i',modes,true,true).id,'windows');
    assert.equal(nav.modeFor('@i firefox',modes,true,false).id,'windows');
    const custom = [{id:'clipboard',prefix:'@'},{id:'desk',prefix:'>'},{id:'windows',prefix:'&'},{id:'apps',prefix:''}];
    assert.equal(nav.modeFor('@i firefox',custom,true,true).id,'clipboard');
});

const app = {name:'Test Browser',id:'test.desktop',keywords:'test browser internet',
    categories:['Network','WebBrowser'],comment:'Visit sites',exec:'test-browser --new-window',
    wmclass:'TestClass',genericName:'Web Navigator',desktopKeywords:'Internet;Secure;',terminal:false};
for (const [field,term] of [['i','desktop'],['c','network'],['d','sites'],['e','--new-window'],
    ['w','testclass'],['g','navigator'],['k','secure'],['','internet']]) {
    test(`field search ${field || 'ordinary'} matches only appropriate metadata`, () => {
        assert.equal(nav.matches(app,term,field),true);
        assert.equal(nav.matches(app,'unrelated',field),false);
    });
}
test('terminal filter is strict and still searches by name', () => {
    assert.equal(nav.matches(app,'test','t'),false);
    assert.equal(nav.matches({...app,terminal:true},'test','t'),true);
    assert.equal(nav.matches({...app,terminal:true},'unrelated','t'),false);
});

test('scrollbar disappears for nonoverflowing content', () => {
    const g = scroll.geometry(200,200,190,28);
    assert.equal(g.range,0); assert.equal(g.travel,0); assert.equal(g.thumb,200);
    assert.equal(scroll.contentOffset(100,g),0);
});
test('minimum thumb maps the entire content range at both ends', () => {
    const g = scroll.geometry(200,200,50000,28);
    assert.equal(g.thumb,28); assert.equal(g.travel,172);
    assert.equal(scroll.contentOffset(0,g),0);
    assert.equal(scroll.contentOffset(g.travel,g),49800);
    assert.equal(scroll.thumbTop(g.range,g),g.travel);
});
test('scroll thumb and content mappings round-trip for a range of view sizes', () => {
    for (const track of [40,100,200,800]) {
        for (const content of [track+1,track*2,track*100]) {
            const g = scroll.geometry(track,track,content,28);
            for (let i=0;i<=100;i++) {
                const offset = g.range*i/100;
                assert.ok(Math.abs(scroll.contentOffset(scroll.thumbTop(offset,g),g)-offset)<1e-7);
            }
        }
    }
});
test('scroll positions clamp overshoot and negative coordinates', () => {
    const g = scroll.geometry(200,200,1000,28);
    assert.equal(scroll.thumbTop(-40,g),0);
    assert.equal(scroll.contentOffset(g.travel+100,g),g.range);
});
test('thumb drag preserves grab point; track clicks centre the thumb', () => {
    assert.equal(scroll.grabOffset(75,60,40),15);
    assert.equal(scroll.grabOffset(10,60,40),20);
    assert.equal(scroll.grabOffset(150,60,40),20);
});
test('wheel prefers touchpad pixel delta and handles legacy wheel notches', () => {
    assert.equal(scroll.wheelOffset(-14,-120,61),14);
    assert.equal(scroll.wheelOffset(0,-120,61),183);
    assert.equal(scroll.wheelOffset(0,60,61),-91.5);
});

test('dock and generic bar toggle explicitly; global shortcut opens palette and apps IPC remains explicit', () => {
    assert.match(read('shell.qml'),/onLauncherRequested: \{[\s\S]*?root\.island\?\.toggleApps\(\)/);
    assert.match(read('shell.qml'),/name: "launcher"\s+description: [^\n]+\s+onPressed: root\.runShellAction\("launcher"\)/);
    assert.match(read('shell.qml'), /case "launcher": \{\s+root\.island\?\.openDefaultLauncher\(\)/);
    assert.match(read('bar/widgets/DynamicIsland.qml'),/function toggle\(panel: string\)[\s\S]*?if \(panel === "launcher"\) \{\s+root\.toggleApps\(\)/);
    assert.match(read('Commands.qml'),/function apps\(\): string \{\s+root\.island\?\.openLauncherMode\("apps"\)/);
    assert.match(read('Commands.qml'),/function state\(\): string/);
});
test('launcher surface has a bottom field, shared highlight, actual rail and profile controls', () => {
    const panel = read('bar/island/LauncherPanel.qml');
    assert.ok(panel.indexOf('id: searchField')>panel.indexOf('id: resultList'));
    assert.match(panel,/highlightFollowsCurrentItem: true/);
    assert.match(panel,/LauncherScrollBar \{[\s\S]*?flickable: resultList/);
    assert.match(panel,/Keys\.priority: Keys\.BeforeItem/);
    assert.match(read("components/Keymap.js"),/bind\("cancel", "G", "C"/);
    assert.match(read('components/LauncherScrollBar.qml'),/flickable\.contentY = flickable\.originY/);
    for (const key of ['launcherLegacyActions','launcherLegacyFilters','launcherScrollbarAlways']) {
        assert.match(read('services/SettingsService.qml'),new RegExp(`alias ${key}: config\\.${key}`));
        assert.ok(read('settings/LauncherSection.qml').includes(key));
    }
});
test('qualified app searches do not offer shell-command fallback rows', () => {
    const service=read('services/LauncherService.qml');
    assert.match(service,/if \(filter !== ""\)\s+return root\.rank\(term, filter\)/);
    assert.match(service,/Navigation\.matches\(app, term, filter\)/);
});
