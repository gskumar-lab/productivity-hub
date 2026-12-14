import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Style.js" as Style

Item {
    id: root

    property bool activeTab: false
    property int pendingCancelId: -1
    readonly property bool modalOpen: confirmCancelReminder.visible

    function focusInput() {
        timeField.forceActiveFocus();
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: Style.padBase()

        // New Reminder Form
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: formCol.implicitHeight + Style.padBase() * 2
            color: theme.cardBackground
            radius: Math.min(8, theme.radius)
            border.color: theme.border
            border.width: 1

            ColumnLayout {
                id: formCol
                anchors.fill: parent
                anchors.margins: Style.padBase()
                spacing: Style.padSM()

                RowLayout {
                    Layout.fillWidth: true
                    Text {
                        text: qsTr("Background Reminders (Persist After Window Close)")
                        color: theme.foreground
                        font.pixelSize: Style.fs(18)
                        font.bold: true
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                    FlatButton {
                        text: qsTr("Send Summary Alert")
                        enabled: reminders.activeReminders.length > 0
                        onClicked: reminders.notifySummary(false)
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Style.padSM()

                    Field {
                        id: timeField
                        Layout.preferredWidth: Style.dp(240)
                        placeholderText: qsTr("When? (15m, 2h, 45, 14:30, or k1)")
                        onAccepted: {
                            if (timeField.text.trim().toLowerCase().match(/^k\d+$/))
                                setReminderBtn.clicked();
                            else
                                msgField.forceActiveFocus();
                        }
                    }

                    Field {
                        id: msgField
                        Layout.fillWidth: true
                        placeholderText: qsTr("Remind me to...")
                        onAccepted: setReminderBtn.clicked()
                    }

                    AccentButton {
                        id: setReminderBtn
                        text: qsTr("Set Reminder")
                        onClicked: {
                            if (reminders.addReminder(timeField.text, msgField.text)) {
                                timeField.text = "";
                                msgField.text = "";
                            }
                        }
                    }
                }
            }
        }

        // Active Reminders List
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            color: theme.cardBackground
            radius: Math.min(8, theme.radius)
            border.color: theme.border
            border.width: 1

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: Style.padBase()
                spacing: Style.padSM()

                Text {
                    text: qsTr("Active Reminders (%1)").arg(reminders.activeReminders.length)
                    color: theme.foreground
                    font.pixelSize: Style.fs(15)
                    font.bold: true
                }

                ListView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: Style.padXS()
                    model: reminders.activeReminders

                    delegate: Rectangle {
                        width: ListView.view.width
                        implicitHeight: remRow.implicitHeight + Style.padSM() * 2
                        radius: Math.min(4, theme.radius)
                        color: theme.darkerBackground
                        border.color: theme.border
                        border.width: 1

                        RowLayout {
                            id: remRow
                            anchors.fill: parent
                            anchors.leftMargin: Style.padMD()
                            anchors.rightMargin: Style.padSM()
                            anchors.topMargin: Style.padSM()
                            anchors.bottomMargin: Style.padSM()
                            spacing: Style.padMD()

                            Chip {
                                text: "[" + modelData.id + "]"
                                active: true
                            }

                            Text {
                                text: modelData.remainingText
                                color: theme.accent
                                font.pixelSize: Style.fs(14)
                                font.bold: true
                            }

                            Text {
                                Layout.fillWidth: true
                                text: modelData.message
                                color: theme.foreground
                                font.pixelSize: Style.fs(14)
                                elide: Text.ElideRight
                            }

                            FlatButton {
                                text: qsTr("Cancel")
                                danger: true
                                onClicked: {
                                    root.pendingCancelId = modelData.id;
                                    confirmCancelReminder.ask(
                                        qsTr("Cancel Reminder"),
                                        qsTr("Cancel reminder [%1]: %2?").arg(modelData.id).arg(modelData.message),
                                        qsTr("Cancel Reminder"),
                                        true
                                    );
                                }
                            }
                        }
                    }

                    Text {
                        anchors.centerIn: parent
                        visible: reminders.activeReminders.length === 0
                        text: qsTr("No active reminders running.")
                        color: theme.muted
                        font.pixelSize: Style.fs(14)
                    }
                }
            }
        }
    }

    ConfirmDialog {
        id: confirmCancelReminder
        onConfirmed: reminders.cancelReminder(root.pendingCancelId)
    }
}
