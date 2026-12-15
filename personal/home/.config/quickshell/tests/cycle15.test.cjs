const test = require('node:test'), assert = require('node:assert/strict');
const fs = require('node:fs'), path = require('node:path'), vm = require('node:vm');
const read = f => fs.readFileSync(path.join(__dirname,'..',f),'utf8');
const load = f => { const c=vm.createContext({}); vm.runInContext(read(f),c); return c; };
const p = load('components/LauncherPreview.js'), k=load('components/Keymap.js');
const row = (kind,id='id',extra={}) => ({kind,id,name:'Title',subtitle:'Details',...extra});
const fact = (m,label) => m.facts.find(f=>f.label===label)?.text;

test('preview defaults preserve ordinary application mode, with reversible local overrides',()=>{
    for (const mode of ['apps','universal','windows','clipboard','emoji']) {
        assert.equal(p.requested('universal',-1,mode,false,false),mode==='universal');
        assert.equal(p.requested('always',-1,mode,false,false),mode!=='emoji');
        assert.equal(p.requested('off',1,mode,false,false),mode!=='emoji');
        assert.equal(p.requested('always',0,mode,false,false),false);
        assert.equal(p.requested('always',1,mode,true,false),false);
        assert.equal(p.requested('always',1,mode,false,true),false);
    }
});
test('adaptive inspector never overlaps or exceeds the result region',()=>{
    let cases=0;
    for(let w=0;w<=1600;w+=8) for(let h=0;h<=800;h+=8) for(const gap of [0,4,12,24,100]) {
        const g=p.layout(w,h,true,gap); cases++;
        assert.ok(g.width>=0 && g.width<=w && g.height>=0 && g.height<=h);
        assert.ok(g.right>=0 && g.right<=w && g.bottom>=0 && g.bottom<=h);
        if(g.kind==='side'){assert.ok(g.right>=g.width);assert.equal(g.bottom,0);assert.ok(w-g.right>=400);}
        if(g.kind==='compact'){assert.ok(g.bottom>=g.height);assert.equal(g.right,0);assert.ok(h-g.bottom>=80);}
    }
    assert.equal(cases,101505);
});
test('layout degrades predictably when space or dimensions are invalid',()=>{
    assert.equal(p.layout(900,400,true).kind,'side');assert.equal(p.layout(600,400,true).kind,'compact');
    for(const [w,h] of [[0,400],[600,100],[NaN,400],[Infinity,400],[900,-5]]) assert.equal(p.layout(w,h,true).kind,'none');
    assert.equal(p.layout(1000,400,false).kind,'none');
});
test('private previews require explicit source, never aggregate or recent search',()=>{
    for(const mode of ['apps','universal','clipboard','windows']) for(const source of ['all','clipboard','notifications','recent','apps']) {
        assert.equal(p.permitted(row('clip'),mode,source),mode==='clipboard'||mode==='universal'&&source==='clipboard');
        assert.equal(p.permitted(row('notification'),mode,source),mode==='universal'&&source==='notifications');
        if(!p.permitted(row('clip'),mode,source))assert.equal(p.model(row('clip'),mode,source,{body:'secret',picture:'file:///private'}),null);
    }
});
test('application metadata is bounded and reflects live dock data, including zero windows',()=>{
    const m=p.model(row('app','kitty.desktop',{categories:['System','Terminal'],exec:'kitty %U',genericName:'Terminal emulator'}),'apps','all',{pinned:true,windows:0,picture:'image://icon/kitty'});
    assert.equal(fact(m,'Running windows'),'0');assert.equal(fact(m,'Dock'),'Pinned');assert.equal(fact(m,'Executable'),'kitty %U');
    assert.equal(fact(m,'Category'),'System · Terminal');assert.equal(m.picture,'image://icon/kitty');
    assert.equal(fact(p.model(row('app','id',{categories:'invalid'}),'apps','all'), 'Category'),undefined);
});
test('read-only settings preview preserves real values and does not invent unavailable values',()=>{
    const m=p.model(row('setting','music-blur'),'universal','settings',{reading:'72%',disabled:true});
    assert.equal(fact(m,'Current value'),'72%');assert.equal(fact(m,'Availability'),'Enable music wallpaper first');
    assert.equal(fact(p.model(row('setting'),'universal','settings'),'Current value'),undefined);
});
test('media identity changes with track, and other same-name entries retain distinct identities',()=>{
    const a=row('panel','now-playing',{mediaKey:'track-a',playing:true});const b={...a,mediaKey:'track-b'};
    assert.notEqual(p.key(a),p.key(b));assert.equal(p.key(a),p.key({...a,playing:false}));
    assert.notEqual(p.key(row('app')),p.key(row('window')));
    const m=p.model(a,'universal','media',{album:'Album',player:'Spotify',picture:'https://example.test/art.jpg'});
    assert.equal(m.kind,'media');assert.equal(fact(m,'Playback'),'Playing');assert.equal(fact(m,'Album'),'Album');
});
test('untrusted text is length bounded and control marks removed, without interpreting markup',()=>{
    assert.equal(p.clean('a\u202eb\u0000c'),'abc');assert.equal(p.clean('<b>text</b>'),'<b>text</b>');
    const m=p.model(row('notification','n',{name:'x'.repeat(900),searchText:'y'.repeat(1000)}),'universal','notifications');
    assert.equal(m.title.length,400);assert.equal(fact(m,'Message').length,600);
});
test('annotations remain cheap and have no private payload',()=>{
    assert.equal(p.annotation(row('app','a',{terminal:true})),'Terminal');assert.equal(p.annotation(row('toggle','t',{active:false})),'Off');
    assert.equal(p.annotation(row('window','w',{minimized:true})),'Minimized');assert.equal(p.annotation(row('clip','private',{name:'secret'})),'');
});
test('preview key is discoverable, non-repeating and gated out of context/help',()=>{
    const qt={Key_I:73,AltModifier:2,ControlModifier:1,NoModifier:0};const e={key:73,modifiers:2};
    assert.equal(k.match(k.layout('launcher',{preview:true}),e,qt).id,'preview');
    assert.equal(k.match(k.layout('launcher',{preview:true}),{...e,isAutoRepeat:true},qt).run,false);
    for(const scope of ['context','help','dock','session'])assert.equal(k.match(k.layout(scope,{preview:true}),e,qt),null);
    assert.equal(k.match(k.layout('launcher',{}),e,qt),null);
});
test('inspector integration uses a URL loader, current target, and plain text without a capture process',()=>{
    const panel=read('bar/island/LauncherPanel.qml'),qml=read('components/LauncherInspector.qml');
    assert.match(panel,/source: "\.\.\/\.\.\/components\/LauncherInspector\.qml"/);
    assert.match(panel,/item.detail = Qt.binding\(\(\) => root.inspect\(root.selectedEntry\)\)/);
    assert.match(panel,/LockService.locked \|\| !Preview.permitted/);
    assert.match(panel,/entry.mediaKey !== LauncherService.mediaKey\(\)/);
    assert.match(qml,/loadedPicture = ""/);assert.match(qml,/interval: 110/);
    assert.match(qml,/textFormat: Text.PlainText/);assert.doesNotMatch(qml,/Process\s*\{|forceActiveFocus|Screencopy/);
    assert.match(panel,/LauncherService.previewOverride = -1/);
});
test('all live-setting reading IDs exist and new preferences have destinations',()=>{
    const panel=read('bar/island/LauncherPanel.qml'),settings=load('components/SettingsSearch.js');
    const catalogue=settings.launcherMatches('',x=>x,true);const ids=new Set(Array.from(catalogue,r=>r.id));
    const body=panel.slice(panel.indexOf('function settingReading'),panel.indexOf('function inspect'));
    for(const m of body.matchAll(/case "([^"]+)":/g))assert.ok(ids.has(m[1]),m[1]);
    for(const id of ['launcher-preview-mode','launcher-preview-width','launcher-annotations']){
        assert.ok(ids.has(id));assert.ok(read('settings/LauncherSection.qml').includes('setting:'+id));
    }
    assert.ok(ids.size >= 166);
});
