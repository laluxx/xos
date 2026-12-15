import QtQuick
import QtTest
import "../../components/ReaderPolicy.js" as Policy

Item {
    width: 400; height: 200
    TextEdit { id: editor; width: parent.width; readOnly: true; textFormat: TextEdit.MarkdownText }
    TestCase {
        name: "IslandReaderPolicy"
        function test_rendered_offsets() {
            editor.textFormat = TextEdit.MarkdownText
            editor.text = "# Title\n\n**Search** and `search`"
            const rendered = editor.getText(0,editor.length)
            verify(!rendered.includes("**"))
            const found = Policy.matches(rendered,"search",false)
            compare(found.ranges.length,2)
            editor.select(found.ranges[0][0],found.ranges[0][1])
            compare(editor.selectedText,"Search")
        }
        function test_readonly_programmatic_append() {
            editor.textFormat = TextEdit.PlainText
            editor.text = "first\n"
            editor.insert(editor.length,"second")
            compare(editor.getText(0,editor.length),"first\nsecond")
        }
        function test_bounds() {
            compare(Policy.matches("x".repeat(2001),"x",false).ranges.length,2000)
            compare(Policy.reveal(100,1000,200,310,330,12),142)
        }
    }
}
