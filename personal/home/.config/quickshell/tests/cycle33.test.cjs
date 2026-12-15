const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');
const path = require('node:path');
const read = p => fs.readFileSync(path.join(__dirname,'..',p),'utf8');
const load = p => {const c=vm.createContext({});vm.runInContext(read(p),c);return c;};
const F=load('components/TerminalFrame.js');
const S=load('components/SettingsSearch.js');
test('terminal frame deltas preserve identity and reject protocol gaps atomically',()=>{
    const rows=[[],[],[],[]]; const frame={sequence:1,rows:4,reset:true,changes:rows.map((r,i)=>[i,r])};
    const a=F.apply([],0,frame); assert.equal(a.length,4);
    const b=F.apply(a,1,{sequence:2,rows:4,reset:false,changes:[[2,['changed']]]});
    assert.equal(a[0],b[0]); assert.notEqual(a[2],b[2]);
    for (const patch of [{sequence:4},{changes:[[4,[]]]},{changes:[[1,[]],[1,[]]]},{rows:5}])
        assert.equal(F.apply(a,1,{sequence:2,rows:4,changes:[],...patch}),null);
    assert.equal(F.apply([],0,{...frame,changes:[[0,[]]]}),null);
});
test('terminal preferences remain discoverable',()=>{
    for (const id of ['sessions','history','colors']) {
        assert.equal(S.destination('terminal-'+id).tab,'utilities');
        assert.ok(read('settings/IslandUtilitySettings.qml').includes('setting:terminal-'+id));
    }
});
