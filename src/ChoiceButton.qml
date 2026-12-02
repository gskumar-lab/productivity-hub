import QtQuick
import QtQuick.Controls
import "Style.js" as Style

Button {
    id: control

    property bool active: false

    implicitHeight: Style.dp(34)
    leftPadding: Style.dp(16)
    rightPadding: Style.dp(16)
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
             : control.hovered ? Qt.rgba(1, 1, 1, 0.07)
             : "transparent"
        border.width: control.active ? 0 : 1
        border.color: Qt.rgba(1, 1, 1, 0.18)

        Behavior on color {
            ColorAnimation { duration: 120 }
        }
    }
}
