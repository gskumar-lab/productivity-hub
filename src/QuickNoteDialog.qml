import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Style.js" as Style

Dialog {
    id: root

    modal: true
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(Style.dp(500), parent ? parent.width - Style.dp(48) : 500)
    padding: Style.padXL()
    closePolicy: Popup.CloseOnEscape

    function openCapture() {
        quickInput.text = "";
        open();
    }

    background: Rectangle {
        color: theme.panel
        radius: Math.min(8, theme.radius)
        border.color: theme.border
        border.width: 1
    }

    onOpened: Qt.callLater(function() { quickInput.forceActiveFocus(); })

    contentItem: ColumnLayout {
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true
        spacing: Style.padMD()

        Text {
            text: qsTr("Quick Note")
            color: theme.foreground
            font.pixelSize: Style.fs(18)
            font.bold: true
        }

        Field {
            id: quickInput
            Layout.fillWidth: true
            placeholderText: qsTr("Capture timestamped quick note...")
            onAccepted: saveBtn.clicked()
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Style.padSM()
            Item { Layout.fillWidth: true }
            FlatButton { text: qsTr("Cancel"); onClicked: root.close() }
            AccentButton {
                id: saveBtn
                text: qsTr("Save")
                enabled: quickInput.text.trim() !== ""
                onClicked: {
                    if (notesModel.addQuickNote(quickInput.text))
                        root.close();
                }
            }
        }
    }
}
