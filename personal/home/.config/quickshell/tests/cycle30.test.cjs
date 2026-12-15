const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const read = f => fs.readFileSync(path.join(__dirname,'..',f),'utf8');
function policy(f) { const m=vm.createContext({}); vm.runInContext(read(f),m); return m; }
const M=policy('components/WorkspaceMorph.js');
const T=policy('components/SpotifyTrack.js');
const plain=x=>JSON.parse(JSON.stringify(x));

test('all seven workspace styles settle exactly; cancellation preserves the state and derivative',()=>{
    for(const from of M.styles) for(const to of M.styles) for(const after of M.styles) {
        let state=M.stationary(from);
        for(let n=0;n<8;n++) state=M.advance(state,to,8.3,250);
        const before=plain(state);
        const initial=M.advance(state,after,0,250);
        assert.deepEqual(plain(initial.x),before.x);
        assert.deepEqual(plain(initial.v),before.v);
        const eps=.001;
        const next=M.advance(state,after,eps,250);
        for(let i=0;i<7;i++) assert.ok(Math.abs((next.x[i]-state.x[i])/(eps/1000)-state.v[i])<.01);
        for(let n=0;n<120;n++) {
            state=M.advance(state,after,8.3,250);
            const w=M.weights(state);
            assert.ok(w.every(v=>v>=0&&v<=1));
            assert.ok(Math.abs(w.reduce((a,b)=>a+b,0)-1)<1e-10);
        }
        assert.deepEqual(plain(state),plain(M.stationary(after)));
    }
});
test('zero motion settles exactly and high IDs do not allocate a dense array',()=>{
    const state=M.advance(M.stationary('dots'),'roman',0,0);
    assert.deepEqual(plain(state),plain(M.stationary('roman')));
    assert.deepEqual(plain(M.candidates(100,5,[5,108,999999],104,999999)),[5,101,102,103,104,105,108,999999]);
});
test('sparse sorted model edits preserve retained delegate identities',()=>{
    for(let a=0;a<64;a++) for(let b=0;b<64;b++) {
        const ids=mask=>Array.from({length:6},(_,i)=>i+1).filter((_,i)=>mask&(1<<i));
        const old=ids(a), next=ids(b), live=old.map(id=>({id})), identities=new Map(live.map(x=>[x.id,x]));
        const edits=M.edits(old,next);
        for(const e of edits) if(e.remove)live.splice(e.at,1);else live.splice(e.at,0,{id:e.id});
        assert.deepEqual(live.map(x=>x.id),next);
        assert.equal(edits.length,old.filter(n=>!next.includes(n)).length+next.filter(n=>!old.includes(n)).length);
        for(const x of live)if(identities.has(x.id))assert.equal(x,identities.get(x.id));
    }
});
test('Spotify URI validation never guesses tracks or accepts conflicting metadata',()=>{
    const id='7a3LWj5xSFhFRYmztS8wgK', uri='spotify:track:'+id;
    for(const value of [uri,'https://open.spotify.com/track/'+id+'?si=example','/com/spotify/track/'+id]) assert.equal(T.uri({'xesam:url':value}),uri);
    for(const value of ['spotify:episode:'+id,'https://example.com/track/'+id,uri+'?bad',id,'/org/mpris/MediaPlayer2/TrackList/NoTrack']) assert.equal(T.uri({'xesam:url':value}),'');
    assert.equal(T.uri({'xesam:url':uri,'mpris:trackid':'/com/spotify/track/4iV5W9uYEdYUVa79Axb7Rh'}),'');
});
test('renderer and settings wire sparse stable slots and dormant glyphs',()=>{
    const q=read('bar/widgets/WorkspacesWidget.qml');
    assert.match(q,/model: slotsModel/); assert.match(q,/Morph.edits\(currentIds,next\)/);
    assert.match(read("bar/widgets/GlyphFace.qml"),/active: root.weight > 0 \|\| root.selectedStyle === root.alphabet/);
    assert.match(q,/running: root.initialized && root.morphState.pending/);
    assert.match(read('settings/BarSection.qml'),/active: root.tab === "workspaces"/);
    assert.match(read('bar/widgets/BarZone.qml'),/Math.ceil\(\(group.width \+ 2 \* shadow.reach\) \/ 64\)/);
});
test('Spotify GUI is demand-bound and commits only confirmed captured identities',()=>{
    const q=read('services/SpotifyLibraryService.qml');
    assert.match(q,/const same = requested === uri/); assert.match(q,/result\?\.ok === true && typeof result.saved === "boolean"/);
    assert.match(q,/known \? \(saved \? "remove" : "save"\) : "check"/);
    assert.match(q,/!watchers\) debounce.stop\(\)/); assert.doesNotMatch(q,/repeat: true/);
    assert.match(read('bar/island/MediaPanel.qml'),/SpotifyFavourite \{/);
    assert.match(read('components/SpotifyFavourite.qml'),/Component.onDestruction: if \(subscribed\)/);
});
