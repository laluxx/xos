const test = require('node:test'), assert = require('node:assert/strict');
const fs = require('node:fs'), path = require('node:path'), vm = require('node:vm');
const read = f => fs.readFileSync(path.join(__dirname,'..',f),'utf8');
const load = f => {const c=vm.createContext({});vm.runInContext(read(f),c);return c};
const m=load('components/LauncherMetrics.js'), u=load('components/UniversalSearch.js');
const focus=load('components/DesktopFocus.js'), shortcut=load('components/ShortcutActions.js');
const array=x=>JSON.parse(JSON.stringify(x));

test('desktop focus selects only an existing focused or primary monitor',()=>{
    const a={'DP-1':{},'HDMI-A-1':{}};
    assert.equal(focus.screenFor(a,'DP-1','HDMI-A-1'),'DP-1');
    assert.equal(focus.screenFor(a,'missing','HDMI-A-1'),'HDMI-A-1');
    assert.equal(focus.screenFor(a,'missing','missing'),'');
    assert.equal(focus.screenFor({},'toString','constructor'),'');
    assert.equal(focus.screenFor(null,'DP-1',''),'');
});
test('desktop focus exits on compositor context changes but not ordinary focus events',()=>{
    for(const e of ['workspacev2','activespecialv2','openwindow','focusedmon']) assert.equal(focus.shouldLeave(e,''),true);
    for(const e of ['activewindow','activewindowv2','closewindow','urgent','windowtitlev2']) assert.equal(focus.shouldLeave(e,''),false);
    assert.equal(focus.shouldLeave('fullscreen','1'),true);assert.equal(focus.shouldLeave('fullscreen','0'),false);
});
test('desktop focus shares one service, protects lock and capture, never mutates windows',()=>{
    const svc=read('services/DesktopService.qml'), shell=read('shell.qml'), cmd=read('Commands.qml'), controls=read('services/ControlsService.qml');
    const body=svc.slice(svc.indexOf('function toggleFocus()'),svc.indexOf('// True while the inspector'));
    assert.match(body,/LockService.locked/);assert.match(body,/CaptureService.active/);assert.match(body,/root.leaveFocus\(\)/);
    assert.match(body,/FocusPolicy.screenFor/);assert.match(body,/HyprlandService.superAt = -1/);
    assert.doesNotMatch(body,/moveClient|minimize|focusWindow|Hyprland.dispatch/);
    assert.match(cmd,/function desktop\(\)[\s\S]*?DesktopService.toggleFocus\(\)/);
    assert.match(shell,/case "desktopFocus"[\s\S]*?DesktopService.toggleFocus\(\)/);
    assert.match(controls,/key: "desktopFocus"[\s\S]*?action: \(\) => DesktopService.toggleFocus\(\)/);
    assert.match(shell,/LockService.locked && DesktopService.desktopFocused/);
});
test('desktop reveal uses existing top layer and leaves arrangement separate',()=>{
    const q=read('desktop/Desktop.qml');assert.match(q,/foreground: root.editing \|\| root.focusedDesktop/);
    assert.match(q,/WlrLayershell.layer: root.foreground \? WlrLayer.Top : WlrLayer.Bottom/);
    assert.match(q,/active: root.ownsKeyboard/);assert.match(q,/if \(root.focusedDesktop\) DesktopService.leaveFocus/);
    assert.match(q,/width: root.focusedDesktop \? surface.width : root.width/);
    assert.match(q,/active: root.editing\s+sourceComponent: lattice/);
    assert.match(q,/visible: root.foreground && root.raised/);
});
test('Super+D IPC binding is directly executable and distinguishes the wrong command',()=>{
    const row={description:'Quickshell · Desktop focus (direct IPC)',key:'D',modmask:64,dispatcher:'exec',arg:'qs -p /home/test/shell.qml ipc call panel desktop'};
    assert.equal(shortcut.plan(row,[],[row]).action,'desktopFocus');
    const other={...row,arg:'qs ipc call panel toggle session'};
    assert.equal(shortcut.plan(other,[],[other]).reason,'Different command');
    assert.match(read('docs/hyprland-cycle16.lua'),/SUPER \+ D/);
    assert.match(read('services/ShortcutService.qml'),/"Shell · Toggle desktop focus": "SUPER \+ D"/);
});
test('density defaults preserve the reference proportions and all icons fit rows',()=>{
    assert.deepEqual(array(m.density('normal')),{row:57,spacing:4,icon:38,inset:14,gap:14});
    assert.deepEqual(array(m.density('unknown')),array(m.density('normal')));
    for(const name of ['compact','normal','comfortable']) {const d=m.density(name);assert.ok(d.icon+8<=d.row);assert.ok(d.spacing>=0);}
    for(let v=-100;v<2000;v++) assert.ok(m.width(v)>=480&&m.width(v)<=800);
    assert.equal(m.width(NaN),600);assert.equal(m.iconPixels(38,2),76);assert.equal(m.iconPixels(38,1.25),48);
    assert.equal(m.iconPixels(38,Infinity),38);
});
test('stored history accepts canonical public identities only and deduplicates',()=>{
    const valid=['app','setting','panel','workspace','toggle'].map(k=>JSON.stringify([k,'sample']));
    const invalid=['clip','notification','window','command','calculation','emoji','action'].map(k=>JSON.stringify([k,'secret']));
    assert.deepEqual(array(u.cleanRecent([...valid,...valid,...invalid,'invalid',JSON.stringify(['panel','now-playing']),JSON.stringify(['app','a\n']),JSON.stringify(['app','']),JSON.stringify(['app','x'.repeat(900)])])),valid);
    assert.equal(u.cleanRecent(Array.from({length:100},(_,i)=>JSON.stringify(['app','id'+i]))).length,40);
    assert.equal(u.cleanRecent({secret:'payload'}).length,0);
});
test('prepared search preserves the previous ranking semantics',()=>{
    function original(row,term,fuzzy){
        const name=u.normalize(row.name), words=u.normalize(term).split(/\s+/).filter(Boolean);
        const details=u.normalize([row.subtitle,row.id,row.searchText,row.keywords,row.genericName,row.comment].filter(Boolean).join(' '));let points=0;
        for(const word of words){if(name===word)points+=100;else if(name.startsWith(word))points+=65;else if(name.split(/[\s_.:/-]+/).some(p=>p.startsWith(word)))points+=45;else if(name.includes(word))points+=30;else if(details.includes(word))points+=15;else if(fuzzy){const s=u.subsequence(word,name);if(s<0)return -1;points+=s;}else return -1;}
        if(words.length&&name===words.join(' '))points+=100;return points;
    }
    const rows=['Firefox','Firefox Developer Edition','Émâcs','Music wallpaper','Kitty / Terminal',''].map((name,i)=>({name,id:String(i),subtitle:'browser editor',searchText:'spotify audio',keywords:'desktop terminal'}));
    for(const row of rows)for(const term of ['', 'firefox','fire','ffx','edition','éM','browser fire','kitty terminal','spotify','missing','[','desktop'])for(const fuzzy of [true,false]) assert.equal(u.scorePrepared(row,u.prepare(term,fuzzy)),original(row,term,fuzzy));
});
test('new settings have one destination and live values, history is opt-in and machine local',()=>{
    const svc=read('services/SettingsService.qml'), launcher=read('services/LauncherService.qml'), panel=read('bar/island/LauncherPanel.qml'), settings=read('settings/LauncherSection.qml');
    for(const id of ['launcher-width','launcher-density','launcher-keep-recent']) {
        assert.ok(settings.includes('setting:'+id));assert.ok(panel.includes('case "'+id+'"'));
    }
    assert.match(svc,/property bool launcherKeepRecent: false/);assert.match(svc,/"emojiTone", "launcherKeepRecent"/);
    assert.match(launcher,/!root.recentLoaded \|\| !SettingsService.arrived/);
    assert.match(launcher,/root.recentReady && SettingsService.launcherKeepRecent/);
    assert.match(launcher,/history.recent = Universal.cleanRecent\(next\)/);
    assert.match(launcher,/function clearRecent\(\)/);
});
