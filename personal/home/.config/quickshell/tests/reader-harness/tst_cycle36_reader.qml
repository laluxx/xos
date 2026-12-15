import QtQuick
import QtTest
import "../../components"

Item {
    width: 600; height: 480
    IslandReader {
        id: reader
        width: 450; height: 350
    }
    TestCase {
        name: "Cycle36Reader"
        when: windowShown
        property var editor: findChild(reader, "readerText")
        property var query: findChild(reader, "readerQuery")
        property var viewport: findChild(reader, "readerViewport")
        function init() {
            reader.dismissFind()
            reader.outlineOpen = false
            reader.streaming = false
            reader.followTail = false
            reader.markdown = false
            reader.zoomOffset = 0
            reader.width = 450
            reader.documentText = ""
            reader.documentKey += "x"
            wait(50)
        }
        function test_find_navigation_and_passive_append() {
            reader.streaming = true
            reader.documentText = "find one\n" + "ordinary line\n".repeat(80) + "find two"
            tryCompare(editor, "length", reader.documentText.length)
            reader.find()
            query.text = "find"
            reader.jump(-1)
            compare(reader.matchIndex, 1)
            compare(editor.selectedText, "find")
            const selected = editor.selectionStart
            reader.scrollTo(0)
            reader.documentText += "\nfind three"
            tryCompare(reader, "publication", reader.publication + 1)
            tryCompare(reader, "indexedPublication", reader.publication)
            compare(reader.matchIndex, 1)
            compare(editor.selectionStart, selected)
            compare(viewport.contentY, 0)
            reader.jump(1)
            compare(reader.matchIndex, 2)
            reader.dismissFind()
            verify(!reader.hasSelection)
        }
        function test_rolling_selection_and_anchor() {
            const retained = "unique middle\n" + "ordinary line\n".repeat(100)
            reader.streaming = true
            reader.documentText = "discard this\n" + retained
            tryCompare(editor, "length", reader.documentText.length)
            editor.select(13,19)
            reader.scrollTo(100)
            reader.documentText = retained + "new line\n"
            tryCompare(editor, "length", reader.documentText.length)
            compare(editor.selectedText, "unique")
            compare(editor.selectionStart, 0)
            verify(viewport.contentY > 0)
        }
        function test_outline_and_reflow() {
            reader.markdown = true
            reader.documentText = "# Start\n\n" + "Some ordinary long text that wraps across the width. ".repeat(80) + "\n\n## Details\n\n" + "Tail text. ".repeat(120)
            tryVerify(() => reader.sections.length === 2)
            reader.jumpSection(1)
            verify(viewport.contentY > 0)
            const anchor = reader.anchorPosition
            reader.zoom(3)
            wait(50)
            verify(Math.abs(reader.anchorPosition - anchor) < 100)
            reader.width = 260
            wait(50)
            verify(viewport.height > 0)
            verify(reader.readingProgress >= 0 && reader.readingProgress <= 1)
        }
    }
}
