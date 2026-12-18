import QtQuick
import QtQuick.Controls
import "Style.js" as Style

Button {
    id: control

    property bool active: false

    implicitHeight: Style.dp(36)
    leftPadding: Style.dp(16)
    rightPadding: Style.dp(16)
    topPadding: 0
    bottomPadding: 0
    leftInset: 0
    rightInset: 0
    topInset: 0
    bottomInset: 0
    font.pixelSize: Style.fs(14)
    font.bold: control.active

    contentItem: Text {
        text: control.text
        color: control.active ? theme.accentForeground : theme.foreground
        font: control.font
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    background: Rectangle {
        radius: Math.min(4, theme.radius)
        color: control.active ? theme.accent
             : control.hovered ? (theme.isDark ? Qt.rgba(1, 1, 1, 0.07) : Qt.rgba(0, 0, 0, 0.05))
             : "transparent"
        border.width: control.visualFocus ? 2 : (control.active ? 0 : 1)
        border.color: control.visualFocus ? theme.foreground : theme.border

        Behavior on color {
            ColorAnimation { duration: 120 }
        }
    }
}
