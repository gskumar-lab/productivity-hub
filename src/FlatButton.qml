import QtQuick
import QtQuick.Controls
import "Style.js" as Style

Button {
    id: control

    property bool danger: false
    property bool active: false

    flat: true
    implicitHeight: Style.dp(36)
    leftPadding: control.text.length <= 2 ? Style.dp(6) : Style.dp(14)
    rightPadding: control.text.length <= 2 ? Style.dp(6) : Style.dp(14)
    topPadding: 0
    bottomPadding: 0
    leftInset: 0
    rightInset: 0
    topInset: 0
    bottomInset: 0
    font.pixelSize: Style.fs(14)

    contentItem: Text {
        text: control.text
        color: !control.enabled ? theme.muted
             : control.danger ? theme.red
             : control.active ? theme.accent
             : theme.foreground
        font: control.font
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    background: Rectangle {
        radius: Math.min(4, theme.radius)
        color: control.pressed ? Qt.rgba(1, 1, 1, 0.12)
             : control.hovered ? Qt.rgba(1, 1, 1, 0.06)
             : "transparent"
        border.width: control.active ? 1 : 0
        border.color: theme.accent

        Behavior on color {
            ColorAnimation { duration: 100 }
        }
    }
}
