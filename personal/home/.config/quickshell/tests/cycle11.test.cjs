const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const read = f => fs.readFileSync(path.join(__dirname,'..',f),'utf8');
const load = f => {const c = vm.createContext({}); vm.runInContext(read(f),c); return c;};
const context = load('components/LauncherContext.js');
const settings = load('components/SettingsSearch.js');
const confirmation = load('components/SessionConfirmation.js');
const app = id => ({kind:'app', id, name:id});
const clip = {kind:'clip',id:'image',file:'/tmp/a.png',name:'image'};
const ids = rows => Array.from(rows, r=>r.id);
test('context resolves stable identity across reorder but rejects duplicate or missing targets',()=>{
    const a=app('a'), b=app('b'), key=context.identity(a);
    assert.equal(context.resolve([b,a],key),a);
    assert.equal(context.resolve([b],key),null);
    assert.equal(context.resolve([a,{...a}],key),null);
    assert.equal(context.resolve([{kind:'window',id:'a'}],key),null);
});
test('only supported entry types can create a context target',()=>{
    for(const row of [null,{}, {kind:'command',id:'run'}, {kind:'timer',id:''},app(' ')])
        assert.equal(context.identity(row),'');
    assert.notEqual(context.identity({kind:'calculation',name:'5',subtitle:'2+3'}),context.identity({kind:'calculation',name:'5',subtitle:'4+1'}));
});
test('app pin state and action availability derive from the live target',()=>{
    assert.deepEqual(ids(context.actions(app('a'),false)),['primary','pin','copy-name','copy-id']);
    assert.equal(context.actions(app('a'),true)[1].label,'Unpin from dock');
    assert.equal(context.choose([app('a')],context.identity(app('a')),'forget',false),null);
});
test('image-only operations and explicit destructive marker',()=>{
    assert.deepEqual(ids(context.actions(clip,false)),['primary','open-image','forget']);
    assert.deepEqual(ids(context.actions({...clip,file:''},false)),['primary','forget']);
    const key=context.identity(clip);
    const action=context.choose([clip],key,'forget',false).action;
    assert.equal(confirmation.request(action,'',0,1000),'arm');
    assert.equal(confirmation.request(action,'forget',1000,1100),'wait');
    assert.equal(confirmation.request(action,'forget',1000,1300),'run');
    assert.equal(confirmation.request(action,'forget',1000,4000),'arm');
    assert.equal(confirmation.timeoutMs(),3000);
});
test('all supported contexts expose only declared actions',()=>{
    for(const [entry, expected] of [[{kind:'window',id:'1'},['primary','copy-name']],
        [{kind:'emoji',id:'😄'},['primary','copy-name']], [{kind:'setting',id:'music-blur'},['primary','copy-id']],
        [{kind:'calculation',name:'2'},['primary']]]) {
        assert.deepEqual(ids(context.actions(entry,false)),expected);
        for(const id of expected) assert.equal(context.choose([entry],context.identity(entry),id,false).entry,entry);
    }
});
test('context navigation wraps, including empty and invalid selections',()=>{
    for(let n=1;n<=12;n++) for(let i=0;i<n;i++) for(const d of [-1,1])
        assert.equal(context.step(Array(n),i,d),(i+d+n)%n);
    assert.equal(context.step([],-1,1),-1);
    assert.equal(context.step([1,2],-1,-1),1);
    assert.equal(context.step([1,2],99,1),0);
});
test('context chord requires exact modifier and ignores IME composition',()=>{
    const qt={ControlModifier:4,Key_Period:46};
    assert.equal(context.chord({key:46,modifiers:4},qt,false),true);
    assert.equal(context.chord({key:46,modifiers:4},qt,true),false);
    for(const modifiers of [0,1,2,5,6,8]) assert.equal(context.chord({key:46,modifiers},qt,false),false);
});
test('launcher settings destinations reuse the settings catalogue and ranking',()=>{
    assert.equal(settings.launcherMatches('',s=>s).length,0);
    const rows=settings.launcherMatches('spotify blur',s=>s);
    assert.equal(rows[0].id,'music-blur');
    for(const query of ['blur','workspace','animation','dock','wallpaper','settings','corner'])
        for(const row of settings.launcherMatches(query,s=>s)) assert.ok(settings.destination(row.id));
    assert.equal(settings.launcherMatches('Zzz-unmatched',s=>s).length,0);
});
test('launcher settings dispatch follows the existing island ownership path',()=>{
    assert.match(read('services/LauncherService.qml'),/SettingSearch\.launcherMatches\(term/);
    assert.match(read('bar/island/LauncherPanel.qml'),/root\.settingRequested\(entry\.id\)/);
    assert.match(read('bar/widgets/DynamicIsland.qml'),/onSettingRequested: settingId => \{\s*root\.close\(\)\s*root\.settingRequested\(settingId\)/);
    assert.match(read('shell.qml'),/function onSettingRequested\(settingId: string\): void \{\s*settingsWindow\.openSetting\(settingId\)/);
});
test('context menu checks live target and closes on query change, Escape and destruction',()=>{
    const qml=read('bar/island/LauncherPanel.qml');
    assert.match(qml,/Context\.choose\(root\.results, root\.contextKey, id/);
    assert.match(qml,/root\.contextQuery !== LauncherService\.query/);
    assert.match(qml,/Keys\.onEscapePressed: event => \{[\s\S]*?event\.accepted = root\.contextActive/);
    assert.match(qml,/Component\.onDestruction: \{\s*root\.contextKey = ""\s*LauncherService\.helpOpen = false\s*LauncherService\.contextOpen = false/);
    assert.match(qml,/acceptedButtons: Qt\.LeftButton \| Qt\.RightButton/);
    assert.match(qml,/readOnly: root\.contextActive/);
    assert.match(qml,/onActiveFocusChanged: if \(!activeFocus\) root\.clearContextConfirmation\(\)/);
});
test('desk contexts expose live controls and never dispatch an unsupported action',()=>{
    const row={kind:'toggle',id:'wifi',name:'Wi-Fi',panel:'wifi',active:true};
    assert.deepEqual(ids(context.actions(row,false)),['primary','details','copy-name']);
    assert.deepEqual(ids(context.actions({...row,panel:''},false)),['primary','copy-name']);
    assert.equal(context.choose([row],context.identity(row),'forget',false),null);
    const wipe={kind:'action',id:'clearClipboard'};
    assert.equal(context.actions(wipe,false)[0].destructive,true);
    assert.equal(context.actions({kind:'action',id:'music'},false)[0].destructive,false);
    assert.deepEqual(ids(context.actions({kind:'mode',id:'desk'},false)),['primary','copy-sigil']);
    assert.deepEqual(ids(context.actions({kind:'panel',id:'controls'},false)),['primary','copy-name']);
});
test('numbered context actions are exact, bounded, and ignore composition',()=>{
    const qt={AltModifier:8,Key_1:49};
    for(let n=0;n<=12;n++) for(let k=48;k<=59;k++) {
        const expected=k>=49&&k-49<Math.min(n,9)?k-49:-1;
        assert.equal(context.numberedAction({key:k,modifiers:8},qt,false,Array(n)),expected);
        assert.equal(context.numberedAction({key:k,modifiers:9},qt,false,Array(n)),-1);
        assert.equal(context.numberedAction({key:k,modifiers:8},qt,true,Array(n)),-1);
    }
});
test('all seven local modes have nonoverlapping Alt chords',()=>{
    const qt={AltModifier:8}; for(const ch of 'ADWCETM') qt['Key_'+ch]=ch.charCodeAt(0);
    const ids=['apps','desk','windows','clipboard','emoji','timer','calculate'];
    for(const [i,ch] of [...'ADWCETM'].entries()) {
        assert.equal(context.modeChord({key:qt['Key_'+ch],modifiers:8},qt,false),ids[i]);
        assert.equal(context.modeChord({key:qt['Key_'+ch],modifiers:0},qt,false),'');
        assert.equal(context.modeChord({key:qt['Key_'+ch],modifiers:8},qt,true),'');
    }
});
test('explicit settings browse exposes every indexed destination without changing settings',()=>{
    const rows=settings.launcherMatches('',s=>s,true);
    assert.deepEqual(ids(rows), Array.from(vm.runInContext("targets", settings), target=>target.id));
    assert.ok(rows.length >= 160); // retain a meaningful catalogue, not a historical literal
    assert.equal(new Set(rows.map(x=>x.id)).size,rows.length);
    for(const row of rows) assert.ok(settings.destination(row.id));
    assert.equal(settings.launcherMatches('spotify blur',s=>s,true)[0].id,'music-blur');
});
test('Super+X is open-only and uses the same native island without an ambiguous toggle',()=>{
    const cmd=read('Commands.qml'), island=read('bar/widgets/DynamicIsland.qml');
    const fn=cmd.split('function launch(): string {')[1].split('function search')[0];
    assert.match(fn,/openLauncherMode\("apps"\)/); assert.doesNotMatch(fn,/toggleApps/);
    assert.match(island,/function openLauncherMode[\s\S]*?LauncherService\.contextOpen = false[\s\S]*?root\.open\("launcher"\)/);
    assert.match(island,/HyprlandService\.superAt = -1/);
    assert.match(read('scripts/launcher_bindings.py'),/"X": \("launch",\)/);
    const a=load('components/ShortcutActions.js');
    const bind={description:'Quickshell · Open applications (direct IPC)',dispatcher:'exec',arg:'qs -p /home/test/.config/quickshell/shell.qml ipc call panel launch'};
    assert.equal(a.plan(bind,[],[bind]).action,'launcherOpen');
    assert.equal(a.plan({...bind,arg:'qs ipc call panel apps'},[],[{...bind,arg:'qs ipc call panel apps'}]).reason,'Different command');
});
test('desk toggles reuse live services, remain open, and clipboard wipe cannot bypass context confirmation',()=>{
    const service=read('services/LauncherService.qml'), qml=read('bar/island/LauncherPanel.qml');
    assert.match(service,/kind: tile\.closes \? "action" : "toggle"/);
    assert.match(service,/entry\.kind === "action" \|\| entry\.kind === "toggle"/);
    assert.match(qml,/entry\.kind === "toggle"\) \{\s*LauncherService\.activate\(entry\)\s*return/);
    assert.match(qml,/entry\.id === "clearClipboard" && !confirmed/);
    assert.match(read('services/ControlsService.qml'),/SettingsService\.set\("musicWallpaper", !SettingsService\.musicWallpaper\)/);
});
test('extra shortcut descriptions dispatch only their declared panel or search action',()=>{
    const a=load('components/ShortcutActions.js');
    const rows=Object.entries(vm.runInContext('extraDirect',a));
    assert.ok(rows.length >= 50);
    for (const name of ["Island terminal", "Island files", "Changelog"])
        assert.ok(rows.some(([description])=>description===`Quickshell · ${name} (direct IPC)`));
    for(const [description, spec] of rows){
        const bind={description,dispatcher:'exec',arg:'qs -p /home/test/.config/quickshell/shell.qml '+spec.suffix};
        assert.equal(a.plan(bind,[],[bind]).action,spec.action);
        const wrong={...bind,arg:'kitty'};
        assert.equal(a.plan(wrong,[],[wrong]).reason,'Different command');
    }
});
