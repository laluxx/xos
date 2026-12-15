const fs = require('node:fs'), path = require('node:path'), vm = require('node:vm');
const {performance} = require('node:perf_hooks');
const u=vm.createContext({});vm.runInContext(fs.readFileSync(path.join(__dirname,'../components/UniversalSearch.js'),'utf8'),u);
const n=10000, rows=Array.from({length:n},(_,i)=>({kind:'app',id:'app'+i,name:['Firefox','Emacs','Kitty','Spotify','Terminal','Editor'][i%6]+' '+i,subtitle:'Application catalogue desktop',keywords:'multimedia tools'}));
const terms=['','fire','editor','spotify','~ffx','desktop','missing'];
function run(prepared){let count=0;const samples=[];for(let i=0;i<35;i++){
    const req=u.parse(terms[i%terms.length]), q=u.prepare(req.term,req.fuzzy), start=performance.now();
    for(const row of rows) if((prepared?u.scorePrepared(row,q):u.score(row,req.term,req.fuzzy))>=0)count++;
    samples.push(performance.now()-start);
}samples.sort((a,b)=>a-b);return {count,p50:samples[17],p95:samples[33]};}
run(true); const a=run(false), b=run(true);if(a.count!==b.count)throw new Error('score mismatch');
console.log(JSON.stringify({corpus:n,queries:35,unit:'ms',perResultPreparation:a,sharedPreparation:b},null,2));
