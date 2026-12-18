import QtQuick
import "Style.js" as Style

Rectangle {
    id: root

    property alias text: label.text
    property bool active: false
    property bool focused: false
    property bool clickable: false
    property color badgeColor: "transparent"

    signal clicked()

    readonly property bool hasBadge: badgeColor.a > 0.01

    implicitWidth: label.implicitWidth + Style.dp(16)
    implicitHeight: Style.dp(24)
    radius: Math.min(4, theme.radius)

    color: active ? theme.accent
         : hasBadge ? Qt.rgba(badgeColor.r, badgeColor.g, badgeColor.b, theme.isDark ? 0.20 : 0.14)
         : (theme.isDark ? Qt.rgba(1, 1, 1, 0.08) : Qt.rgba(0, 0, 0, 0.06))
    border.width: (focused || chipMouse.activeFocus) ? 2 : 1
    border.color: (focused || chipMouse.activeFocus) ? theme.foreground
                : active ? theme.accent
                : hasBadge ? badgeColor
                : theme.border

    Text {
        id: label
        anchors.centerIn: parent
        color: root.active ? theme.accentForeground
             : root.hasBadge ? root.badgeColor
             : theme.foreground
        font.pixelSize: Style.fs(11)
        font.weight: (root.active || root.hasBadge) ? Font.Bold : Font.Normal
    }

    MouseArea {
        id: chipMouse
        anchors.fill: parent
        visible: root.clickable
        enabled: root.clickable
        cursorShape: Qt.PointingHandCursor
        activeFocusOnTab: root.clickable
        onClicked: root.clicked()
        Keys.onReturnPressed: root.clicked()
        Keys.onSpacePressed: root.clicked()
    }
}
