import QtQuick
import "Style.js" as Style

Rectangle {
    id: root

    property alias text: label.text
    property bool active: false
    property bool focused: false

    implicitWidth: label.implicitWidth + Style.dp(16)
    implicitHeight: Style.dp(24)
    radius: Math.min(4, theme.radius)

    color: active ? theme.accent
         : (theme.isDark ? Qt.rgba(1, 1, 1, 0.08) : Qt.rgba(0, 0, 0, 0.06))
    border.width: focused ? 2 : 1
    border.color: focused ? theme.foreground : (active ? theme.accent : theme.border)

    Text {
        id: label
        anchors.centerIn: parent
        color: root.active ? theme.accentForeground : theme.foreground
        font.pixelSize: Style.fs(11)
        font.weight: root.active ? Font.Bold : Font.Normal
    }
}
