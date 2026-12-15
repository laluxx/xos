import QtQuick
import QtTest
import "../../components/SettingsSearch.js" as Search
import "../../components/IslandPresentation.js" as Presentation

Item {
    id: root
    width: 320; height: 240
    Item {
        id: hiddenGroup
        visible: false
        Item { objectName: "setting:example"; width: 100; height: 20 }
    }
    Flickable {
        id: scroll
        width: 300; height: 120
        contentWidth: width; contentHeight: 600
        Item {
            id: row
            objectName: "setting:example"
            y: 400; width: 200; height: 36
            TextInput { id: field; width: 100; height: 30; activeFocusOnTab: true }
        }
    }
    TestCase {
        name: "SettingsRevealNative"
        when: windowShown
        function test_hidden_anchor_and_visible_focus() {
            compare(Search.anchor(hiddenGroup, "example"), null)
            compare(Search.anchor(scroll.contentItem, "example"), row)
            compare(Search.focusable(row), field)
            field.forceActiveFocus()
            verify(field.activeFocus)
        }
        function test_scroll_to_production_geometry() {
            const p = row.mapToItem(scroll.contentItem, 0, 0)
            scroll.contentY = Search.revealOffset(0, scroll.height,
                scroll.contentHeight, p.y, row.height, 10)
            compare(scroll.contentY, 326)
        }
        function test_presentation() {
            compare(Presentation.layer(true, true, true, true, true, true), "panel")
            compare(Presentation.layer(true, false, false, true, false, false), "osd")
            compare(Presentation.weights(1.1, -0.1).unified, 1)
        }
    }
}
