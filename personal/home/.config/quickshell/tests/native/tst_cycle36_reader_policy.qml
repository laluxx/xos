import QtQuick
import QtTest
import "../../components/ReaderPolicy.js" as Policy

Item {
    TextEdit { id: editor; textFormat: TextEdit.MarkdownText }
    TestCase {
        name: "Cycle36ReaderPolicy"
        function test_renderedOutline() {
            const source = "# Start **bold**\n\n😀 introduction\n\n## Details\n\nBody"
            editor.text = source
            const rendered = editor.getText(0, editor.length)
            const headings = Policy.outline(source, rendered)
            compare(headings.length, 2)
            compare(headings[1].offset, rendered.indexOf("Details"))
            editor.select(headings[1].offset, headings[1].offset + headings[1].title.length)
            compare(editor.selectedText, "Details")
        }
        function test_overlap() {
            compare(Policy.overlap("discard abcabc", "abcabc new"), 6)
            compare(Policy.retainedOffset(9, 8, 6), 1)
            compare(Policy.progress(100, 300, 100), 0.5)
        }
    }
}
