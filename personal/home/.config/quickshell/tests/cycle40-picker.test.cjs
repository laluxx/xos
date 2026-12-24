const test = require('node:test'), assert = require('node:assert/strict');
const fs = require('node:fs'), path = require('node:path'), vm = require('node:vm');
const read = f => fs.readFileSync(path.join(__dirname,'..',f),'utf8');
const plain = v => JSON.parse(JSON.stringify(v));
function scope(file, vars={}) { const ctx=vm.createContext(vars); vm.runInContext(read(file),ctx); return ctx; }

test('completed picker tickets survive later requests until acknowledgement', () => {
    const source=read('services/IslandFilesService.qml');
    const body=source.slice(source.indexOf('    function begin('), source.indexOf('    function clearClipboard(')).replace(/: (?:string|bool|void|var)(?=[,) {])/g,'');
    const vars={ticket:'',pickerMode:'',result:null,completed:[],historyTarget:0,directory:'/home',query:'',entries:[],count:0,directoryRevision:0,shown:true,writing:false,busy:false,error:'',LockService:{locked:false},refresh(){},navigate(){},Quickshell:{},Workspace:scope('components/FileWorkspace.js')};
    Object.defineProperty(vars,'picking',{get(){return !!vars.ticket && vars.result===null;}});
    const c=vm.createContext(vars); vm.runInContext(body,c);
    assert.equal(c.begin('first','files','/home'),true);
    assert.equal(c.begin('second','file','/home'),false);
    c.entries=[{path:'/home/f',directory:false},{path:'/home/d',directory:true}];
    assert.equal(c.chooseMany(['/home/d']),false);
    assert.equal(c.chooseMany(['/home/f']),true);
    assert.equal(c.begin('first','file','/home'),false);
    assert.equal(c.begin('second','file','/home'),true);
    assert.deepEqual(plain(c.status('first')),{state:'selected',paths:['/home/f']});
    assert.equal(c.acknowledge('second'),false);
    c.cancel(); assert.equal(c.acknowledge('second'),true);
    assert.equal(c.acknowledge('first'),true); assert.equal(c.status('first').state,'unknown');
    c.completed=Array.from({length:16},(_,i)=>({ticket:'old'+i,result:{state:'cancelled'}}));
    assert.equal(c.begin('third','file','/home'),false);
    assert.equal(c.acknowledge('old0'),true); assert.equal(c.begin('third','file','/home'),true);
    assert.equal(c.choose({path:'/unlisted',directory:false}),false);
});
test('picker selection excludes navigation folders from file results',()=>{
    const W=scope('components/FileWorkspace.js'), rows=[{path:'/d',directory:true},{path:'/f',directory:false},{path:'/g',directory:false}];
    assert.deepEqual(plain(W.pickerPaths(rows,['/d','/g','/f'],'files')),['/g','/f']);
    assert.deepEqual(plain(W.pickerPaths(rows,['/d','/g'],'file')),['/g']);
    assert.deepEqual(plain(W.pickerPaths(rows,['/f','/d'],'directory')),['/d']);
});
test('OLED defaults make semantic accents optional and expose every appearance control',()=>{
    const settings=read('services/SettingsService.qml'), panel=read('settings/LauncherSection.qml'), catalogue=read('components/SettingsSearch.js');
    for (const [key,value] of [['launcherOled','true'],['launcherModeRail','false'],['launcherExtraActions','false'],['launcherSubtitles','true'],['launcherSemanticColors','false'],['launcherIconTiles','false'],['launcherSelectionOutline','false'],['launcherSelectionMarker','false'],['launcherHoverSelect','true'],['launcherSearchRound','true']]) {
        assert.ok(settings.includes(`property bool ${key}: ${value}`));
        assert.ok(panel.includes(`setting:${key}`)); assert.ok(catalogue.includes(`"id": "${key}"`));
    }
    assert.match(read('services/LauncherService.qml'),/root.modeRailVisible \? root.modeStripHeight \+ root.gap/);
    assert.match(read('bar/island/LauncherPanel.qml'),/visible: LauncherService.modeRailVisible/);
    assert.match(read('theme/Theme.qml'),/launcherGround: root.launcherOled \? "#000000"/);
    assert.match(read('services/LauncherService.qml'),/selectionDuration: Math.round\(Theme.motionDuration/);
});
