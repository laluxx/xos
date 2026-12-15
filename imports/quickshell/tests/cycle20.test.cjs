const test=require('node:test'), assert=require('node:assert/strict'), fs=require('node:fs'), path=require('node:path'), vm=require('node:vm');
const read=f=>fs.readFileSync(path.join(__dirname,'..',f),'utf8');
const p=vm.createContext({});vm.runInContext(read('components/ArtworkPalette.js'),p);
const plain=x=>JSON.parse(JSON.stringify(x));
const fallback=[[.1,.4,.8],[.4,.6,.9]],ground=[0,0,0];
const palette=[{rgb:[240,37,90],weight:.35},{rgb:[25,170,200],weight:.30},{rgb:[12,12,12],weight:.35}];
test('linear-light blend has exact endpoints, symmetry and monotonicity',()=>{
    const a=[0,0,0],b=[1,1,1];assert.deepEqual(plain(p.mix(a,b,0)),a);assert.deepEqual(plain(p.mix(a,b,1)),b);
    assert.ok(Math.abs(p.mix(a,b,.5)[0]-.735356983)<1e-6);
    for(let i=0;i<=100;i++){const t=i/100;assert.ok(Math.abs(p.mix(a,b,t)[0]-p.mix(b,a,1-t)[0])<1e-10);}
});
test('histogram validation rejects malformed and excessive input',()=>{
    const bad=[null,{}, {rgb:[1,2],weight:1},{rgb:[1,2,256],weight:.1},{rgb:[1,2,3],weight:0},{rgb:[1,2,3],weight:NaN}];
    assert.equal(p.histogram(bad).length,0);assert.equal(p.histogram(Array(100).fill(palette[0])).length,12);
});
test('zero artwork mix and invalid results preserve exact theme',()=>{
    assert.deepEqual(plain(p.select(palette,fallback,ground,0)),fallback);
    assert.deepEqual(plain(p.select([],fallback,ground)),fallback);
});
test('chromatic palette selects distinct inks, not a prevalent near-black background',()=>{
    const [a,b]=p.select(palette,fallback,ground);assert.ok(a[0]>.8||a[1]>.5);assert.ok(p.distance(p.lab(a),p.lab(b))>.12);
    assert.ok(p.contrast(a,ground)>=3);assert.ok(p.contrast(b,ground)>=3);
});
test('monochrome, very dark and bright covers remain bounded with readable ink',()=>{
    let count=0;for(let r=0;r<=255;r+=17)for(let g=0;g<=255;g+=17)for(let b=0;b<=255;b+=17){
        for(const amount of [0,1,2]){const inks=p.select([{rgb:[r,g,b],weight:1}],fallback,ground,1,amount);
            for(const ink of inks){assert.ok(ink.every(v=>Number.isFinite(v)&&v>=0&&v<=1));assert.ok(p.contrast(ink,ground)>=3-1e-8);assert.ok(p.contrast(ink,p.foreground(ink))>=4.5);}
            count++;
        }
    }assert.equal(count,12288);
});
test('cache is bounded, exact-keyed, immutable, and avoids duplicate entries',()=>{
    let cache=[];for(let i=0;i<100;i++)cache=p.put(cache,'cover'+i,palette);assert.equal(cache.length,24);assert.equal(p.find(cache,'cover0'),undefined);
    const old=cache;cache=p.put(cache,'cover95',[]);assert.equal(old[4].rows.length,3);assert.equal(cache.length,24);assert.equal(cache[0].url,'cover95');
    assert.equal(p.find(p.put(cache,'__proto__',[]),'__proto__').rows.length,0);
});
test('latest-request policy rejects stale completion and preserves committed color while pending',()=>{
    let cache=[],shown='';assert.equal(p.nextJob(cache,'A',false),'A');assert.equal(p.nextJob(cache,'B',true),'');
    cache=p.put(cache,'A',palette);shown=p.committed(cache,'B',shown);assert.equal(shown,'');assert.equal(p.nextJob(cache,'B',false),'B');
    cache=p.put(cache,'B',palette);shown=p.committed(cache,'B',shown);assert.equal(shown,'B');
    shown=p.committed(cache,'C',shown);assert.equal(shown,'B');cache=p.put(cache,'C',[]);assert.equal(p.committed(cache,'C',shown),'C');
    assert.equal(p.committed(cache,'',shown),'');assert.equal(p.nextJob(cache,'C',false),'');
});
test('bass pulse ignores invalid and high frequency input',()=>{
    assert.equal(p.energy([]),0);assert.equal(p.energy(Array(64).fill(1)),1);assert.equal(p.energy(Array(12).fill(0).concat(Array(52).fill(1))),0);
    assert.equal(p.energy([NaN,Infinity,-1,2,...Array(60).fill(0)]),1/12);
});
test('desktop palette is bound to actual artwork slots, optional shell overlay leaves base theme authoritative',()=>{
    const backdrop=read('components/ArtworkBackdrop.qml'),desktop=read('desktop/Desktop.qml'),theme=read('theme/Theme.qml'),service=read('services/ArtworkService.qml');
    assert.match(backdrop,/slots\[front\]\.primaryInk,\s*slots\[back\]\.primaryInk, progress/);
    assert.match(desktop,/musicBackdrop\.primaryInk : ArtworkService\.primary/);
    assert.match(service,/rgb\(Theme\.baseAccent\),rgb\(Theme\.baseAccentHover\)/);
    assert.match(theme,/token === "accent" \? "baseAccent"/);
    assert.match(theme,/artworkAccentActive \? artworkAccent : baseAccent/);
    assert.doesNotMatch(service,/ThemeService\.|SettingsService\.set|pushTerminal/);
    assert.match(read('services/ThemeService.qml'),/return Palettes\.byId\(root.activeId\)\?\.colors/);
});
