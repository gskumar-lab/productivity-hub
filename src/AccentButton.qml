import QtQuick
import QtQuick.Controls
import "Style.js" as Style

Button {
    id: control

    property bool danger: false

    implicitHeight: Style.dp(36)
    leftPadding: Style.dp(18)
    rightPadding: Style.dp(18)
    topPadding: 0
    bottomPadding: 0
    leftInset: 0
    rightInset: 0
    topInset: 0
    bottomInset: 0
    font.pixelSize: Style.fs(14)
    font.bold: true

    contentItem: Text {
        text: control.text
        color: {
            if (!control.danger)
                return theme.accentForeground;
            var c = theme.red;
            var lum = 0.2126 * c.r + 0.7152 * c.g + 0.0722 * c.b;
            return lum > 0.179 ? "#000000" : "#ffffff";
        }
        font: control.font
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    background: Rectangle {
        radius: Math.min(4, theme.radius)
        color: control.danger ? theme.red : theme.accent
        border.width: control.visualFocus ? 2 : 0
        border.color: theme.foreground
        opacity: control.enabled ? (control.pressed ? 0.78 : control.hovered ? 0.90 : 1.0) : 0.40

        Behavior on opacity {
            NumberAnimation { duration: 100 }
        }
    }
}
