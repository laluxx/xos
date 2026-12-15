const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const read = p => fs.readFileSync(path.join(__dirname,'..',p),'utf8');
const w = vm.createContext({}); vm.runInContext(read('components/FileWorkspace.js'),w);
const plain = o => JSON.parse(JSON.stringify(o));
const rows = Array.from({length:100},(_,i)=>({path:'/a/'+i}));
test('selection is bounded, path-based and supports toggles and ranges',()=>{
    assert.deepEqual(plain(w.select(rows,[],2,-1,false,false)),{paths:['/a/2'],anchor:2});
    assert.deepEqual(plain(w.select(rows,['/a/2'],4,2,false,true)).paths,['/a/2','/a/3','/a/4']);
    assert.deepEqual(plain(w.select(rows,['/a/2'],2,2,true,false)).paths,[]);
    assert.equal(w.select(rows,[],99,0,false,true).paths.length,64);
    assert.deepEqual(plain(w.retain(rows.slice(0,3),['/a/2','/a/9','/a/2'])),['/a/2']);
});
test('history branches only after a new successful visit and stays bounded',()=>{
    assert.deepEqual(plain(w.visit(['/a','/b','/c'],1,'/d')),{history:['/a','/b','/d'],cursor:2});
    assert.deepEqual(plain(w.visit(['/a','/b'],0,'/a')),{history:['/a','/b'],cursor:0});
    assert.equal(w.visit(rows.map(r=>r.path),99,'/new').history.length,80);
});
test('bookmarks normalize invalid input and toggle by identity',()=>{
    assert.deepEqual(plain(w.bookmarks(['relative','/a','/a',null],'/b')),['/a','/b']);
    assert.deepEqual(plain(w.bookmarks(['/a','/b'],'/a')),['/b']);
    assert.equal(w.sizeLabel(2048),'2.0 KiB');
});
test('settings and picker are integrated without enabling mutations in picker mode',()=>{
    const settings = read('settings/IslandUtilitySettings.qml'), search = read('components/SettingsSearch.js'), service = read('services/IslandFilesService.qml');
    for (const id of ['sort','details','thumbnails']) { assert.ok(settings.includes('setting:files-'+id)); assert.ok(search.includes('"files-'+id+'"')); }
    assert.match(service,/writable: shown && !picking/);
    assert.match(service,/pickerMode !== "files"/);
    assert.match(service,/discardOperationResult = true/);
});
