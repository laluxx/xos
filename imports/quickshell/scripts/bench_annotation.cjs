// Real JS timings, no native rasterization or GPU claims. Same realm, same points.
const fs=require('node:fs'),path=require('node:path');
const Ink=new Function(fs.readFileSync(path.join(__dirname,'../annotation/InkPolicy.js'),'utf8')+'\nreturn {begin,append,seal,pointBox,overlaps,union,limits};')();
const Paint=new Function(fs.readFileSync(path.join(__dirname,'../annotation/InkPaint.js'),'utf8')+'\nreturn {draw};')();
const stroke=Ink.begin('pen',10,100,0,{width:5,smoothing:0});
for(let i=1;i<4096;i++)Ink.append(stroke,10+i*2,100+30*Math.sin(i/17),i*4,false);
const object=Ink.seal(stroke),box={x:3900,y:65,w:80,h:80};
const context={calls:0};for(const k of ['save','restore','beginPath','moveTo','lineTo','arc','closePath','fill','stroke'])context[k]=()=>{context.calls++};
function work(cull){context.calls=0;Paint.draw(context,object,'sans-serif',cull?box:undefined);return context.calls;}
const fullCalls=work(false),localCalls=work(true);
function bench(cull){const t=process.hrtime.bigint();for(let i=0;i<1000;i++)work(cull);return Number(process.hrtime.bigint()-t)/1e6;}
bench(true);bench(false);const full=[],local=[];for(let i=0;i<7;i++){full.push(bench(false));local.push(bench(true))}full.sort((a,b)=>a-b);local.sort((a,b)=>a-b);
const start=process.hrtime.bigint();let points=0;for(let run=0;run<100;run++){const s=Ink.begin('pen',0,0,0,{});for(let i=1;i<4096;i++)Ink.append(s,i*2,Math.sin(i/13)*50,i*4,false);points+=s.points.length;}
console.log(JSON.stringify({scope:'JS geometry and mock Canvas dispatch only, excludes Qt rasterization, texture upload and compositor',strokePoints:object.points.length,chunks:object.chunks.length,iterations:1000,fullCalls,localCalls,fullMedianMs:+full[3].toFixed(3),localMedianMs:+local[3].toFixed(3),appendPoints:points,appendMs:+(Number(process.hrtime.bigint()-start)/1e6).toFixed(3)},null,2));
