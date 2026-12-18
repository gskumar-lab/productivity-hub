import QtQuick
import QtQuick.Controls
import "Style.js" as Style

Button {
    id: control

    property bool danger: false
    property bool active: false
    property bool subtle: false

    flat: true
    readonly property bool isIconOnly: control.text === "×" || control.text === "+"
                                       || control.text === "-" || control.text === "↑"
                                       || control.text === "↓" || control.text === "?"
    implicitHeight: Style.dp(36)
    leftPadding: isIconOnly ? Style.dp(8) : Style.dp(14)
    rightPadding: isIconOnly ? Style.dp(8) : Style.dp(14)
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
        color: control.pressed ? (theme.isDark ? Qt.rgba(1, 1, 1, 0.12) : Qt.rgba(0, 0, 0, 0.10))
             : control.hovered ? (theme.isDark ? Qt.rgba(1, 1, 1, 0.06) : Qt.rgba(0, 0, 0, 0.05))
             : (control.active ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.10)
               : (!control.isIconOnly && !control.subtle ? theme.darkerBackground : "transparent"))
        border.width: control.visualFocus ? 2
                    : (control.active || (!control.isIconOnly && !control.subtle) ? 1 : 0)
        border.color: control.visualFocus ? theme.foreground
                    : control.active ? theme.accent
                    : (control.danger && control.hovered ? theme.red : theme.border)

        Behavior on color {
            ColorAnimation { duration: 100 }
        }
    }
}
