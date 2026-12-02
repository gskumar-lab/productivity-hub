import QtQuick
import "Style.js" as Style

Rectangle {
    id: root

    property alias text: label.text
    property bool active: false

    implicitWidth: label.implicitWidth + Style.dp(16)
    implicitHeight: Style.dp(24)
    radius: Math.min(4, theme.radius)

    color: active ? theme.accent : Qt.rgba(1, 1, 1, 0.08)
    border.width: 1
    border.color: active ? theme.accent : theme.border

    Text {
        id: label
        anchors.centerIn: parent
        color: root.active ? theme.accentForeground : theme.foreground
        font.pixelSize: Style.fs(11)
        font.weight: root.active ? Font.Bold : Font.Normal
    }
}
