import QtQuick
import QtQuick.Controls.Basic
import "Style.js" as Style

ComboBox {
    id: control

    property string placeholderText: ""
    property bool accentWhenSelected: false

    implicitHeight: Style.dp(38)
    leftPadding: Style.dp(10)
    rightPadding: Style.dp(24)
    topPadding: 0
    bottomPadding: 0
    leftInset: 0
    rightInset: 0
    topInset: 0
    bottomInset: 0
    font.pixelSize: Style.fs(13)

    contentItem: Text {
        leftPadding: Style.dp(2)
        rightPadding: Style.dp(4)
        text: control.displayText !== "" ? control.displayText : control.placeholderText
        font: control.font
        color: (control.accentWhenSelected && control.currentIndex === 0)
               || (control.currentIndex <= 0 && control.placeholderText !== "")
               ? theme.muted
               : (control.accentWhenSelected ? theme.accent : theme.foreground)
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    indicator: Text {
        x: control.width - width - Style.dp(8)
        y: (control.height - height) / 2
        text: "▾"
        color: theme.muted
        font.pixelSize: Style.fs(12)
    }

    background: Rectangle {
        color: theme.isDark ? Qt.rgba(1, 1, 1, 0.04) : Qt.rgba(0, 0, 0, 0.04)
        radius: Math.min(4, theme.radius)
        border.width: control.activeFocus || control.popup.visible ? 2 : 1
        border.color: control.activeFocus || control.popup.visible ? theme.accent : theme.border
    }

    delegate: ItemDelegate {
        width: control.popup.width - 4
        height: Style.dp(32)
        highlighted: control.highlightedIndex === index
        contentItem: Text {
            text: control.textRole !== "" ? modelData[control.textRole] : modelData
            color: highlighted ? theme.accentForeground : theme.foreground
            font: control.font
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
        background: Rectangle {
            radius: Math.min(3, theme.radius)
            color: highlighted ? theme.accent : "transparent"
        }
    }

    popup: Popup {
        y: control.height + 2
        width: Math.max(control.width, Style.dp(110))
        implicitHeight: Math.min(Style.dp(240), contentItem.implicitHeight + 4)
        padding: 2

        contentItem: ListView {
            clip: true
            implicitHeight: contentHeight
            model: control.popup.visible ? control.delegateModel : null
            currentIndex: control.highlightedIndex
            ScrollIndicator.vertical: ScrollIndicator {}
        }

        background: Rectangle {
            color: theme.panel
            border.color: theme.border
            border.width: 1
            radius: Math.min(6, theme.radius)
        }
    }
}
