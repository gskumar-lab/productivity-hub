import QtQuick
import QtQuick.Layouts
import "Style.js" as Style

RowLayout {
    id: root

    property bool checked: false
    property string text: ""
    property int textSize: Style.fs(13)

    signal toggled(bool checked)

    spacing: Style.padXS()

    Rectangle {
        width: Style.dp(20)
        height: Style.dp(20)
        radius: Math.min(4, theme.radius)
        color: root.checked ? theme.accent : "transparent"
        border.width: boxMouse.activeFocus ? 2 : 1
        border.color: boxMouse.activeFocus ? theme.foreground
                    : (root.checked ? theme.accent : theme.border)

        Text {
            anchors.centerIn: parent
            visible: root.checked
            text: "✔"
            color: theme.accentForeground
            font.pixelSize: Style.fs(12)
            font.bold: true
        }

        MouseArea {
            id: boxMouse
            anchors.fill: parent
            cursorShape: Qt.PointingHandCursor
            activeFocusOnTab: true
            onClicked: root.toggled(!root.checked)
            Keys.onSpacePressed: root.toggled(!root.checked)
            Keys.onReturnPressed: root.toggled(!root.checked)
        }
    }

    Text {
        visible: root.text !== ""
        text: root.text
        color: theme.foreground
        font.pixelSize: root.textSize

        MouseArea {
            anchors.fill: parent
            cursorShape: Qt.PointingHandCursor
            onClicked: root.toggled(!root.checked)
        }
    }
}
