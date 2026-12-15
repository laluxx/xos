import QtQuick
import QtTest
import "../../components/LauncherPreview.js" as Preview

TestCase {
    name: "LauncherPreviewPolicy"
    function test_adaptive_geometry() {
        compare(Preview.layout(900, 400, true).kind, "side")
        compare(Preview.layout(600, 400, true).kind, "compact")
        compare(Preview.layout(600, 100, true).kind, "none")
        verify(Preview.layout(900, 400, true).right < 900)
    }
    function test_private_source_gate() {
        const item = {kind:"clip", id:"secret", name:"secret"}
        verify(Preview.model(item, "universal", "all", {body:"secret"}) === null)
        compare(Preview.model(item, "universal", "clipboard", {body:"secret"}).facts[0].text, "secret")
    }
    function test_same_track_identity() {
        const a = {kind:"panel", id:"now-playing", mediaKey:"track-a"}
        const b = {kind:"panel", id:"now-playing", mediaKey:"track-b"}
        verify(Preview.key(a) !== Preview.key(b))
    }
}
