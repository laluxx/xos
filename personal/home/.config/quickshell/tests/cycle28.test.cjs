const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const read = f => fs.readFileSync(path.join(__dirname,'..',f),'utf8');
function load(f) { const context = vm.createContext({}); vm.runInContext(read(f),context); return context; }
test('settings summons the exact live window with one compositor evaluation', () => {
    const policy=load('components/SettingsSummon.js');
    for (const bad of [-1,0,1.2,Infinity,'123','12;evil']) assert.equal(policy.request(bad),'');
    const request=policy.request(421);
    assert.match(request,/window\.pid == 421 and window\.title == "Settings"/);
    assert.match(request,/assert\(not target/); assert.match(request,/follow = false/);
    assert.match(request,/window = target/); assert.match(request,/target.workspace.id ~= workspace.id/);
    const qml=read('settings/SettingsWindow.qml');
    assert.match(qml,/\["hyprctl", "eval", request\]/);
    assert.match(qml,/function toggle\(\): void \{ root.present\(true\) \}/);
    assert.match(qml,/active: root.visible/);
    assert.match(read('shell.qml'),/function toggleSettings\(\): void \{\s*settingsWindow.toggle\(\)/);
});
test('completion only suggests safe simple executable prefixes', () => {
    const policy=load('components/CommandCompletion.js');
    const names=['git','git-lfs','gitk','gizmo','gi;bad'];
    assert.deepEqual(Array.from(policy.matches('gi',names,2)),['git','git-lfs']);
    for(const bad of ['','git ','echo x','a|b','"g','/g','g;']) assert.equal(policy.matches(bad,names,5).length,0);
    assert.deepEqual(Array.from(policy.matches('git',names,5)),['git-lfs','gitk']);
});
test('command panel is demand-loaded and worker lifetime is independent',()=>{
    const island=read('bar/widgets/DynamicIsland.qml'), service=read('services/CommandService.qml'), panel=read('bar/island/CommandPanel.qml');
    assert.match(island,/command: commandPanel/);
    assert.match(island,/active: root.presentationDemand && islandState.expanded/);
    assert.match(service,/pragma Singleton/); assert.doesNotMatch(service,/\bTimer\s*\{/);
    assert.match(service,/next.slice\(-limit\)/); assert.match(service,/\.slice\(0, 32\)/);
    assert.match(panel,/IslandReader\s*\{/); assert.match(read('components/IslandReader.qml'),/TextEdit.PlainText/); assert.match(panel,/if \(CommandService.start\(field.text, background\) && background\) root.closed\(\)/);
    assert.match(read('Commands.qml'),/commandRunner:CommandService.snapshot\(\)/);
    assert.match(read('services/ControlsService.qml'),/id: "command"/);
});

test('focus-only events do not spawn a client list refresh and structural requests are coalesced',()=>{
    const service=read('services/HyprlandService.qml');
    const focus=service.split('case "activewindowv2":')[1].split('break')[0];
    assert.match(focus,/focusedAddress/); assert.doesNotMatch(focus,/loadClients|clientsSoon/);
    assert.match(service,/case "changefloatingmode":/); assert.match(service,/clientRefreshPending = true/);
    assert.match(service,/if \(root.clientRefreshPending && !root.clientsProcess.running\) root.loadClients\(\)/);
});
