const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const root = path.join(__dirname, '..');
const read = name => fs.readFileSync(path.join(root, name), 'utf8');
const load = name => {
    const scope = vm.createContext({});
    vm.runInContext(read(name), scope, { filename: name });
    return scope;
};
const g = load('components/RenderGeometry.js');
const a = load('components/ArtworkState.js');
const plain = value => JSON.parse(JSON.stringify(value));
const slot = (requested='',ready=false) => ({requested,ready});

test('ripple reaches the farthest corner for every tested pointer and surface', () => {
    let cases = 0;
    for (const w of [0,1,12,36,100,600]) for (const h of [0,1,8,25,120,350]) {
        for (let i=0;i<=20;i++) for (let j=0;j<=20;j++) {
            const x=w*i/20,y=h*j/20,r=g.ripple(w,h,x,y);
            const dist=Math.max(...[[0,0],[w,0],[0,h],[w,h]].map(([cx,cy])=>Math.hypot(cx-x,cy-y)));
            assert.ok(Math.abs(r.diameter/2-dist)<1e-8);
            assert.equal(r.x,x); assert.equal(r.y,y); cases++;
        }
    }
    assert.equal(cases,15876);
});
test('ripple bounds invalid input without producing NaN', () => {
    assert.deepEqual(plain(g.ripple(100,50,-40,100)),{x:0,y:50,diameter:2*Math.hypot(100,50)});
    assert.deepEqual(plain(g.ripple(NaN,-1,Infinity,NaN)),{x:0,y:0,diameter:0});
});
test('trail geometry remains valid across reversals and clipped layouts', () => {
    let cases=0;
    for (let w=0;w<=120;w+=5) for (let x=-10;x<=130;x+=5) for (let y=-10;y<=130;y+=5) {
        for (const size of [0,6,22,50]) {
            const p=g.trail(x,y,size,w), q=g.trail(y,x,size,w);
            assert.deepEqual(plain(p),plain(q));
            assert.ok(p.x>=0&&p.width>=0&&p.x+p.width<=w);
            cases++;
        }
    }
    assert.equal(cases,84100);
});
test('a settled workspace plate has exactly its target interval',()=>{
    assert.deepEqual(plain(g.trail(20,20,22,100)),{x:20,width:22});
    assert.deepEqual(plain(g.trail(20,70,22,100)),{x:20,width:72});
    assert.deepEqual(plain(g.trail(70,20,22,80)),{x:20,width:60});
});
test('panel destination is independent of animated geometry',()=>{
    assert.deepEqual(plain(g.inner(600,500,12,0)),{width:576,height:476});
    assert.deepEqual(plain(g.inner(600,508,12,8)),{width:576,height:476});
    assert.deepEqual(plain(g.inner(10,5,12,8)),{width:0,height:0});
    assert.deepEqual(plain(g.inner(NaN,Infinity,NaN,-2)),{width:0,height:0});
});
test('wallpaper scale defaults conservatively and zoom is bounded',()=>{
    assert.equal(g.artworkScale('balanced'),2);
    assert.equal(g.artworkScale('full'),1);
    assert.equal(g.artworkScale('__proto__'),2);
    assert.equal(g.clamp(NaN,1,1.8,1),1);
    assert.equal(g.clamp(0,1,1.8,1),1);
    assert.equal(g.clamp(5,1,1.8,1),1.8);
});
for(const [name,wanted,failed,current,incoming,fading,expected] of [
    ['no media','','',slot(),slot(),false,{displayed:'',pending:false,error:false,visible:false}],
    ['first loading','A','',slot(),slot('A'),false,{displayed:'',pending:true,error:false,visible:false}],
    ['ready but not committed','A','',slot(),slot('A',true),false,{displayed:'',pending:true,error:false,visible:false}],
    ['first fade','A','',slot(),slot('A',true),true,{displayed:'',pending:true,error:false,visible:true}],
    ['new track fades','B','',slot('A',true),slot('B',true),true,{displayed:'A',pending:true,error:false,visible:true}],
    ['same cover','A','',slot('A',true),slot(),false,{displayed:'A',pending:false,error:false,visible:true}],
    ['failed track','B','B',slot('A',true),slot('B'),false,{displayed:'A',pending:false,error:true,visible:true}],
    ['stop fades','','',slot('A',true),slot(),true,{displayed:'A',pending:false,error:false,visible:true}],
]) test(`artwork presentation: ${name}`,()=>assert.deepEqual(plain(a.presentation(wanted,failed,current,incoming,fading)),expected));

test('masked ripple uses original Caelestia intent and skips reduced motion',()=>{
    const source=read('components/StateLayer.qml');
    assert.match(source,/ClippingRectangle\s*\{/);
    assert.match(source,/Geometry\.ripple\(root\.width, root\.height, event\.x, event\.y\)/);
    assert.match(source,/Theme\.caelestiaVisual && Theme\.motion > 0/);
    assert.match(source,/wave\.opacity = 0\.08/);
    assert.match(source,/onRippleAllowedChanged: if \(!rippleAllowed\) clearRipple/);
});
test('workspace trail preserves original opt-in preference and double duration',()=>{
    assert.match(read('tests/fixtures/caelestia/config/BarConfig.qml'),/property bool activeTrail: false/);
    assert.match(read('services/SettingsService.qml'),/property bool workspaceTrail: false/);
    assert.match(read('components/WorkspacePlate.qml'),/root\.trailEnabled \? 2 : 1/);
    assert.match(read('bar/widgets/WorkspacesWidget.qml'),/SettingsService\.workspaceTrail && root\.slidingDots/);
    assert.match(read('settings/BarSection.qml'),/SettingsService\.set\("workspaceTrail", checked\)/);
});
test('island lays out target content and unloads closed panels immediately',()=>{
    const source=read('bar/widgets/DynamicIsland.qml');
    assert.match(source,/Geometry\.inner\(root\.panelWidth,/);
    assert.match(source,/width: destination\.width/);
    assert.match(source,/height: destination\.height/);
    assert.match(source,/active: root\.presentationDemand && islandState\.expanded[\s\S]*?enabled: root\.keyboardAllowed && active && \(islandState\.openPanel === "launcher" \|\| root\.panelTrack\.value > 0\.08\)/);
    assert.match(source,/sourceComponent: active \?/);
    assert.match(source,/onLoaded: \{\s+root\.revealPanel\(\)\s+Qt\.callLater\(root\.applyNavigation\)/);
    assert.doesNotMatch(source,/Behavior on top(?:Left|Right)Radius/);
});
test('artwork controls use one renderer on desktop and in the preview',()=>{
    for(const key of ['musicWallpaperZoom','musicWallpaperQuality']) {
        assert.match(read('services/SettingsService.qml'),new RegExp(`alias ${key}: config.${key}`));
        for(const name of ['desktop/Desktop.qml','settings/MusicWallpaperSettings.qml']) assert.match(read(name),new RegExp(`SettingsService.${key}`));
    }
    const source=read('components/ArtworkBackdrop.qml');
    assert.match(source,/root\.duration <= 0\) finishFade\(\)/);
    assert.match(source,/blurMultiplier: root\.renderDivisor === 1 \? 1 : 0/);
    assert.match(source,/visible: slot\.ready && slot\.opacity > 0/);
    assert.match(read('settings/MusicWallpaperSettings.qml'),/preview\.displayedArtwork === MediaService\.spotifyArtUrl/);
});
test('animated labels retain the latest target and respect reduced motion',()=>{
    const source=read('components/AnimatedLabel.qml');
    assert.match(source,/root\.shownValue = root\.value/);
    assert.match(source,/if \(!motionEnabled\) \{/);
    assert.match(source,/if \(shownValue === value\) \{\s+out\.stop\(\)/);
    assert.match(read('bar/island/MediaPanel.qml'),/AnimatedLabel\s*\{\s+Layout\.fillWidth: true\s+value: MediaService\.title/);
    assert.match(read('components/CoverArt.qml'),/running: root\.spin && root\.circle && root\.visible && root\.ready && Theme\.motion > 0/);
});
