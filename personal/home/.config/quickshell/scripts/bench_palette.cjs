// Actual global ranking, not just individual scores. Compare identical VM
// contexts and complete result rows; timings are not compositor frame times.
const fs=require('node:fs'),vm=require('node:vm'),path=require('node:path');
const assert=require('node:assert/strict'),{performance}=require('node:perf_hooks');
function load(file){const c=vm.createContext({});vm.runInContext(fs.readFileSync(file,'utf8'),c);return c;}
const active=load(path.join(__dirname,'../components/UniversalSearch.js'));
const baseline=process.argv[2]?load(process.argv[2]):null;
const size=Number(process.env.PALETTE_BENCH_SIZE||3000);
const names=['Firefox','Emacs','Kitty','Spotify','Terminal','Editor','Annotation','Browser','Calculator','Monitor','Documents','Settings'];
const data={apps:Array.from({length:size},(_,i)=>({kind:'app',id:'app'+i,name:names[i%names.length]+' '+i,subtitle:'Desktop application',keywords:'tools productivity'})),commands:[{kind:'action',id:'annotation',name:'Screen annotation',searchText:active.actionKeywords('annotation')},{kind:'panel',id:'files',name:'Island files',searchText:active.actionKeywords('files')}],settings:[{kind:'setting',id:'launcherOled',name:'OLED black surface'}]};
const queries=['','f','fi','fire','firefox','annotatite','anotaiton','file manager','missing','~ffx','oled','apps: editor'];
const recents=[active.recentKey(data.apps[101%size])];
function run(policy){const samples=[];let checksum=0;for(const term of queries){const start=performance.now();const rows=policy.collectRanked(data,policy.parse(term),recents,8,true);samples.push(performance.now()-start);checksum+=rows.length;}return {samples,checksum};}
if(baseline)for(const term of queries)assert.equal(JSON.stringify(active.collectRanked(data,active.parse(term),recents)),JSON.stringify(baseline.collectRanked(data,baseline.parse(term),recents)),term);
for(let i=0;i<2;i++){run(active);if(baseline)run(baseline);}
const samples={current:[],baseline:[]};let count=0;
for(let i=0;i<7;i++)for(const [name,policy] of (i%2&&baseline?[['baseline',baseline],['current',active]]:[['current',active],...(baseline?[['baseline',baseline]]:[])])){const r=run(policy);samples[name].push(...r.samples);count=r.checksum;}
const report={corpus:size,queries:queries.length,rounds:7,checksum:count};
for(const [name,values] of Object.entries(samples)){if(!values.length)continue;values.sort((a,b)=>a-b);report[name]={p50Ms:+values[Math.ceil(values.length*.5)-1].toFixed(2),p95Ms:+values[Math.ceil(values.length*.95)-1].toFixed(2),maxMs:+values.at(-1).toFixed(2)};}
console.log(JSON.stringify(report,null,2));
