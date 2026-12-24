import QtQuick
import Quickshell
import Quickshell.Io

Item {
    id: root
    property bool ready: false

    Process {
        command: ["test", "-s", Quickshell.shellPath("desktop/.generated/contour-25.frag.qsb")]
        running: true
        onExited: (code, status) => root.ready = code === 0
    }
}
