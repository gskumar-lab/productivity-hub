import QtQuick
import QtQuick.Controls.Basic
import "Style.js" as Style

TextArea {
    id: control

    implicitHeight: Style.dp(100)
    color: theme.foreground
    placeholderTextColor: theme.muted
    selectionColor: theme.selection
    selectedTextColor: theme.foreground
    font.pixelSize: Style.fs(14)
    leftPadding: Style.dp(12)
    rightPadding: Style.dp(12)
    topPadding: Style.dp(10)
    bottomPadding: Style.dp(10)
    selectByMouse: true
    wrapMode: TextEdit.Wrap

    background: Rectangle {
        color: theme.isDark ? Qt.rgba(1, 1, 1, 0.04) : Qt.rgba(0, 0, 0, 0.04)
        radius: Math.min(4, theme.radius)
        border.width: 1
        border.color: control.activeFocus ? theme.accent : theme.border

        Behavior on border.color {
            ColorAnimation { duration: 120 }
        }
    }
}
