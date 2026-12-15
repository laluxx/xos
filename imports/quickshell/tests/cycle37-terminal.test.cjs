const test=require('node:test'),assert=require('node:assert/strict');
const P=require('../components/TerminalSession.js');
const fs=require('node:fs'),path=require('node:path');
const read=f=>fs.readFileSync(path.join(__dirname,'..',f),'utf8');
test('session labels are bounded and exclude terminal control characters',()=>{
    assert.equal(P.name('  Monad compiler  '),'Monad compiler');
    for(const bad of ['', '  ', 'x'.repeat(49),'bad\u001b[31m','a\nb',null])assert.equal(P.name(bad),'');
    assert.equal(P.name('日本語 🐚'),'日本語 🐚');
});
test('requests are scoped to the visible selected session and exact ticket',()=>{
    const ticket=P.ticket(14,3);
    assert.deepEqual(ticket,{id:15,session:3});
    assert.equal(P.matches(ticket,3,{request:15},true,false),true);
    for(const [session,response,shown,locked] of [[4,{request:15},true,false],[3,{request:14},true,false],[3,{request:15},false,false],[3,{request:15},true,true],[3,{request:'15'},true,false]])assert.equal(P.matches(ticket,session,response,shown,locked),false);
    assert.equal(P.matches(null,3,{request:15},true,false),false);
    assert.equal(P.ticket(2147483647,3).id,1);
});
test('transcript replies are bounded in rendered UTF-16 units and final viewport preserves text',()=>{
    assert.equal(P.transcript({text:'😀'.repeat(131072),truncated:true}),true);
    assert.equal(P.transcript({text:'😀'.repeat(131073),truncated:true}),false);
    assert.equal(P.transcript({text:'x',truncated:'yes'}),false);
    assert.equal(P.visibleText([[[3,'界a'],[2,'  ']],[[2,' x']]]),'界a\n x');
    for(const invalid of ['relative','/bad\0','/'+ 'x'.repeat(4096),null])assert.equal(P.directory(invalid),false);
    assert.equal(P.directory('/tmp/project with spaces'),true);
});
test('terminal session discovery and cursor preference use existing launcher/settings paths',()=>{
    assert.match(read('services/LauncherService.qml'),/terminal-session-/);
    assert.match(read('bar/island/LauncherPanel.qml'),/if \(!entry.sessionId\) LauncherService.rememberAction/);
    assert.match(read('bar/widgets/DynamicIsland.qml'),/takeDirectory\(context.directory\)/);
    assert.match(read('settings/IslandUtilitySettings.qml'),/setting:terminal-cursor/);
    assert.match(read('components/SettingsSearch.js'),/terminal-cursor/);
});
