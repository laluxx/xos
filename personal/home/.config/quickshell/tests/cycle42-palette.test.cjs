const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const read = f => fs.readFileSync(path.join(__dirname,'..',f),'utf8');
const load = f => {const c=vm.createContext({});vm.runInContext(read(f),c);return c;};
const U=load('components/UniversalSearch.js'), N=load('components/LauncherNavigation.js');
const row=(kind,id,name,extra={})=>({kind,id,name,...extra});
const command=(id,name,kind='panel')=>row(kind,id,name,{searchText:U.actionKeywords(id)});
const ids=rows=>Array.from(rows,r=>r.id);
const catalogue={apps:[row('app','firefox','Firefox'),row('app','editor','Annotation library viewer')],
    commands:[command('annotation','Screen annotation','action'),command('annotate','Annotate screenshot','action'),command('files','Island files'),command('keys','Keys'),command('terminal','Island terminal'),command('clearClipboard','Clear clipboard','action')],
    settings:[row('setting','launcherOled','OLED black surface',{searchText:'launcher appearance'})],
    windows:[row('window','0x1','Editor window')], workspaces:[row('workspace','2','Workspace 2')],
    media:[row('panel','now-playing','A song')],files:[row('location','/home/me/Projects','Projects',{searchText:'folder bookmark'})],
    clipboard:[row('clip','private','Screen annotation secret')],notifications:[row('notification','secret','Screen annotation notification')]};

test('plain query is global, explicit sigils and legacy qualified apps still work',()=>{
    const modes=[{id:'desk',prefix:'>'},{id:'windows',prefix:'@'},{id:'calculate',prefix:'='},{id:'universal',prefix:'?'},{id:'apps',prefix:''}];
    for (const q of ['', 'annotatite', 'apps: firefox', 'settings: oled']) {
        assert.equal(N.modeFor(q,modes,true,true,true).id,'universal');
        assert.equal(N.termFor(q,modes,true,true,true),q);
    }
    assert.equal(N.modeFor('firefox',modes,true,true,false).id,'apps');
    for (const [q,mode,term] of [['>annotate','desk','annotate'],['/annotate','desk','annotate'],['@editor','windows','editor'],['@i firefox','apps','firefox'],['=2+2','calculate','2+2'],['?files: projects','universal','files: projects']]) {
        assert.equal(N.modeFor(q,modes,true,true,true).id,mode);
        assert.equal(N.termFor(q,modes,true,true,true),term);
    }
});
test('global rank favors intent across sources and understands real-world annotation typo',()=>{
    for(const q of ['annotate','annotatite','annotation','anotaiton','draw','whiteboard'])
        assert.equal(U.collectRanked(catalogue,U.parse(q),[])[0].id,'annotation',q);
    assert.equal(U.collectRanked(catalogue,U.parse('screenshot editor'),[])[0].id,'annotate');
    assert.equal(U.collectRanked(catalogue,U.parse('file manager'),[])[0].id,'files');
    assert.equal(U.collectRanked(catalogue,U.parse('keybinds'),[])[0].id,'keys');
    assert.equal(U.collectRanked(catalogue,U.parse('oled black'),[])[0].id,'launcherOled');
    assert.equal(U.collectRanked(catalogue,U.parse('firefox'),[])[0].id,'firefox');
    assert.equal(U.collectRanked(catalogue,U.parse('annotatite'),[],8,false).length,0);
    assert.equal(U.typoDistance('anotation','annotation'),1);
    assert.equal(U.typoDistance('annotatoin','annotation'),1);
});
test('global suggestions are bounded and never include private contents or destructive actions',()=>{
    const blank=U.collectRanked(catalogue,U.parse(''),[]);
    assert.ok(blank.some(r=>r.id==='annotation'));
    assert.ok(!ids(blank).includes('clearClipboard'));
    assert.ok(!ids(U.collectRanked(catalogue,U.parse('annotation'),[])).includes('private'));
    assert.ok(!ids(U.collectRanked(catalogue,U.parse('annotation'),[])).includes('secret'));
    assert.deepEqual(ids(U.collectRanked(catalogue,U.parse('clip: annotation'),[])),['private']);
    assert.deepEqual(ids(U.collectRanked(catalogue,U.parse('files: projects'),[])),['/home/me/Projects']);
    assert.equal(U.recentKey(catalogue.files[0]),'');
    const recents=[U.recentKey(catalogue.apps[0])];
    assert.equal(U.collectRanked(catalogue,U.parse(''),recents)[0].id,'firefox');
    const large={apps:Array.from({length:2000},(_,i)=>row('app','a'+i,'Editor '+i)),commands:catalogue.commands};
    assert.ok(U.collectRanked(large,U.parse(''),[],8).length<=16);
    assert.equal(U.collectRanked(large,U.parse('annotatite'),[])[0].id,'annotation');
});
test('actual QML default-open function is idempotent even in a scoped mode',()=>{
    const src=read('bar/widgets/DynamicIsland.qml');
    const fn=src.slice(src.indexOf('    function openDefaultLauncher('),src.indexOf('    function openObjectContext(')).replace('(): bool','()');
    let opened=0,focused=0;
    const islandState={openPanel:''}; const LauncherService={defaultMode:'universal',query:'apps: firefox'};
    const root={active:true,focusPanelEntry:()=>focused++,openLauncherMode:m=>{assert.equal(m,'universal');opened++;islandState.openPanel='launcher';return true;}};
    const c=vm.createContext({root,islandState,LauncherService,LockService:{locked:false},HyprlandService:{superAt:12}});
    vm.runInContext(fn,c);
    assert.equal(c.openDefaultLauncher(),true);
    for(let i=0;i<20;i++) assert.equal(c.openDefaultLauncher(),true);
    assert.equal(opened,1);assert.equal(focused,20);assert.equal(LauncherService.query,'apps: firefox');
    assert.equal(c.HyprlandService.superAt,-1);
    c.LockService.locked=true;assert.equal(c.openDefaultLauncher(),false);
});
test('compile actual picker lock callback: catches Cycle 40 missing separator',()=>{
    const s=read('services/IslandFilesService.qml');
    const start=s.indexOf('        function onLockedChanged(): void {');
    assert.ok(start>=0);
    const end=s.indexOf('\n        }',start);
    assert.ok(end>start);
    const callback=s.slice(start,end+10).replace('(): void','()');
    assert.doesNotThrow(()=>new vm.Script(callback));
    // Prove the old code fails the exact same syntax gate.
    const broken=callback.replace('root.pickerMode = ""; root.directory','root.pickerMode = "" root.directory');
    assert.notEqual(broken,callback);
    assert.throws(()=>new vm.Script(broken),SyntaxError);
});
test('single search editor, optional top slot and source chrome use shared metrics',()=>{
    const p=read('bar/island/LauncherPanel.qml'), s=read('services/LauncherService.qml');
    assert.equal((p.match(/id: searchField\b/g)||[]).length,1);
    assert.match(p,/parent: SettingsService.launcherSearchTop \? topSearchSlot : bottomSearchSlot/);
    assert.match(p,/visible: LauncherService.universalStripVisible/);
    assert.match(s,/root.universalStripVisible \? root.universalStripHeight \+ root.gap/);
    assert.match(s,/root.paletteActive \? root.search\(root.query\) : \[\]/);
    assert.match(read('bar/Bar.qml'),/property: "paletteActive"\s+value: island.state.openPanel === "launcher"\s+when: root.live/);
    assert.match(p,/root.contextPanelRequested\("files", \{directory:entry.id\}\)/);
    assert.match(s,/entry.kind === "action" && entry.id === "annotation"\) root.annotationRequested\(\)/);
    for (const key of ['launcherGlobalDefault','launcherGlobalFuzzy','launcherSourceBar','launcherGlobalWeb','launcherSearchTop','launcherEnterHint','launcherSearchLocations']) {
        assert.ok(read('services/SettingsService.qml').includes(`property alias ${key}: config.${key}`));
        assert.ok(read('settings/LauncherSection.qml').includes(`objectName: "setting:${key}"`));
        assert.ok(read('components/SettingsSearch.js').includes(`"id": "${key}"`));
    }
});
