#!/usr/bin/env node
// Repeatable simulated cadence, plus local policy execution cost. No GPU,
// capture device, or compositor measurements are claimed by this benchmark.
const {readFileSync}=require('node:fs');
const {join}=require('node:path');
const vm=require('node:vm');
const {performance}=require('node:perf_hooks');
const p=vm.createContext({});
vm.runInContext(readFileSync(join(__dirname,'../desktop/SpectrumPolicy.js'),'utf8'),p);
const seconds=10;
const inputs=Array.from({length:seconds*30},(_,i)=>{
    const values=Array.from({length:64},(_,k)=>Math.max(0,Math.sin(i*.17+k*.09)*.65+.1));
    return p.frame(values,values,false);
});
function simulate(refresh,rate){
    const o=p.normalise({renderRate:rate,blendTime:32});
    let s=p.settled(),index=0,updates=0;
    const dt=1000/refresh;
    const start=performance.now();
    for(let i=0;i<refresh*seconds;i++){
        const next=Math.min(inputs.length-1,Math.floor(i*30/refresh));
        const before=s.shown;
        if(i===0||next!==index){index=next;s=p.retarget(s,inputs[index],o);}
        s=p.advance(s,dt,o);
        if(before!==s.shown)updates++;
    }
    return {refresh,rate,updates,updatesPerSecond:updates/seconds,policyMs:+(performance.now()-start).toFixed(2)};
}
const result=[];
for(const refresh of [60,120,144,240])for(const rate of ['source','60','90','120','display'])result.push(simulate(refresh,rate));
if(process.argv.includes('--json'))console.log(JSON.stringify({duration:seconds,sourceRate:30,results:result},null,2));
else {console.log('Spectrum presentation simulation (30 Hz input, 10 seconds; no GPU measurements)');console.table(result);}
