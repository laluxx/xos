const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const read = f => fs.readFileSync(path.join(__dirname,'..',f),'utf8');
const load = f => { const c=vm.createContext({}); vm.runInContext(read(f),c); return c; };
const u=load('components/UniversalSearch.js');
const setting=load('components/SettingsSearch.js');
const ids=rows=>Array.from(rows,r=>r.id);
const row=(kind,id,name=id,extra={})=>({kind,id,name,...extra});
const parse=s=>u.parse(s);
test('aliases are exact, case insensitive, preserve literal colons and do not use prototype properties',()=>{
    for(const [q,source] of [['app: emacs','apps'],['WIN: editor','windows'],['setting: blur','settings'],['ws: 1','workspaces'],['music: song','media'],['clip: text','clipboard'],['cmd: lock','commands'],['recent:','recent']]) assert.equal(parse(q).source,source);
    for(const q of ['unknown: x','constructor: test','https://a.test','toString: x']) {assert.equal(parse(q).source,'all'); assert.equal(parse(q).term,q);}
    for(const source of ['all','apps','clipboard','recent']) for(const fuzzy of [true,false]) {
        const result=parse(u.format(source,'hello world',fuzzy)); assert.equal(result.source,source); assert.equal(result.term,'hello world'); assert.equal(result.fuzzy,fuzzy);
    }
});
test('literal defaults, accents, unordered terms and fuzzy opt-in',()=>{
    const r=row('app','firefox','Fírefox',{subtitle:'Web Browser'});
    assert.ok(u.score(r,'firefox',false)>u.score(r,'fire',false));
    assert.ok(u.score(r,'browser fire',false)>0);
    assert.equal(u.score(r,'ffx',false),-1); assert.ok(u.score(r,'ffx',true)>0);
    assert.equal(u.score(r,'xyz',true),-1); assert.equal(u.score(r,'[',true),-1);
});
test('all source results stay grouped, capped, and deduplicated with original payloads',()=>{
    const apps=Array.from({length:30},(_,i)=>row('app','a'+i,'Test '+i,{argv:['a',String(i)]}));
    const s=row('setting','s','Test'), clip=row('clip','private','Test');
    const c={apps:[apps[0],...apps],settings:[s],clipboard:[clip]};
    const all=u.collect(c,parse('test'),[],3); assert.deepEqual(ids(all),['a0','a1','a2','s']);
    assert.equal(all[1].argv[1],'1'); assert.equal(all[0].source,'apps');
    assert.equal(u.collect(c,parse('apps: test'),[],3).length,30);
    assert.deepEqual(ids(u.collect(c,parse('clip: test'),[])),['private']);
});
test('settings keywords survive projection and find existing spectrum controls',()=>{
    const catalogue={settings:setting.launcherMatches('',x=>x,true)};
    const rows=u.collect(catalogue,parse('settings: desktop edge cava'),[]);
    assert.deepEqual(ids(rows),['desktop-spectrum']);
    assert.ok(ids(u.collect(catalogue,parse('settings: spotify blur'),[])).includes('music-blur'));
});
test('recent history is bounded, deduplicated, and excludes private and executable payloads',()=>{
    let h=[]; const publicRow=row('app','emacs');
    for(const r of [row('clip','secret'),row('command','run'),row('window','window'),row('panel','now-playing'),row('action','clearClipboard')]) assert.equal(u.remember(h,r).length,0);
    for(let i=0;i<60;i++) h=u.remember(h,row('app','a'+i));
    assert.equal(h.length,40); h=u.remember(h,publicRow); h=u.remember(h,publicRow); assert.equal(h.length,40);
    assert.equal(h[0],u.recentKey(publicRow));
    const data={apps:[publicRow,row('app','a59'),row('app','a0')],clipboard:[row('clip','secret')]};
    assert.deepEqual(ids(u.collect(data,parse('recent:'),h)),['emacs','a59']);
});
test('group navigation wraps only through actual group boundaries',()=>{
    const r=[{source:'apps'},{source:'apps'},{source:'settings'},{source:'media'},{source:'media'}];
    assert.equal(u.groupStep(r,1,1),2); assert.equal(u.groupStep(r,4,1),0);
    assert.equal(u.groupStep(r,0,-1),3); assert.equal(u.groupStep([],0,1),-1);
});
test('filter cycling excludes disabled clipboard and chords are composition-safe',()=>{
    let s='all'; const seen=[]; do {s=u.cycle(s,false);seen.push(s);}while(s!=='all');
    assert.ok(!seen.includes('clipboard')); assert.ok(seen.includes('recent'));
    const qt={ControlModifier:4,AltModifier:8,Key_S:83,Key_R:82,Key_N:78,Key_P:80};
    assert.equal(u.chord({modifiers:4,key:83},qt,false),'source');
    assert.equal(u.chord({modifiers:8,key:78},qt,false),'next-group');
    assert.equal(u.chord({modifiers:8,key:78},qt,true),'');
    assert.equal(u.chord({modifiers:12,key:83},qt,false),'');
});
test('workspace actions resolve to existing service and universal accepts plain and explicit queries',()=>{
    const service=read('services/LauncherService.qml'), panel=read('bar/island/LauncherPanel.qml');
    assert.match(service,/case "universal": \{[\s\S]*?root.universal\(raw\)/);
    assert.match(service,/HyprlandService.focus\(id\)/);
    assert.match(service,/SettingsService.clipboardHistory[\s]*\? root.clipboard/);
    assert.match(panel,/root\.chooseSource\(Universal\.cycle/);
    assert.match(panel,/LauncherService\.rememberAction\(entry\)/);
    assert.match(read('components/LauncherContext.js'),/case "workspace": return/);
    assert.match(read('services/SettingsService.qml'),/universal: "\?"/);
});

test('universal mode has a local and conflict-aware global entry point',()=>{
    const c=load('components/LauncherContext.js');
    assert.equal(c.modeChord({key:85,modifiers:8},{Key_U:85,AltModifier:8},false),'universal');
    assert.match(read('scripts/extended_bindings.py'),/'U': \('open', 'screentime'\)/);
    assert.match(read('components/ShortcutActions.js'),/search-universal/);
});
