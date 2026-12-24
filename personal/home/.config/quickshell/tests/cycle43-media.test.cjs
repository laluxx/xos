const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const I = require('../components/MediaInteraction.js');
const U = vm.createContext({}); vm.runInContext(fs.readFileSync(path.join(__dirname,'..','components','UniversalSearch.js'),'utf8'), U);
const read = p => fs.readFileSync(path.join(__dirname,'..',p),'utf8');
function qmlFunction(file, name, next, globals) {
    const source = read(file);
    const start = source.indexOf('    function '+name+'(');
    const end = source.indexOf('    function '+next+'(', start+1);
    assert.ok(start >= 0 && end > start);
    const body = source.slice(start,end).replace(/(function \w+\([^)]*\)):\s*\w+/g,'$1').replace(/(\w+): (?:var|string|real|int|bool)(?=[,)])/g,'$1');
    const context = vm.createContext(globals);
    vm.runInContext(body,context);
    return context[name];
}
test('scrub clamps to track, rejects invalid geometry and stale or unavailable targets',()=>{
    assert.equal(I.fraction(-5,100),0);assert.equal(I.fraction(120,100),1);assert.equal(I.fraction(43,100),.43);
    for (const [x,w] of [[0,0],[1,-1],[NaN,10],[1,Infinity]]) assert.equal(I.fraction(x,w),null);
    assert.equal(I.commit('a','a',.42,true),.42);assert.equal(I.commit('a','b',.42,true),null);
    assert.equal(I.commit('a','a',.42,false),null);assert.equal(I.commit('','',.42,true),null);
    assert.equal(I.commit('a','a',null,true),null);
});
test('relative seek, hours and player wrapping are deterministic',()=>{
    assert.equal(I.seekTarget(20,100,-25),0);assert.equal(I.seekTarget(90,100,15),1);assert.equal(I.seekTarget(5,0,1),null);
    assert.equal(I.clock(3661),'1:01:01');assert.equal(I.clock(7),'0:07');assert.equal(I.clock(NaN),'0:00');
    assert.equal(I.nextIndex(3,0,-1),2);assert.equal(I.nextIndex(3,2,1),0);assert.equal(I.nextIndex(1,0,1),-1);
});
test('real launcher media catalogue offers only supported operations and ranks actionable search',()=>{
    const MediaService={available:true,title:'A song',artist:'Artist',identity:'Player',playing:true,album:'Album',canToggle:true,canNext:true,canPrevious:false,canSeek:true};
    const rowsFn=qmlFunction('services/LauncherService.qml','mediaEntries','rememberAction',{MediaService,root:{mediaKey:()=> 'track'},Tr:{t:x=>x}});
    const rows=rowsFn();
    assert.equal(rows.length,5);assert.ok(rows.every(x=>x.mediaKey==='track'));
    assert.ok(!rows.some(x=>x.id==='media-previous-track'));
    for(const [query,id] of [['pause music','media-play-pause'],['next track','media-next-track'],['rewind','media-seek-back']])
        assert.equal(U.collectRanked({media:rows},U.parse(query),[])[0].id,id);
    assert.equal(U.recentKey(rows[1]),'');
    MediaService.available=false;assert.equal(rowsFn().length,0);
});
test('real playback action dispatch honors capabilities and refuses unknown actions',()=>{
    const calls=[];const root={canToggle:true,canNext:false,canPrevious:true,canSeek:true,toggle:()=>calls.push('toggle'),next:()=>calls.push('next'),previous:()=>calls.push('prev'),seekBy:n=>calls.push(n)};
    const act=qmlFunction('services/MediaService.qml','action','previous',{root,SettingsService:{mediaPanelSeekStep:7}});
    assert.equal(act('media-play-pause'),true);assert.equal(act('media-next-track'),false);assert.equal(act('media-previous-track'),true);
    assert.equal(act('media-seek-back'),true);assert.equal(act('media-seek-forward'),true);assert.equal(act('unknown'),false);
    assert.deepEqual(calls,['toggle','prev',-7,7]);
});
test('all media options connect persistent settings, searchable rows and panel consumers',()=>{
    const settings=read('services/SettingsService.qml'),section=read('settings/ModulesSection.qml'),search=read('components/SettingsSearch.js'),panel=read('bar/island/MediaPanel.qml');
    for(const key of ['mediaPanelArtwork','mediaPanelLyrics','mediaPanelSpin','mediaPanelAccent','mediaPanelExtras','mediaPanelSeekStep','mediaPanelRemaining']) {
        assert.ok(settings.includes(`property alias ${key}: config.${key}`));assert.ok(section.includes(`objectName: "setting:${key}"`));assert.ok(search.includes(`"id": "${key}"`));assert.ok(panel.includes(`SettingsService.${key}`));
    }
    assert.match(panel,/active: root.showArtwork && MediaService.available/);
    assert.match(panel,/Interaction.commit\(scrub.snapshot, MediaService.trackKey/);
    assert.match(panel,/if \(root.lyricsSubscribed\) LyricsService.release\(\)/);
    assert.match(read('services/LyricsService.qml'),/if \(!report \|\| root.asked !== root.track\) return/);
    assert.match(read('services/LauncherService.qml'),/entry.mediaKey === root.mediaKey\(\)\) MediaService.action/);
    assert.match(read('scripts/headless_smoke.py'),/ok\('open', 'player'\)/);
});
test('new global shortcuts are discoverable and leave the visualizer bank alone',()=>{
    const bindings=read('scripts/bind_workspace.py'), dispatch=read('shell.qml'), discovery=read('components/ShortcutActions.js');
    for (const [key,action] of [['F9','media-previous-track'],['F10','media-play-pause'],['F11','media-next-track']]) {
        assert.ok(bindings.includes(`'${key}': (73, 'SUPER ALT SHIFT', ('mediaAction', '${action}')`));
        assert.ok(dispatch.includes(`case "${action}":`));
        assert.ok(discovery.includes(`ipc call panel mediaAction ${action}`));
    }
});
