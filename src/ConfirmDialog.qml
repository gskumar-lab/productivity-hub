import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Style.js" as Style

Dialog {
    id: root

    property string heading: qsTr("Confirm")
    property string message: ""
    property string confirmLabel: qsTr("Confirm")
    property bool danger: false

    signal confirmed()
    signal cancelled()

    width: Math.min(Style.dp(460), parent ? parent.width - Style.dp(48) : 460)
    padding: Style.padXL()
    modal: true
    parent: Overlay.overlay
    anchors.centerIn: parent
    closePolicy: Popup.CloseOnEscape

    function ask(newHeading, newMessage, newLabel, isDanger) {
        heading = newHeading;
        message = newMessage;
        confirmLabel = newLabel;
        danger = !!isDanger;
        open();
    }

    onOpened: Qt.callLater(function() { cancelButton.forceActiveFocus(); })
    onRejected: root.cancelled()

    background: Rectangle {
        color: theme.panel
        radius: Math.min(8, theme.radius)
        border.width: 1
        border.color: root.danger ? Qt.rgba(theme.red.r, theme.red.g, theme.red.b, 0.5)
                                  : theme.border
    }

    Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.55) }

    contentItem: ColumnLayout {
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true
        width: root.availableWidth
        spacing: Style.padBase()

        Text {
            text: root.heading
            color: root.danger ? theme.red : theme.foreground
            font.pixelSize: Style.fs(18)
            font.bold: true
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }

        Text {
            text: root.message
            color: theme.foreground
            opacity: 0.88
            font.pixelSize: Style.fs(14)
            wrapMode: Text.Wrap
            lineHeight: 1.35
            Layout.fillWidth: true
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Style.padSM()

            Item { Layout.fillWidth: true }

            FlatButton {
                id: cancelButton
                text: qsTr("Cancel")
                onClicked: {
                    root.cancelled();
                    root.close();
                }
            }

            AccentButton {
                text: root.confirmLabel
                danger: root.danger
                onClicked: {
                    root.close();
                    root.confirmed();
                }
            }
        }
    }
}
