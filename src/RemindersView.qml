import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Style.js" as Style

Item {
    id: root

    property bool activeTab: false
    property int pendingCancelId: -1
    property int editingId: -1
    readonly property bool modalOpen: confirmCancelReminder.visible || editPopup.visible
                                      || remDatePicker.visible || remTimePicker.visible

    function focusInput() {
        timeField.forceActiveFocus();
    }

    function applyPickedDate(iso) {
        if (!iso || iso === "")
            return;
        var cur = timeField.text.trim();
        var timeMatch = cur.match(/(\d{1,2}:\d{2}(?:\s*[ap]m)?)/i);
        var timePart = timeMatch ? timeMatch[1] : "09:00";
        timeField.text = iso + " " + timePart;
        if (msgField.text.trim() === "")
            msgField.forceActiveFocus();
        else
            timeField.forceActiveFocus();
    }

    function applyPickedTime(timeStr) {
        var cur = timeField.text.trim();
        var prefixMatch = cur.match(/^(\d{4}-\d{2}-\d{2}|today|tomorrow|daily|weekdays)\b/i);
        if (timeStr === "") {
            timeField.text = prefixMatch ? prefixMatch[1] : "";
            return;
        }
        timeField.text = prefixMatch ? (prefixMatch[1] + " " + timeStr) : timeStr;
        if (msgField.text.trim() === "")
            msgField.forceActiveFocus();
        else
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
                        Layout.preferredWidth: Style.dp(270)
                        placeholderText: qsTr("When? (15m, 14:30, tomorrow 9am, daily 9:00)")
                        onAccepted: {
                            if (timeField.text.trim().toLowerCase().match(/^k\d+$/))
                                setReminderBtn.clicked();
                            else
                                msgField.forceActiveFocus();
                        }
                    }

                    FlatButton {
                        id: datePickBtn
                        text: qsTr("Date")
                        implicitHeight: Style.dp(38)
                        onClicked: {
                            var m = timeField.text.match(/(\d{4}-\d{2}-\d{2})/);
                            remDatePicker.x = 0;
                            remDatePicker.y = datePickBtn.height + Style.dp(4);
                            remDatePicker.openWithText(m ? m[1] : "");
                        }

                        DatePickerPopup {
                            id: remDatePicker
                            onDatePicked: function(iso) { root.applyPickedDate(iso); }
                        }
                    }

                    FlatButton {
                        id: timePickBtn
                        text: qsTr("Time")
                        implicitHeight: Style.dp(38)
                        onClicked: {
                            remTimePicker.x = 0;
                            remTimePicker.y = timePickBtn.height + Style.dp(4);
                            remTimePicker.openWithText(timeField.text);
                        }

                        TimePickerPopup {
                            id: remTimePicker
                            onTimePicked: function(t) { root.applyPickedTime(t); }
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

                // Quick Presets Row
                Flow {
                    Layout.fillWidth: true
                    spacing: Style.padXS()

                    Text {
                        text: qsTr("Quick:")
                        color: theme.muted
                        font.pixelSize: Style.fs(12)
                        height: Style.dp(26)
                        verticalAlignment: Text.AlignVCenter
                    }

                    Repeater {
                        model: [
                            { label: "+5m", expr: "5m" },
                            { label: "+10m", expr: "10m" },
                            { label: "+15m", expr: "15m" },
                            { label: "+30m", expr: "30m" },
                            { label: "+1h", expr: "1h" },
                            { label: qsTr("Tomorrow 9:00"), expr: "tomorrow 09:00" },
                            { label: qsTr("Daily 9:00"), expr: "daily 09:00" },
                            { label: qsTr("Every 1h"), expr: "every 1h" }
                        ]
                        delegate: Chip {
                            text: modelData.label
                            active: timeField.text.trim().toLowerCase() === modelData.expr
                            focused: remPresetMouse.activeFocus
                            MouseArea {
                                id: remPresetMouse
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                activeFocusOnTab: true
                                onClicked: {
                                    timeField.text = modelData.expr;
                                    msgField.forceActiveFocus();
                                }
                                Keys.onReturnPressed: clicked(null)
                                Keys.onSpacePressed: clicked(null)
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
                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                    delegate: Rectangle {
                        readonly property var live: (reminders.tick >= 0) ? (reminders.reminderLive(modelData.id) || modelData) : modelData
                        width: ListView.view.width - Style.dp(8)
                        implicitHeight: remRow.implicitHeight + Style.padSM() * 2
                        radius: Math.min(4, theme.radius)
                        color: theme.darkerBackground
                        border.color: (modelData.kind || "") === "task" ? theme.yellow : theme.border
                        border.width: 1

                        RowLayout {
                            id: remRow
                            anchors.fill: parent
                            anchors.leftMargin: Style.padMD()
                            anchors.rightMargin: Style.padSM()
                            anchors.topMargin: Style.padSM()
                            anchors.bottomMargin: Style.padSM()
                            spacing: Style.padSM()

                            Chip {
                                text: "[" + modelData.id + "]"
                                active: true
                            }

                            Chip {
                                text: qsTr("Task")
                                badgeColor: theme.yellow
                                visible: (modelData.kind || "") === "task"
                            }

                            Text {
                                text: live.remainingText || modelData.remainingText
                                color: theme.accent
                                font.pixelSize: Style.fs(14)
                                font.bold: true
                            }

                            Chip {
                                text: modelData.fireAtText || ""
                                visible: (modelData.fireAtText || "") !== ""
                            }

                            Chip {
                                text: modelData.recurrence || ""
                                badgeColor: theme.green
                                visible: (modelData.recurrence || "") !== ""
                            }

                            Text {
                                Layout.fillWidth: true
                                text: modelData.message
                                color: theme.foreground
                                font.pixelSize: Style.fs(14)
                                elide: Text.ElideRight
                            }

                            FlatButton {
                                text: qsTr("+10m")
                                implicitHeight: Style.dp(28)
                                onClicked: reminders.extendReminder(modelData.id, 10)
                            }

                            FlatButton {
                                text: qsTr("Edit")
                                implicitHeight: Style.dp(28)
                                onClicked: {
                                    root.editingId = modelData.id;
                                    editTimeField.text = (modelData.recurrence && modelData.recurrence !== "")
                                        ? modelData.recurrence
                                        : (modelData.fireAtIso || modelData.fireAtText || "10m");
                                    editMsgField.text = modelData.message;
                                    editPopup.open();
                                    editTimeField.forceActiveFocus();
                                }
                            }

                            FlatButton {
                                text: qsTr("Cancel")
                                danger: true
                                implicitHeight: Style.dp(28)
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

                    ColumnLayout {
                        anchors.centerIn: parent
                        visible: reminders.activeReminders.length === 0
                        spacing: Style.padSM()

                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            text: qsTr("No active reminders running.")
                            color: theme.muted
                            font.pixelSize: Style.fs(14)
                        }
                        FlatButton {
                            Layout.alignment: Qt.AlignHCenter
                            text: qsTr("+ Quick 15m Reminder")
                            onClicked: {
                                timeField.text = "15m";
                                msgField.forceActiveFocus();
                            }
                        }
                    }
                }
            }
        }

        // Recent & Missed Reminders History
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: Style.dp(170)
            visible: reminders.history.length > 0
            color: theme.cardBackground
            radius: Math.min(8, theme.radius)
            border.color: reminders.missedCount > 0 ? theme.red : theme.border
            border.width: 1

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: Style.padBase()
                spacing: Style.padXS()

                RowLayout {
                    Layout.fillWidth: true
                    Text {
                        text: reminders.missedCount > 0
                              ? qsTr("Recent & Missed (%1 missed)").arg(reminders.missedCount)
                              : qsTr("Recent Reminders (%1)").arg(reminders.history.length)
                        color: reminders.missedCount > 0 ? theme.red : theme.foreground
                        font.pixelSize: Style.fs(14)
                        font.bold: true
                        Layout.fillWidth: true
                    }
                    FlatButton {
                        text: qsTr("Acknowledge Missed")
                        visible: reminders.missedCount > 0
                        implicitHeight: Style.dp(28)
                        onClicked: reminders.acknowledgeMissed()
                    }
                    FlatButton {
                        text: qsTr("Clear")
                        implicitHeight: Style.dp(28)
                        onClicked: reminders.clearHistory()
                    }
                }

                ListView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: Style.padXS()
                    model: reminders.history
                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                    delegate: Rectangle {
                        width: ListView.view.width - Style.dp(8)
                        implicitHeight: histRow.implicitHeight + Style.padXS() * 2
                        radius: Math.min(4, theme.radius)
                        color: theme.darkerBackground
                        border.color: modelData.status === "missed" ? theme.red : theme.border
                        border.width: 1

                        RowLayout {
                            id: histRow
                            anchors.fill: parent
                            anchors.leftMargin: Style.padSM()
                            anchors.rightMargin: Style.padSM()
                            anchors.topMargin: Style.padXS()
                            anchors.bottomMargin: Style.padXS()
                            spacing: Style.padSM()

                            Chip {
                                text: modelData.status === "missed" ? qsTr("Missed") : qsTr("Fired")
                                badgeColor: modelData.status === "missed" ? theme.red : theme.green
                            }

                            Text {
                                text: modelData.firedAtText || ""
                                color: theme.muted
                                font.pixelSize: Style.fs(12)
                            }

                            Text {
                                Layout.fillWidth: true
                                text: modelData.message || ""
                                color: theme.foreground
                                font.pixelSize: Style.fs(13)
                                elide: Text.ElideRight
                            }

                            FlatButton {
                                text: modelData.recurrence ? qsTr("Re-run (%1)").arg(modelData.recurrence) : qsTr("Re-run 10m")
                                implicitHeight: Style.dp(28)
                                onClicked: reminders.rerunHistory(index)
                            }
                        }
                    }
                }
            }
        }
    }

    Popup {
        id: editPopup
        anchors.centerIn: Overlay.overlay
        width: Math.min(Style.dp(460), root.width - Style.dp(32))
        padding: Style.padBase()
        modal: true
        focus: true
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

        background: Rectangle {
            color: theme.panel
            border.color: theme.border
            border.width: 1
            radius: Math.min(8, theme.radius)
        }

        contentItem: ColumnLayout {
            spacing: Style.padSM()

            Text {
                text: qsTr("Edit Reminder [%1]").arg(root.editingId)
                color: theme.foreground
                font.pixelSize: Style.fs(16)
                font.bold: true
            }

            Field {
                id: editTimeField
                Layout.fillWidth: true
                placeholderText: qsTr("When? (15m, 14:30, tomorrow 9am, daily 9:00)")
                onAccepted: editMsgField.forceActiveFocus()
            }

            Field {
                id: editMsgField
                Layout.fillWidth: true
                placeholderText: qsTr("Reminder message...")
                onAccepted: saveEditBtn.clicked()
            }

            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                FlatButton {
                    text: qsTr("Cancel")
                    onClicked: editPopup.close()
                }
                AccentButton {
                    id: saveEditBtn
                    text: qsTr("Save")
                    onClicked: {
                        if (reminders.updateReminder(root.editingId, editTimeField.text, editMsgField.text))
                            editPopup.close();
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
