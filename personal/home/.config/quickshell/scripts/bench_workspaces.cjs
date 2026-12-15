// Isolated CPU benchmark of ID discovery, not QML or GPU frame timing.
const fs=require('node:fs'),path=require('node:path');
const M=new Function(fs.readFileSync(path.join(__dirname,'../components/WorkspaceMorph.js'),'utf8')+'\nreturn {candidates};')();
function dense(span, slots, occupied, active) {
  const out=[];for(let id=1;id<=span;id++)if(id<=slots||occupied.includes(id)||id===active)out.push(id);return out;
}
function time(fn, repetitions) {let check=0;const begin=process.hrtime.bigint();for(let i=0;i<repetitions;i++)check+=fn().length;return {ms:Number(process.hrtime.bigint()-begin)/1e6,check};}
const results=[];
for(const span of [10,100,1000,10000]) {
 const slots=5, occupied=[2,span],active=span,iterations=10000;
 const before=()=>dense(span,slots,occupied,active),after=()=>M.candidates(0,slots,occupied,active,span);
 if(JSON.stringify(before())!==JSON.stringify(after()))throw Error('semantic mismatch');
 time(before,1000);time(after,1000);
 const a=[],b=[];for(let i=0;i<5;i++){a.push(time(before,iterations).ms);b.push(time(after,iterations).ms)}
 a.sort((x,y)=>x-y);b.sort((x,y)=>x-y);
 results.push({span,live:after().length,iterations,denseMedianMs:+a[2].toFixed(3),sparseMedianMs:+b[2].toFixed(3)});
}
console.log(JSON.stringify({scope:'Synthetic ID discovery only; both policies in the same JS realm; dense models old per-ID scan, not measured QML delegate cost',results},null,2));
