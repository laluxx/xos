const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const root = path.join(__dirname, '..');
const read = file => fs.readFileSync(path.join(root, file), 'utf8');
function load(name) { const ctx = vm.createContext({}); vm.runInContext(read('components/'+name+'.js'), ctx); return ctx; }
const search = load('SettingsSearch'), presentation = load('IslandPresentation');
const targets = vm.runInContext('targets', search);
const panel = read('settings/SettingsPanel.qml');
const sections = [...panel.matchAll(/\{ id: "(\w+)", category: "\w+", icon: "[^"]+", label: Tr.t\("([^"]+)"\),([\s\S]*?)page: \w+Page \}/g)].map(m => ({id:m[1], label:m[2], icon:'', tabs:[...m[3].matchAll(/\{ id: "([^"]+)", label: Tr.t\("([^"]+)"\) \}/g)].map(t=>({id:t[1],label:t[2]})), keywords:'', blurb:''}));
const results = q => search.find(sections,q,x=>x);

test('each exact settings destination has a unique real row and valid page/tab',()=>{
    const files=fs.readdirSync(path.join(root,'settings')).filter(n=>n.endsWith('.qml'));
    const ids=files.flatMap(f=>[...read('settings/'+f).matchAll(/objectName: "setting:([^"\n]+)"/g)].map(m=>m[1]));
    assert.ok(targets.length >= 166); assert.equal(new Set(ids).size,ids.length);
    assert.equal(new Set(targets.map(t=>t.id)).size,targets.length);
    for (const t of targets) {
        assert.ok(ids.includes(t.id),t.id);
        const section=sections.find(s=>s.id===t.section); assert.ok(section,t.id);
        if(t.tab) assert.ok(section.tabs.some(tab=>tab.id===t.tab),t.id);
        assert.ok(results(t.label).some(r=>r.id===t.id),t.id);
        if(t.fallback) assert.ok(targets.some(row=>row.id===t.fallback&&row.section===t.section&&row.tab===t.tab));
    }
});
test('search ranks exact wallpaper and motion controls; tabless pages are searchable',()=>{
    assert.equal(results('artwork zoom')[0].id,'music-zoom');
    assert.equal(results('dock icon size')[0].id,'dock-icon-size');
    assert.ok(results('spotify blur').some(r=>r.id==='music-blur'));
    assert.ok(results('window rounding').some(r=>r.id==='window-rounding'));
    assert.equal(results('unmatched-gibberish').length,0);
    assert.equal(results('  ').length,0);
});
test('search supports translated labels and deterministic selection',()=>{
    assert.ok(search.find(sections,'custom translation',x=>x==='Artwork zoom'?'Custom translation':x).some(r=>r.id==='music-zoom'));
    const rows=results('spotify');
    assert.ok(rows.length>2);
    assert.equal(search.select(rows,rows[2].id),rows[2].id);
    assert.equal(search.step(rows,rows[0].id,-1),rows.at(-1).id);
    assert.equal(search.step([],null,1),'');
});
test('hidden controls never receive focus; disabled controls are ignored',()=>{
    const child={visible:true,enabled:true,width:100,height:20,objectName:'setting:music-blur',activeFocusOnTab:true};
    const hidden={visible:false,children:[child]};
    assert.equal(search.anchor(hidden,'music-blur'),null);
    const group={visible:true,enabled:true,children:[{...child,enabled:false},child]};
    assert.equal(search.anchor(group,'music-blur').objectName,child.objectName);
    assert.equal(search.focusable(group),child);
    assert.equal(search.focusable({...child,opacity:0}),null);
});
test('scroll reveal is minimal, bounded and handles oversized targets',()=>{
    assert.equal(search.revealOffset(100,200,1000,150,20,10),100);
    assert.equal(search.revealOffset(100,200,1000,400,20,10),230);
    assert.equal(search.revealOffset(100,200,1000,50,20,10),40);
    assert.equal(search.revealOffset(100,200,1000,920,300,10),800);
    assert.equal(search.revealOffset(0,200,100,50,20,10),0);
    assert.equal(search.revealOffset(0,200,1000,NaN,20,10),0);
});
test('all layer combinations preserve user panels and application notifications',()=>{
    for(let mask=0;mask<64;mask++){
        const [active,panel,notification,reload,transient,summary]=Array.from({length:6},(_,i)=>Boolean(mask&(1<<i)));
        const expected=!active?'modules':panel?'panel':notification?'notification':reload||transient?'osd':summary?'summary':'modules';
        assert.equal(presentation.layer(active,panel,notification,reload,transient,summary),expected);
    }
});
test('style weights are bounded under all sampled overshoots and simultaneous retargets',()=>{
    for(let a=-20;a<=120;a++) for(let b=-20;b<=120;b++){
        const w=presentation.weights(a/100,b/100), values=Object.values(w);
        assert.ok(values.every(v=>v>=0&&v<=1)); assert.ok(Math.abs(values.reduce((x,y)=>x+y)-1)<1e-12);
    }
    assert.equal(presentation.weights(1,0).unified,1); assert.equal(presentation.weights(0,1).spread,1);
    assert.equal(presentation.weights(0,0).grouped,1);
    assert.equal(presentation.weights(NaN,Infinity).grouped,1);
});
test('reload feedback uses actual reload signals and only suppresses an accepted popup',()=>{
    const shell=read('shell.qml'), state=read('bar/island/IslandState.qml');
    assert.match(shell,/function onReloadCompleted\(\)/); assert.match(shell,/function onReloadFailed\(errorString: string\)/);
    assert.match(shell,/island\.state\.requestReload\(failed\)\)\s*Quickshell\.inhibitReloadPopup\(\)/);
    assert.doesNotMatch(shell,/pragma Env QS_NO_RELOAD_POPUP/);
    assert.match(state,/onShowingReloadChanged/); assert.match(state,/reloadDeadline\.restart\(\)/);
    assert.match(state,/Presentation\.layer\(/);
    assert.match(read('bar/widgets/DynamicIsland.qml'),/Reload failed · see log/);
});
test('dock launcher reflects authoritative panel state and bar weights follow semantic geometry',()=>{
    assert.match(read('shell.qml'),/launcherOpen: live && \(root\.island\?\.state\.openPanel === "launcher"\)/);
    assert.match(read('dock/Dock.qml'),/!root\.launcherOpen/);
    assert.match(read('bar/Bar.qml'),/Presentation\.weights\(root\.unifiedMix, root\.spreadMix\)/);
    assert.match(read('bar/Bar.qml'),/opacity: root\.edgeToEdge \? 1 : root\.unifiedWeight/);
});
test('settings search uses production controls, no hidden preference mutation, and shared scrollbar',()=>{
    assert.match(panel,/Actions\.activation\(event, Qt\)/); assert.match(panel,/Search\.anchor\(pageLoader\.item, request\.anchor\)/);
    assert.match(panel,/request\.fallback && !SettingsService\.musicWallpaper/);
    assert.doesNotMatch(panel,/SettingsService\.set\(/);
    assert.match(panel,/LauncherScrollBar/); assert.match(panel,/revealScroll\.restart\(\)/);
    assert.match(read('Commands.qml'),/root\.preferencesWindow\.openSetting\(id\)/);
});
test('settings have no direct Qt number/color animations and page fade starts after load',()=>{
    for(const name of fs.readdirSync(path.join(root,'settings')).filter(n=>n.endsWith('.qml')))
        assert.doesNotMatch(read('settings/'+name),/\b(?:NumberAnimation|ColorAnimation)\s*\{/,name);
    assert.match(panel,/onLoaded: \{\s*pageLoader\.item\.tab/);
    assert.match(panel,/onPresentationKeyChanged: if \(pagePresentation\) pagePresentation\.restart\(\)/);
    assert.match(panel,/if \(Theme\.motion > 0\) pageFade\.restart\(\)/);
});
