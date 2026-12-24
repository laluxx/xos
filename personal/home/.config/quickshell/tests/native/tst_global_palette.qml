import QtQuick
import QtTest
import "../../components/UniversalSearch.js" as Search
import "../../components/LauncherNavigation.js" as Navigation

TestCase {
    name: "GlobalPalette"
    function test_globalIntent() {
        const data = {apps:[{kind:"app",id:"browser",name:"Browser"}],
            commands:[{kind:"action",id:"annotation",name:"Screen annotation",searchText:Search.actionKeywords("annotation")},
                {kind:"action",id:"annotate",name:"Annotate screenshot",searchText:Search.actionKeywords("annotate")},
                {kind:"panel",id:"files",name:"Island files",searchText:Search.actionKeywords("files")}],
            clipboard:[{kind:"clip",id:"private",name:"Screen annotation"}]}
        for (const query of ["annotate", "annotatite", "annotation", "draw"])
            compare(Search.collectRanked(data, Search.parse(query), [])[0].id, "annotation")
        compare(Search.collectRanked(data, Search.parse("file manager"), [])[0].id, "files")
        verify(Search.collectRanked(data, Search.parse("annotation"), []).every(row => row.id !== "private"))
        compare(Search.collectRanked(data, Search.parse("clip: annotation"), [])[0].id, "private")
    }
    function test_boundedRanking() {
        const apps = []
        for (let i = 0; i < 300; ++i)
            apps.push({kind:"app", id:"editor" + i, name:"Editor " + i})
        apps.push({kind:"app", id:"duplicate", name:"Browser editor"})
        apps.push({kind:"app", id:"duplicate", name:"Editor"})
        const data = {apps:apps, commands:[{kind:"panel",id:"screentime",name:"Screen time",searchText:Search.actionKeywords("screentime")}]}
        const rows = Search.collectRanked(data, Search.parse("editor"), [], 8)
        compare(rows.length, 8)
        compare(rows[0].id, "duplicate")
        compare(rows[1].id, "editor0")
        compare(Search.collectRanked(data, Search.parse("application activity"), [])[0].id, "screentime")
        compare(Search.boundedTypoDistance("annotatite", "annotation", 2), 2)
        compare(Search.boundedTypoDistance("abcd", "abdc", 1), 1)
    }
    function test_defaultScope() {
        const modes = [{id:"desk",prefix:">"},{id:"universal",prefix:"?"},{id:"apps",prefix:""}]
        compare(Navigation.modeFor("annotate",modes,true,true,true).id,"universal")
        compare(Navigation.termFor("annotate",modes,true,true,true),"annotate")
        compare(Navigation.modeFor("annotate",modes,true,true,false).id,"apps")
        compare(Navigation.modeFor(">annotate",modes,true,true,true).id,"desk")
    }
}
