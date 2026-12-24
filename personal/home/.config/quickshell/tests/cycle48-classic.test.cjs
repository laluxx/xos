const {test}=require('node:test'), assert=require('node:assert/strict');
const fs=require('node:fs'),path=require('node:path');
const read=p=>fs.readFileSync(path.join(__dirname,'..',p),'utf8');
test('classic OLED defaults and reset restore the original capsule without resetting search behavior',()=>{
    const svc=read('services/SettingsService.qml'),panel=read('settings/LauncherSection.qml');
    const reset=panel.slice(panel.indexOf('Restore classic OLED appearance'),panel.indexOf('// ── RESULTS'));
    for(const [key,value] of Object.entries({launcherSearchTop:false,launcherSearchRound:true,launcherOled:true,launcherResultIcons:true,launcherArtwork:false,launcherButtonColors:false,launcherSelectionStrength:10})) {
        assert.match(svc,new RegExp(`property (bool|int) ${key}: ${value}\\b`));
        assert.ok(reset.includes(`SettingsService.set("${key}", ${value})`));
    }
    for(const key of ['launcherGlobalDefault','launcherGlobalFuzzy','launcherGlobalWeb','launcherSearchLocations']) assert.ok(!reset.includes(`SettingsService.set("${key}"`));
});
test('artwork requests are opt-in and do not replace the plain glyph fallback',()=>{
    const panel=read('bar/island/LauncherPanel.qml');
    assert.match(panel,/property bool artwork: SettingsService\.launcherResultIcons && SettingsService\.launcherArtwork/);
    assert.match(panel,/iconSource: !badge\.artwork \? ""/);
    assert.match(panel,/source: badge\.artwork \? badge\.iconSource : ""/);
    assert.match(panel,/source: badge\.artwork \? badge\.picture : ""/);
    assert.match(panel,/visible: SettingsService\.launcherResultIcons/);
    assert.match(panel,/radius: SettingsService\.launcherSearchRound \? height \/ 2/);
    assert.match(panel,/font.weight: row\.modelData\.kind === "calculation"\s*\? Font\.DemiBold : Font\.Normal/);
});
test('shared island headers are bare glyphs by default and decorative tiles are searchable opt-in',()=>{
    const svc=read('services/SettingsService.qml'),header=read('components/IslandPanelHeader.qml');
    assert.match(svc,/property bool islandHeaderTiles: false/);
    assert.match(header,/Theme\.islandHeaderTiles \? 34 : headerGlyph\.implicitWidth/);
    assert.match(header,/Theme\.islandHeaderTiles \? Theme\.accent : Theme\.textMuted/);
    for(const [key,section] of [['launcherArtwork','LauncherSection'],['islandHeaderTiles','IslandUtilitySettings']]) {
        assert.ok(read('components/SettingsSearch.js').includes(`"id": "${key}"`));
        assert.ok(read(`settings/${section}.qml`).includes(`setting:${key}`));
    }
});
