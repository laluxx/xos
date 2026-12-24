const test=require('node:test'),assert=require('node:assert/strict'),fs=require('node:fs'),vm=require('node:vm'),path=require('node:path');
const read=f=>fs.readFileSync(path.join(__dirname,'..',f),'utf8');
const load=f=>{const c=vm.createContext({});vm.runInContext(read(f),c);return c;};
const U=load('components/UniversalSearch.js'),M=require('../theme/MorphGeometry.js'),T=load('theme/MotionTokens.js');
const plain=x=>JSON.parse(JSON.stringify(x));
function fullSort(catalogues,request,recent,limit,forgiving){
    const sources=U.selectedSources('all'),preferred=['annotation','files','terminal','settings','notes','board','command','keys','player','overview','appearance','changelog'];
    const query=U.prepare(request.term,request.fuzzy),empty=!query.words.length,seen=new Set(),ranked=[];
    limit=Math.max(2,Math.min(24,Number(limit)||8));let order=0;
    const cmp=(a,b)=>b.relevance-a.relevance||a.order-b.order;
    for(const source of sources){const candidates=[];
        for(const row of catalogues[source]||[]){const key=U.identity(row);if(!key||seen.has(key))continue;
            const ri=recent.indexOf(U.recentKey(row)),pi=source==='commands'?preferred.indexOf(row.id):-1;let relevance;
            if(empty){if(ri>=0)relevance=200-ri;else if(pi>=0)relevance=100-pi*3;else if(source==='apps')relevance=60;else continue;}
            else {relevance=U.paletteScore(row,query,forgiving||request.fuzzy);if(relevance<0)continue;if(ri>=0)relevance+=Math.max(1,5-Math.floor(ri/8));}
            candidates.push({row,source,key,relevance,order:order++});
        }
        candidates.sort(cmp);let count=0;for(const c of candidates){if(seen.has(c.key))continue;seen.add(c.key);ranked.push(c);if(++count>=limit)break;}
    }
    return ranked.sort(cmp).slice(0,empty?Math.max(8,limit*2):Math.min(96,limit*sources.length)).map(x=>({...x.row,source:x.source}));
}
test('banded transposition distance agrees with exact distance inside and outside threshold',()=>{
    const words=[''];for(let i=0;i<6;i++)words.push(...words.filter(x=>x.length===i).flatMap(x=>['a','b'].map(y=>x+y)));
    for(const a of words)for(const b of words)for(const limit of [1,2])assert.equal(U.boundedTypoDistance(a,b,limit),Math.min(limit+1,U.typoDistance(a,b,limit)),`${a}/${b}/${limit}`);
    for(const [a,b] of [['annotatite','annotation'],['anotaiton','annotation'],['a'.repeat(32),'b'.repeat(32)],['x'.repeat(33),'x'.repeat(33)]])assert.equal(U.boundedTypoDistance(a,b,2),Math.min(3,U.typoDistance(a,b,2)));
});
test('bounded collector exactly matches full sort with duplicate IDs, ties, recents and source precedence',()=>{
    const labels=['Editor','Édition','Firefox','Annotation','Calculator','file manager','Music','Terminal','OLED','Browser','zzzz'];
    let state=71;const next=()=>{state=(Math.imul(state,1664525)+1013904223)>>>0;return state;};
    const data={};for(const source of U.selectedSources('all'))data[source]=Array.from({length:85},(_,i)=>({kind:i%3===0?'panel':'app',id:'id'+(next()%40),name:labels[next()%labels.length]+' '+next()%8,subtitle:labels[next()%labels.length],index:i}));
    data.commands.push({kind:'action',id:'annotation',name:'Screen annotation',searchText:U.actionKeywords('annotation')});
    data.apps.push({kind:'app',id:'late',name:'Browser editor'},{kind:'app',id:'late',name:'Editor'},{kind:'app',id:'late',name:'Editor',index:999});
    const recent=[U.recentKey(data.apps[4]),U.recentKey(data.commands[7])];
    for(const q of ['','editor','é','annotatite','file manager','~ffx','oled','missing','terminal','music'])for(const limit of [2,8,24])for(const fuzzy of [false,true]){
        const request=U.parse(q);assert.deepEqual(plain(U.collectRanked(data,request,recent,limit,fuzzy)),fullSort(data,request,recent,limit,fuzzy),`${q}/${limit}/${fuzzy}`);
    }
});
test('memo is bounded, query-local and never causes stale results',()=>{
    const memo=U.paletteQuery('editor',false);
    for(let i=0;i<1000;i++)U.memoDistance('editor',String(i).padStart(6,'0'),1,memo.distances);
    assert.equal(memo.distances.get('editor').size,512);
    const data={apps:[{kind:'app',id:'one',name:'Editor'}]};
    assert.equal(U.collectRanked(data,U.parse('editor'),[])[0].id,'one');
    data.apps[0].name='Browser';assert.equal(U.collectRanked(data,U.parse('editor'),[]).length,0);
    data.clipboard=[{kind:'clip',id:'secret',name:'Editor'}];assert.equal(U.collectRanked(data,U.parse('editor'),[]).length,0);
    assert.equal(U.collectRanked(data,U.parse('clip: editor'),[])[0].id,'secret');
});
test('application activity and system usage are independently discoverable',()=>{
    const data={commands:[{kind:'panel',id:'stats',name:'System usage',searchText:U.actionKeywords('stats')},{kind:'panel',id:'screentime',name:'Screen time',subtitle:'Where the day went, app by app',searchText:U.actionKeywords('screentime')}]};
    for(const term of ['app usage','application activity','usage history','foreground activity'])assert.equal(U.collectRanked(data,U.parse(term),[])[0].id,'screentime');
    assert.equal(U.collectRanked(data,U.parse('system usage'),[])[0].id,'stats');
});
function cubic(a,b,c,d,t){const u=1-t;return u*u*u*a+3*u*u*t*b+3*u*t*t*c+t*t*t*d;}
function oldSample(t,spline){let x=0,y=0;for(let i=0;i<spline.length;i+=6){const ex=spline[i+4],ey=spline[i+5];if(t<=ex||i+6===spline.length){let lo=0,hi=1;for(let j=0;j<22;j++){const m=(lo+hi)/2;if(cubic(x,spline[i],spline[i+2],ex,m)<t)lo=m;else hi=m;}const u=(lo+hi)/2;return M.phase(cubic(y,spline[i+1],spline[i+3],ey,u));}x=ex;y=ey;}}
test('all configured motion curves retain their original bounded trajectory',()=>{
    for(const name of T.roleNames()){const curve=T.spline(name);for(let i=0;i<1000;i++){const t=i/1000;const actual=M.easingSample(t,curve,'Linear');assert.ok(Number.isFinite(actual.derivative));assert.ok(Math.abs(actual.value-oldSample(t,curve))<0.000002,`${name} ${t}`);}assert.equal(M.easingSample(1,curve,'Linear').value,1);}
});
