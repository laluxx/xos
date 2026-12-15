#!/usr/bin/env node
// Portable geometry workload and conservative shader fragment coverage.
// The CPU numbers exclude QML, tessellation and GPU rendering.
const fs=require('node:fs'),path=require('node:path'),vm=require('node:vm');
const {performance}=require('node:perf_hooks');
const policy=vm.createContext({});
vm.runInContext(fs.readFileSync(path.join(__dirname,'../desktop/SpectrumPolicy.js'),'utf8'),policy);
const count=600;
const scenes=[];
for(const [w,h] of [[1920,1080],[2560,1440],[3840,2160]]){
    for(const detail of [64,192,384]){
        const options=policy.normalise({contourDetail:detail,contourStyle:'double'});
        const basis=policy.contourBasis(w,h,options),sections=policy.contourSections(basis);
        let checksum=0;
        for(let i=0;i<50;i++)policy.contourMesh(basis,w,h,policy.animatedSample(i/30),options);
        const start=performance.now();
        for(let i=0;i<count;i++){
            const mesh=policy.contourMesh(basis,w,h,policy.animatedSample(i/30),options);
            for(const section of Object.values(sections)) checksum+=policy.sectionMesh(mesh,section).outer.length;
        }
        const tiles=policy.contourTiles(w,h,options),pixels=tiles.reduce((s,b)=>s+b.width*b.height,0);
        scenes.push({width:w,height:h,detail,frames:count,meanJsMs:(performance.now()-start)/count,
            plannedTiles:tiles.length,tileArea:pixels,fullscreenArea:w*h,coverage:pixels/(w*h),checksum});
    }
}
console.log(JSON.stringify({scope:'JS mesh generation plus synthetic audio and section splitting; geometric shader coverage, not native GPU timing',scenes},null,2));
