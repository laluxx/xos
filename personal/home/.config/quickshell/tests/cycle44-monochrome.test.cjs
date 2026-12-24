const {test} = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const V = require('../components/LauncherVisual.js');
const read = p => fs.readFileSync(path.join(__dirname,'..',p),'utf8');

test('neutral ink stays grayscale and reaches 4.5:1 on dark, light and tinted grounds', () => {
    for (let r=0;r<=10;r++) for(let g=0;g<=10;g++) for(let b=0;b<=10;b++) {
        const ground={r:r/10,g:g/10,b:b/10};
        const ink=V.neutral(ground);
        assert.equal(ink.r,ink.g); assert.equal(ink.g,ink.b);
        assert.ok(V.contrast(ink,ground)>=4.5);
    }
});
test('decorative launcher chrome defaults off and reset agrees with persisted schema', () => {
    const service=read('services/SettingsService.qml'), settings=read('settings/LauncherSection.qml'), search=read('components/SettingsSearch.js');
    for(const key of ['launcherSemanticColors','launcherButtonColors','launcherHelpButton','launcherClearButton','launcherModeRail','launcherExtraActions','launcherIconTiles','launcherArtwork','launcherPinnedMarks','launcherSourceLabels','launcherSelectionOutline','launcherSelectionMarker','launcherEnterHint','launcherSourceBar']) {
        assert.match(service,new RegExp(`property bool ${key}: false`));
        assert.ok(settings.includes(`SettingsService.set("${key}", false)`));
        assert.ok(settings.includes(`setting:${key}`)); assert.ok(search.includes(`"id": "${key}"`));
    }
    for (const key of ['launcherGlobalDefault','launcherGlobalFuzzy','launcherOled','launcherResultIcons','launcherSearchRound','launcherSubtitles']) assert.match(service,new RegExp(`property bool ${key}: true`));
});
test('launcher control coloring is scoped, independent of semantic result accents', () => {
    const panel=read('bar/island/LauncherPanel.qml');
    const buttons=[...panel.matchAll(/\b(?:IconButton|PillButton) \{\n\s*([^\n]+)/g)];
    assert.ok(buttons.length>=8);
    assert.ok(buttons.every(b=>b[1]==='neutral: !SettingsService.launcherButtonColors'));
    assert.match(panel,/SettingsService\.launcherHelpButton \|\| root.helpOpen/);
    assert.match(panel,/enabled: SettingsService\.launcherClearButton/);
    assert.match(panel,/selectionColor: SettingsService\.launcherSemanticColors \? Theme\.accent : Theme\.launcherNeutralInk/);
    assert.match(read('theme/Theme.qml'),/SettingsService\.launcherSemanticColors \? root\.launcherInk\(kind, id, source\) : root\.launcherNeutralInk/);
    for(const name of ['IconButton','PillButton']) assert.match(read(`components/${name}.qml`),/property bool neutral: false/);
});
