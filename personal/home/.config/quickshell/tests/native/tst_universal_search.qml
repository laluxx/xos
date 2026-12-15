import QtQuick
import QtTest
import "../../components/UniversalSearch.js" as Search

TestCase {
    name: "UniversalSearch"
    function test_scopedLiteralAndFuzzy() {
        compare(Search.parse("settings: ~wp").source, "settings")
        verify(Search.parse("settings: ~wp").fuzzy)
        const row = {kind:"app", id:"firefox", name:"Firefox"}
        compare(Search.score(row, "ffx", false), -1)
        verify(Search.score(row, "ffx", true) > 0)
    }
    function test_privacyAndGrouping() {
        const app = {kind:"app",id:"app",name:"Test"}
        const clip = {kind:"clip",id:"secret",name:"Test"}
        const settings = {kind:"setting",id:"setting",name:"Test"}
        const data = {apps:[app],clipboard:[clip],settings:[settings]}
        const rows = Search.collect(data, Search.parse("Test"), [])
        compare(rows.length, 2)
        compare(rows[0].source, "apps")
        compare(Search.groupStep(rows, 0, 1), 1)
        compare(Search.collect(data, Search.parse("clip: Test"), []).length, 1)
        compare(Search.remember([], clip).length, 0)
    }
}
