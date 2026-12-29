import QtQuick

// Shared by the real desktop and headless mouse-event regressions.
TapHandler {
    property bool editing: false
    signal navigate(int direction)

    acceptedButtons: Qt.LeftButton
    onDoubleTapped: {
        if (!editing)
            navigate((point.modifiers & Qt.ShiftModifier) ? -1 : 1)
    }
}
