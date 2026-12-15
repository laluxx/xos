import QtQuick
import QtTest
import "../../components/IslandNavigation.js" as Navigation
import "../../components/IslandActions.js" as Actions

// Exercises the production policies in Qt's JavaScript engine and the actual
// Loader/FocusScope lifetime pattern, without opening Wayland surfaces.
Item {
    width: 320; height: 160
    property var route: Navigation.initial()
    property int destroyed: 0
    property bool keyboardAllowed: true
    function dispatch(action): void { route = Navigation.reduce(route, action, 8) }
    FocusScope {
        id: scope
        anchors.fill: parent
        focus: true
        Loader {
            id: panel
            anchors.fill: parent
            active: route.current !== null
            enabled: active && keyboardAllowed
            sourceComponent: !active ? null : route.current.panelId === "files" ? files : terminal
            onLoaded: item.forceActiveFocus()
        }
    }
    Component {
        id: files
        TextInput { objectName: "files"; Component.onDestruction: destroyed++ }
    }
    Component {
        id: terminal
        TextInput { objectName: "terminal"; Component.onDestruction: destroyed++ }
    }
    TestCase {
        name: "IslandNavigationNative"
        when: windowShown
        function init() { route = Navigation.initial(); keyboardAllowed = true; destroyed = 0 }
        function test_return_and_teardown() {
            dispatch({type:"open",panelId:"files"})
            tryCompare(panel.item,"objectName","files")
            dispatch({type:"focus",instanceId:route.current.instanceId,focusKey:"list"})
            const original = route.current.instanceId
            dispatch({type:"push",panelId:"terminal",context:{directory:"/tmp",sessionId:2}})
            tryCompare(panel.item,"objectName","terminal")
            tryCompare(panel.item,"activeFocus",true)
            verify(destroyed >= 1)
            keyboardAllowed = false
            verify(!panel.enabled)
            keyboardAllowed = true
            dispatch({type:"back"})
            compare(route.current.instanceId,original)
            compare(route.current.focusKey,"list")
            tryCompare(panel.item,"objectName","files")
            dispatch({type:"close"})
            verify(!panel.active)
            compare(panel.item,null)
            compare(route.history.length,0)
        }
        function test_live_context() {
            const state = {panel:"files",enabled:true,filesReady:true,canStartTerminal:true,directory:"/tmp"}
            verify(Actions.available("files.openTerminal",state,{directory:"/tmp"}))
            state.picking = true
            verify(!Actions.available("files.openTerminal",state,{directory:"/tmp"}))
            compare(Actions.releaseQuery("cycle 035"),35)
        }
    }
}
