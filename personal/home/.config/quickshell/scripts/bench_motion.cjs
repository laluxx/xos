// Isolated JS curve benchmark. Frame time in a real compositor is measured
// separately via the opt-in island inspector, not inferred from this number.
const {performance}=require('node:perf_hooks');
const fs=require('node:fs'),vm=require('node:vm');
const current=require('../theme/MorphGeometry.js');
const curve=[.05,0,2/15,.06,1/6,.4,5/24,.82,.25,1,1,1];
const count=10000;
function bench(policy) {
    let checksum=0;
    const start=performance.now();
    for(let i=0;i<count;i++) {
        const t=(i%60+1)*7.8;
        const s=policy.segment(policy.stationary({width:120,height:36}),{width:960,height:640},500,curve,'Caelestia');
        checksum+=policy.tick(s,t).shown.width;
    }
    return {ms:performance.now()-start,checksum};
}
function load(path) { const ctx=vm.createContext({});vm.runInContext(fs.readFileSync(path,'utf8'),ctx);return ctx; }
// Both implementations use identical VM contexts when comparing revisions.
const active=load(require.resolve('../theme/MorphGeometry.js'));
const baseline=process.argv[2] ? load(process.argv[2]) : null;
const samples={current:[],baseline:[]};
for(let i=0;i<4;i++){bench(active);if(baseline)bench(baseline);}
for(let i=0;i<15;i++) {
    const pair=i%2&&baseline?[['baseline',baseline],['current',active]]:[['current',active],...(baseline?[['baseline',baseline]]:[])];
    for(const [name,policy] of pair)samples[name].push(bench(policy));
}
for(const [name,values] of Object.entries(samples)) {
    if(!values.length)continue;
    const times=values.map(v=>v.ms).sort((a,b)=>a-b);
    console.log(`${name}: ${count} independent samples, median ${times[7].toFixed(2)} ms, p95 ${times[14].toFixed(2)} ms, checksum ${values[0].checksum.toFixed(3)}`);
}
