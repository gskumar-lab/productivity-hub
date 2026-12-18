import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Style.js" as Style

Popup {
    id: root

    property string title: qsTr("Quick Reminder")
    property string defaultDueDate: ""
    property var presets: ["15m", "30m", "1h", "tomorrow 09:00"]
    property string reminderKind: ""
    property alias timeText: timeField.text
    property alias messageText: msgField.text

    anchors.centerIn: Overlay.overlay
    width: Math.min(Style.dp(460), (parent ? parent.width : 500) - Style.dp(32))
    padding: Style.padBase()
    modal: true
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    function openWith(initialTime, initialMsg, dueDate) {
        defaultDueDate = dueDate || "";
        timeField.text = initialTime || "15m";
        msgField.text = initialMsg || "";
        open();
        msgField.forceActiveFocus();
    }

    background: Rectangle {
        color: theme.panel
        border.color: theme.border
        border.width: 1
        radius: Math.min(8, theme.radius)
    }

    contentItem: ColumnLayout {
        spacing: Style.padSM()

        Text {
            text: root.title
            color: theme.foreground
            font.pixelSize: Style.fs(16)
            font.bold: true
        }

        Flow {
            Layout.fillWidth: true
            spacing: Style.padXS()
            Repeater {
                model: root.presets
                delegate: Chip {
                    clickable: true
                    text: modelData
                    active: timeField.text.trim() === modelData
                    onClicked: timeField.text = modelData
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Style.padXS()

            Field {
                id: timeField
                Layout.fillWidth: true
                placeholderText: qsTr("When? (15m, 14:30, tomorrow 9am, 2026-12-20 09:00)")
                onAccepted: msgField.forceActiveFocus()
            }

            FlatButton {
                text: qsTr("Date")
                implicitHeight: Style.dp(38)
                onClicked: {
                    var m = timeField.text.match(/(\d{4}-\d{2}-\d{2})/);
                    datePicker.openWithText(m ? m[1] : root.defaultDueDate);
                }

                DatePickerPopup {
                    id: datePicker
                    y: parent.height + Style.dp(4)
                    x: parent.width - width
                    onDatePicked: function(iso) {
                        timeField.text = Style.combineDateTime(timeField.text, root.defaultDueDate, iso, undefined);
                    }
                }
            }

            FlatButton {
                text: qsTr("Time")
                implicitHeight: Style.dp(38)
                onClicked: timePicker.openWithText(timeField.text)

                TimePickerPopup {
                    id: timePicker
                    y: parent.height + Style.dp(4)
                    x: parent.width - width
                    onTimePicked: function(t) {
                        timeField.text = Style.combineDateTime(timeField.text, root.defaultDueDate, undefined, t);
                    }
                }
            }
        }

        Field {
            id: msgField
            Layout.fillWidth: true
            placeholderText: qsTr("Reminder message...")
            onAccepted: setBtn.clicked()
        }

        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            FlatButton {
                text: qsTr("Cancel")
                onClicked: root.close()
            }
            AccentButton {
                id: setBtn
                text: qsTr("Set Reminder")
                onClicked: {
                    if (reminders.addReminder(timeField.text, msgField.text, root.reminderKind))
                        root.close();
                }
            }
        }
    }
}
