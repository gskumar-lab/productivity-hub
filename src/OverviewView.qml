import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Style.js" as Style

Item {
    id: root

    signal openTab(int tabIndex)
    signal dismissOverview()
    signal openQuickNote()
    readonly property bool modalOpen: quickReminderPopup.visible

    function combineDateTime(existingExpr, pickedDate, pickedTime) {
        var cur = (existingExpr || "").trim();
        var dateMatch = cur.match(/^(\d{4}-\d{2}-\d{2}|today|tomorrow)\b/i);
        var timeMatch = cur.match(/(\d{1,2}:\d{2}(?:\s*[ap]m)?)/i);
        var d = pickedDate !== undefined ? pickedDate : (dateMatch ? dateMatch[1] : "");
        var t = pickedTime !== undefined ? pickedTime : (timeMatch ? timeMatch[1] : "09:00");
        if (t === "")
            return d;
        return d !== "" ? (d + " " + t) : t;
    }

    function priorityColor(prio) {
        if (prio === "A") return theme.red;
        if (prio === "B") return theme.yellow;
        if (prio === "C") return theme.accent;
        if (prio === "D") return theme.green;
        if (prio !== "") return theme.muted;
        return "transparent";
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: Style.padBase()

        // Header Card
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: headerFlow.implicitHeight + Style.padMD() * 2
            color: theme.cardBackground
            radius: Math.min(8, theme.radius)
            border.color: theme.border
            border.width: 1

            Flow {
                id: headerFlow
                anchors.fill: parent
                anchors.margins: Style.padMD()
                spacing: Style.padSM()

                ColumnLayout {
                    width: Math.max(Style.dp(220), headerFlow.width - Style.dp(430))
                    spacing: 2

                    Text {
                        text: qsTr("Daily Overview")
                        color: theme.foreground
                        font.pixelSize: Style.fs(20)
                        font.bold: true
                    }
                    Text {
                        text: qsTr("%1  •  %2").arg(routine.todayLabel).arg(gitSync.statusText)
                        color: gitSync.conflict ? theme.red : theme.muted
                        font.pixelSize: Style.fs(12)
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                }

                AccentButton {
                    text: qsTr("+ Quick Note")
                    onClicked: root.openQuickNote()
                }

                FlatButton {
                    id: quickRemHeaderBtn
                    text: qsTr("+ Quick Reminder")
                    font.bold: true
                    background: Rectangle {
                        radius: Math.min(4, theme.radius)
                        color: quickRemHeaderBtn.pressed ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.24)
                             : quickRemHeaderBtn.hovered ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.16)
                             : Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.10)
                        border.width: quickRemHeaderBtn.visualFocus ? 2 : 1
                        border.color: quickRemHeaderBtn.visualFocus ? theme.foreground : theme.accent
                    }
                    contentItem: Text {
                        text: quickRemHeaderBtn.text
                        color: theme.accent
                        font: quickRemHeaderBtn.font
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    onClicked: {
                        quickRemTimeField.text = "15m";
                        quickRemMsgField.text = "";
                        quickReminderPopup.open();
                        quickRemMsgField.forceActiveFocus();
                    }
                }

                FlatButton {
                    id: syncNowHeaderBtn
                    visible: gitSync.hasRemote
                    enabled: !gitSync.syncing
                    text: gitSync.syncing ? qsTr("Syncing...") : qsTr("Sync Now")
                    font.bold: true
                    background: Rectangle {
                        radius: Math.min(4, theme.radius)
                        color: syncNowHeaderBtn.pressed ? Qt.rgba(theme.green.r, theme.green.g, theme.green.b, 0.20)
                             : syncNowHeaderBtn.hovered ? Qt.rgba(theme.green.r, theme.green.g, theme.green.b, 0.12)
                             : theme.darkerBackground
                        border.width: syncNowHeaderBtn.visualFocus ? 2 : 1
                        border.color: !syncNowHeaderBtn.enabled ? theme.muted
                                    : gitSync.conflict ? theme.red
                                    : theme.border
                    }
                    onClicked: gitSync.sync(true)
                }
            }
        }

        // Scrollable Dashboard Body
        ScrollView {
            id: dashScroll
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true

            ColumnLayout {
                width: dashScroll.availableWidth
                spacing: Style.padBase()

                // KPI Summary Strip
                Flow {
                    Layout.fillWidth: true
                    spacing: Style.padSM()

                    // 1. Routine KPI
                    Rectangle {
                        width: Math.max(Style.dp(136), (dashScroll.availableWidth - Style.padSM() * 4) / 5)
                        implicitHeight: kpiRoutineCol.implicitHeight + Style.padMD() * 2
                        color: theme.cardBackground
                        radius: Math.min(8, theme.radius)
                        border.color: kpiRoutineMouse.containsMouse ? theme.accent : theme.border
                        border.width: 1

                        MouseArea {
                            id: kpiRoutineMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.openTab(1)
                        }

                        ColumnLayout {
                            id: kpiRoutineCol
                            anchors.fill: parent
                            anchors.margins: Style.padMD()
                            spacing: Style.padXS()
                            Text { text: qsTr("Routine"); color: theme.muted; font.pixelSize: Style.fs(11); font.bold: true }
                            Text {
                                text: routine.totalCount > 0 ? (routine.progressPercent + "%") : "—"
                                color: theme.green
                                font.pixelSize: Style.fs(20)
                                font.bold: true
                            }
                            Text {
                                text: qsTr("%1 of %2 done").arg(routine.doneCount).arg(routine.totalCount)
                                color: theme.muted
                                font.pixelSize: Style.fs(11)
                            }
                        }
                    }

                    // 2. Tasks KPI
                    Rectangle {
                        width: Math.max(Style.dp(136), (dashScroll.availableWidth - Style.padSM() * 4) / 5)
                        implicitHeight: kpiTasksCol.implicitHeight + Style.padMD() * 2
                        color: theme.cardBackground
                        radius: Math.min(8, theme.radius)
                        border.color: kpiTasksMouse.containsMouse ? theme.accent : theme.border
                        border.width: 1

                        MouseArea {
                            id: kpiTasksMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.openTab(2)
                        }

                        ColumnLayout {
                            id: kpiTasksCol
                            anchors.fill: parent
                            anchors.margins: Style.padMD()
                            spacing: Style.padXS()
                            Text { text: qsTr("Tasks"); color: theme.muted; font.pixelSize: Style.fs(11); font.bold: true }
                            Text {
                                text: tasksModel.pendingCount
                                color: tasksModel.overdueCount > 0 ? theme.red : theme.accent
                                font.pixelSize: Style.fs(20)
                                font.bold: true
                            }
                            Text {
                                text: qsTr("%1 today · %2 overdue").arg(tasksModel.todayCount).arg(tasksModel.overdueCount)
                                color: tasksModel.overdueCount > 0 ? theme.red : theme.muted
                                font.pixelSize: Style.fs(11)
                            }
                        }
                    }

                    // 3. Timers KPI
                    Rectangle {
                        width: Math.max(Style.dp(136), (dashScroll.availableWidth - Style.padSM() * 4) / 5)
                        implicitHeight: kpiTimersCol.implicitHeight + Style.padMD() * 2
                        color: theme.cardBackground
                        radius: Math.min(8, theme.radius)
                        border.color: kpiTimersMouse.containsMouse ? theme.accent : theme.border
                        border.width: 1

                        MouseArea {
                            id: kpiTimersMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.openTab(3)
                        }

                        ColumnLayout {
                            id: kpiTimersCol
                            anchors.fill: parent
                            anchors.margins: Style.padMD()
                            spacing: Style.padXS()
                            Text { text: qsTr("Timers"); color: theme.muted; font.pixelSize: Style.fs(11); font.bold: true }
                            Text {
                                text: timers.activeTimers.length
                                color: timers.hasRunning ? theme.yellow : theme.foreground
                                font.pixelSize: Style.fs(20)
                                font.bold: true
                            }
                            Text {
                                text: (timers.tick >= 0 && timers.activeTimers.length > 0)
                                      ? (timers.timerLive(timers.activeTimers[0].id).timeText || timers.activeTimers[0].timeText)
                                      : qsTr("No active timers")
                                color: theme.muted
                                font.pixelSize: Style.fs(11)
                            }
                        }
                    }

                    // 4. Reminders KPI
                    Rectangle {
                        width: Math.max(Style.dp(136), (dashScroll.availableWidth - Style.padSM() * 4) / 5)
                        implicitHeight: kpiRemCol.implicitHeight + Style.padMD() * 2
                        color: theme.cardBackground
                        radius: Math.min(8, theme.radius)
                        border.color: kpiRemMouse.containsMouse ? theme.accent : theme.border
                        border.width: 1

                        MouseArea {
                            id: kpiRemMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.openTab(4)
                        }

                        ColumnLayout {
                            id: kpiRemCol
                            anchors.fill: parent
                            anchors.margins: Style.padMD()
                            spacing: Style.padXS()
                            Text { text: qsTr("Reminders"); color: theme.muted; font.pixelSize: Style.fs(11); font.bold: true }
                            Text {
                                text: reminders.activeReminders.length
                                color: reminders.activeReminders.length > 0 ? theme.accent : theme.foreground
                                font.pixelSize: Style.fs(20)
                                font.bold: true
                            }
                            Text {
                                text: (reminders.tick >= 0 && reminders.activeReminders.length > 0)
                                      ? qsTr("Next in %1").arg(reminders.reminderLive(reminders.activeReminders[0].id).remainingText || reminders.activeReminders[0].remainingText)
                                      : qsTr("None scheduled")
                                color: theme.muted
                                font.pixelSize: Style.fs(11)
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }
                        }
                    }

                    // 5. Notes KPI
                    Rectangle {
                        width: Math.max(Style.dp(136), (dashScroll.availableWidth - Style.padSM() * 4) / 5)
                        implicitHeight: kpiNotesCol.implicitHeight + Style.padMD() * 2
                        color: theme.cardBackground
                        radius: Math.min(8, theme.radius)
                        border.color: kpiNotesMouse.containsMouse ? theme.accent : theme.border
                        border.width: 1

                        MouseArea {
                            id: kpiNotesMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.openTab(0)
                        }

                        ColumnLayout {
                            id: kpiNotesCol
                            anchors.fill: parent
                            anchors.margins: Style.padMD()
                            spacing: Style.padXS()
                            Text { text: qsTr("Notes"); color: theme.muted; font.pixelSize: Style.fs(11); font.bold: true }
                            Text {
                                text: notesModel.notes.length
                                color: theme.foreground
                                font.pixelSize: Style.fs(20)
                                font.bold: true
                            }
                            Text {
                                text: qsTr("%1 quick notes").arg(notesModel.quickNotes.length)
                                color: theme.muted
                                font.pixelSize: Style.fs(11)
                            }
                        }
                    }
                }

                // 2-Column Main Dashboard Grid
                GridLayout {
                    Layout.fillWidth: true
                    columns: dashScroll.availableWidth >= Style.dp(740) ? 2 : 1
                    columnSpacing: Style.padBase()
                    rowSpacing: Style.padBase()

                    // Left Column: Routine + Tasks
                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignTop
                        spacing: Style.padBase()

                        // Today's Routine Card
                        Rectangle {
                            Layout.fillWidth: true
                            implicitHeight: routineCardCol.implicitHeight + Style.padBase() * 2
                            color: theme.cardBackground
                            radius: Math.min(8, theme.radius)
                            border.color: theme.border
                            border.width: 1

                            ColumnLayout {
                                id: routineCardCol
                                anchors.fill: parent
                                anchors.margins: Style.padBase()
                                spacing: Style.padSM()

                                RowLayout {
                                    Layout.fillWidth: true
                                    Text {
                                        text: qsTr("Today's Routine (%1 left)").arg(routine.todoCount)
                                        color: theme.foreground
                                        font.pixelSize: Style.fs(15)
                                        font.bold: true
                                        Layout.fillWidth: true
                                    }
                                    FlatButton {
                                        text: qsTr("Open Routine →")
                                        implicitHeight: Style.dp(28)
                                        onClicked: root.openTab(1)
                                    }
                                }

                                Repeater {
                                    model: routine.todoTasks.slice(0, 5)
                                    delegate: Rectangle {
                                        Layout.fillWidth: true
                                        implicitHeight: rRow.implicitHeight + Style.padXS() * 2
                                        radius: Math.min(4, theme.radius)
                                        color: theme.darkerBackground
                                        border.color: (modelData.kind || "") === "task" ? theme.yellow : theme.border
                                        border.width: 1

                                        RowLayout {
                                            id: rRow
                                            anchors.fill: parent
                                            anchors.leftMargin: Style.padSM()
                                            anchors.rightMargin: Style.padXS()
                                            anchors.topMargin: Style.padXS()
                                            anchors.bottomMargin: Style.padXS()
                                            spacing: Style.padXS()

                                            Text {
                                                Layout.fillWidth: true
                                                text: modelData
                                                color: theme.foreground
                                                font.pixelSize: Style.fs(13)
                                                elide: Text.ElideRight
                                            }
                                            FlatButton {
                                                text: qsTr("Done")
                                                implicitHeight: Style.dp(26)
                                                onClicked: routine.completeTask(index)
                                            }
                                            FlatButton {
                                                text: qsTr("Skip")
                                                implicitHeight: Style.dp(26)
                                                onClicked: routine.skipTask(index)
                                            }
                                        }
                                    }
                                }

                                Text {
                                    visible: routine.todoCount === 0
                                    text: routine.totalCount === 0
                                          ? qsTr("No routine tasks scheduled for today.")
                                          : qsTr("All routine tasks for today are complete!")
                                    color: theme.muted
                                    font.pixelSize: Style.fs(13)
                                    wrapMode: Text.WordWrap
                                    Layout.fillWidth: true
                                }
                            }
                        }

                        // Priority & Due Tasks Card
                        Rectangle {
                            Layout.fillWidth: true
                            implicitHeight: tasksCardCol.implicitHeight + Style.padBase() * 2
                            color: theme.cardBackground
                            radius: Math.min(8, theme.radius)
                            border.color: theme.border
                            border.width: 1

                            ColumnLayout {
                                id: tasksCardCol
                                anchors.fill: parent
                                anchors.margins: Style.padBase()
                                spacing: Style.padSM()

                                RowLayout {
                                    Layout.fillWidth: true
                                    Text {
                                        text: qsTr("Tasks (%1 pending)").arg(tasksModel.pendingCount)
                                        color: theme.foreground
                                        font.pixelSize: Style.fs(15)
                                        font.bold: true
                                        Layout.fillWidth: true
                                    }
                                    FlatButton {
                                        text: qsTr("Open Tasks →")
                                        implicitHeight: Style.dp(28)
                                        onClicked: root.openTab(2)
                                    }
                                }

                                Repeater {
                                    model: tasksModel.tasks.slice(0, 5)
                                    delegate: Rectangle {
                                        Layout.fillWidth: true
                                        implicitHeight: tRow.implicitHeight + Style.padXS() * 2
                                        radius: Math.min(4, theme.radius)
                                        color: theme.darkerBackground
                                        border.color: modelData.overdue ? theme.red
                                                    : modelData.dueToday ? theme.yellow
                                                    : theme.border
                                        border.width: 1

                                        RowLayout {
                                            id: tRow
                                            anchors.fill: parent
                                            anchors.leftMargin: Style.padSM()
                                            anchors.rightMargin: Style.padSM()
                                            anchors.topMargin: Style.padXS()
                                            anchors.bottomMargin: Style.padXS()
                                            spacing: Style.padSM()

                                            ChoiceButton {
                                                text: modelData.done ? "✔" : " "
                                                Accessible.name: modelData.done ? qsTr("Mark incomplete: %1").arg(modelData.raw) : qsTr("Mark complete: %1").arg(modelData.raw)
                                                active: modelData.done
                                                implicitWidth: Style.dp(30)
                                                implicitHeight: Style.dp(26)
                                                onClicked: tasksModel.toggleDone(modelData.n)
                                            }
                                            Chip {
                                                visible: modelData.priority !== ""
                                                text: "(" + modelData.priority + ")"
                                                badgeColor: root.priorityColor(modelData.priority)
                                            }
                                            Text {
                                                Layout.fillWidth: true
                                                text: modelData.raw
                                                color: modelData.done ? theme.muted
                                                     : modelData.overdue ? theme.red
                                                     : theme.foreground
                                                font.strikeout: modelData.done
                                                font.pixelSize: Style.fs(13)
                                                elide: Text.ElideRight
                                            }
                                            Chip {
                                                visible: modelData.due !== ""
                                                text: modelData.due
                                                badgeColor: modelData.overdue ? theme.red
                                                          : modelData.dueToday ? theme.yellow
                                                          : "transparent"
                                            }
                                        }
                                    }
                                }

                                Text {
                                    visible: tasksModel.tasks.length === 0
                                    text: qsTr("No matching tasks.")
                                    color: theme.muted
                                    font.pixelSize: Style.fs(13)
                                }
                            }
                        }
                    }

                    // Right Column: Timers + Reminders + Quick Notes
                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignTop
                        spacing: Style.padBase()

                        // Timers & Quick Start Card
                        Rectangle {
                            Layout.fillWidth: true
                            implicitHeight: timersCardCol.implicitHeight + Style.padBase() * 2
                            color: theme.cardBackground
                            radius: Math.min(8, theme.radius)
                            border.color: theme.border
                            border.width: 1

                            ColumnLayout {
                                id: timersCardCol
                                anchors.fill: parent
                                anchors.margins: Style.padBase()
                                spacing: Style.padSM()

                                RowLayout {
                                    Layout.fillWidth: true
                                    Text {
                                        text: qsTr("Timers & Focus")
                                        color: theme.foreground
                                        font.pixelSize: Style.fs(15)
                                        font.bold: true
                                        Layout.fillWidth: true
                                    }
                                    FlatButton {
                                        text: qsTr("Open Timers →")
                                        implicitHeight: Style.dp(28)
                                        onClicked: root.openTab(3)
                                    }
                                }

                                Flow {
                                    Layout.fillWidth: true
                                    spacing: Style.padXS()
                                    AccentButton {
                                        text: qsTr("Pomodoro 25/5")
                                        implicitHeight: Style.dp(30)
                                        onClicked: timers.startPomodoro("25m", "5m")
                                    }
                                    FlatButton {
                                        text: qsTr("10m Timer")
                                        implicitHeight: Style.dp(30)
                                        onClicked: timers.startCountdown("10m", qsTr("Quick 10m"))
                                    }
                                    FlatButton {
                                        text: qsTr("Stopwatch")
                                        implicitHeight: Style.dp(30)
                                        onClicked: timers.startStopwatch()
                                    }
                                }

                                Repeater {
                                    model: timers.activeTimers.slice(0, 3)
                                    delegate: Rectangle {
                                        Layout.fillWidth: true
                                        implicitHeight: tmRow.implicitHeight + Style.padXS() * 2
                                        radius: Math.min(4, theme.radius)
                                        color: theme.darkerBackground
                                        border.color: modelData.urgent ? theme.red : theme.border
                                        border.width: 1

                                        RowLayout {
                                            id: tmRow
                                            anchors.fill: parent
                                            anchors.leftMargin: Style.padSM()
                                            anchors.rightMargin: Style.padSM()
                                            anchors.topMargin: Style.padXS()
                                            anchors.bottomMargin: Style.padXS()
                                            spacing: Style.padSM()

                                            Text {
                                                Layout.fillWidth: true
                                                text: modelData.label
                                                color: theme.foreground
                                                font.pixelSize: Style.fs(13)
                                                elide: Text.ElideRight
                                            }
                                            Text {
                                                text: modelData.timeText
                                                color: modelData.urgent ? theme.red : theme.accent
                                                font.pixelSize: Style.fs(14)
                                                font.bold: true
                                            }
                                            FlatButton {
                                                text: modelData.paused ? qsTr("Resume") : qsTr("Pause")
                                                implicitHeight: Style.dp(26)
                                                onClicked: timers.togglePause(modelData.id)
                                            }
                                        }
                                    }
                                }
                            }
                        }

                        // Active Reminders Card
                        Rectangle {
                            id: overviewRemCard
                            Layout.fillWidth: true
                            implicitHeight: remCardCol.implicitHeight + Style.padBase() * 2
                            color: theme.cardBackground
                            radius: Math.min(8, theme.radius)
                            border.color: reminders.missedCount > 0 ? theme.red : theme.border
                            border.width: 1

                            ColumnLayout {
                                id: remCardCol
                                anchors.fill: parent
                                anchors.margins: Style.padBase()
                                spacing: Style.padSM()

                                RowLayout {
                                    Layout.fillWidth: true
                                    Text {
                                        text: reminders.missedCount > 0
                                              ? qsTr("Reminders (%1 · %2 missed)").arg(reminders.activeReminders.length).arg(reminders.missedCount)
                                              : qsTr("Reminders (%1)").arg(reminders.activeReminders.length)
                                        color: reminders.missedCount > 0 ? theme.red : theme.foreground
                                        font.pixelSize: Style.fs(15)
                                        font.bold: true
                                        Layout.fillWidth: true
                                    }
                                    FlatButton {
                                        text: qsTr("Open Reminders →")
                                        implicitHeight: Style.dp(28)
                                        onClicked: root.openTab(4)
                                    }
                                }

                                Repeater {
                                    model: reminders.activeReminders.slice(0, 3)
                                    delegate: Rectangle {
                                        Layout.fillWidth: true
                                        implicitHeight: rmRow.implicitHeight + Style.padXS() * 2
                                        radius: Math.min(4, theme.radius)
                                        color: theme.darkerBackground
                                        border.color: (modelData.kind || "") === "task" ? theme.yellow : theme.border
                                        border.width: 1

                                        RowLayout {
                                            id: rmRow
                                            anchors.fill: parent
                                            anchors.leftMargin: Style.padSM()
                                            anchors.rightMargin: Style.padSM()
                                            anchors.topMargin: Style.padXS()
                                            anchors.bottomMargin: Style.padXS()
                                            spacing: Style.padSM()

                                            Text {
                                                text: (reminders.tick >= 0) ? (reminders.reminderLive(modelData.id).remainingText || modelData.remainingText) : modelData.remainingText
                                                color: theme.accent
                                                font.pixelSize: Style.fs(12)
                                                font.bold: true
                                            }
                                            Chip {
                                                text: qsTr("Task")
                                                badgeColor: theme.yellow
                                                visible: (modelData.kind || "") === "task"
                                            }
                                            Chip {
                                                text: modelData.fireAtText || ""
                                                visible: (modelData.fireAtText || "") !== ""
                                            }
                                            Text {
                                                Layout.fillWidth: true
                                                text: modelData.message
                                                color: theme.foreground
                                                font.pixelSize: Style.fs(13)
                                                elide: Text.ElideRight
                                            }
                                            FlatButton {
                                                text: qsTr("+10m")
                                                implicitHeight: Style.dp(24)
                                                onClicked: reminders.extendReminder(modelData.id, 10)
                                            }
                                            FlatButton {
                                                text: qsTr("Cancel")
                                                danger: true
                                                implicitHeight: Style.dp(24)
                                                onClicked: reminders.cancelReminder(modelData.id)
                                            }
                                        }
                                    }
                                }

                                Text {
                                    visible: reminders.activeReminders.length === 0
                                    text: qsTr("No active reminders running.")
                                    color: theme.muted
                                    font.pixelSize: Style.fs(13)
                                }
                            }
                        }

                        // Recent Quick Notes Card
                        Rectangle {
                            Layout.fillWidth: true
                            implicitHeight: qnCardCol.implicitHeight + Style.padBase() * 2
                            color: theme.cardBackground
                            radius: Math.min(8, theme.radius)
                            border.color: theme.border
                            border.width: 1

                            ColumnLayout {
                                id: qnCardCol
                                anchors.fill: parent
                                anchors.margins: Style.padBase()
                                spacing: Style.padSM()

                                RowLayout {
                                    Layout.fillWidth: true
                                    Text {
                                        text: qsTr("Recent Quick Notes")
                                        color: theme.foreground
                                        font.pixelSize: Style.fs(15)
                                        font.bold: true
                                        Layout.fillWidth: true
                                    }
                                    FlatButton {
                                        text: qsTr("Open Notes →")
                                        implicitHeight: Style.dp(28)
                                        onClicked: root.openTab(0)
                                    }
                                }

                                Repeater {
                                    model: notesModel.quickNotes.slice(0, 3)
                                    delegate: Rectangle {
                                        Layout.fillWidth: true
                                        implicitHeight: qnItemRow.implicitHeight + Style.padXS() * 2
                                        radius: Math.min(4, theme.radius)
                                        color: theme.darkerBackground
                                        border.color: (modelData.kind || "") === "task" ? theme.yellow : theme.border
                                        border.width: 1

                                        RowLayout {
                                            id: qnItemRow
                                            anchors.fill: parent
                                            anchors.leftMargin: Style.padSM()
                                            anchors.rightMargin: Style.padSM()
                                            anchors.topMargin: Style.padXS()
                                            anchors.bottomMargin: Style.padXS()
                                            spacing: Style.padSM()

                                            Text {
                                                visible: modelData.timestamp !== ""
                                                text: modelData.timestamp
                                                color: theme.muted
                                                font.pixelSize: Style.fs(11)
                                            }
                                            Text {
                                                Layout.fillWidth: true
                                                text: modelData.text
                                                color: theme.foreground
                                                font.pixelSize: Style.fs(13)
                                                elide: Text.ElideRight
                                            }
                                        }
                                    }
                                }

                                Text {
                                    visible: notesModel.quickNotes.length === 0
                                    text: qsTr("No quick notes captured yet.")
                                    color: theme.muted
                                    font.pixelSize: Style.fs(13)
                                }
                            }
                        }
                    }
                }
            }
        }

        // Bottom Bar with "Always show" checkbox in the right bottom corner
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: footerRow.implicitHeight + Style.padSM() * 2
            color: theme.cardBackground
            border.color: theme.border
            border.width: 1
            radius: Math.min(8, theme.radius)

            RowLayout {
                id: footerRow
                anchors.fill: parent
                anchors.leftMargin: Style.padMD()
                anchors.rightMargin: Style.padMD()
                anchors.topMargin: Style.padSM()
                anchors.bottomMargin: Style.padSM()
                spacing: Style.padMD()

                Text {
                    Layout.fillWidth: true
                    text: qsTr("Press '1–6' to jump to a tab, or '0' anytime to reopen Overview.")
                    color: theme.muted
                    font.pixelSize: Style.fs(12)
                    elide: Text.ElideRight
                }

                // "Always show" checkbox in the bottom-right corner
                RowLayout {
                    spacing: Style.padXS()

                    Rectangle {
                        width: Style.dp(20)
                        height: Style.dp(20)
                        radius: Math.min(4, theme.radius)
                        color: settings && settings.showOverviewOnStartup ? theme.accent : "transparent"
                        border.width: alwaysShowFocus.activeFocus ? 2 : 1
                        border.color: alwaysShowFocus.activeFocus ? theme.foreground
                                    : (settings && settings.showOverviewOnStartup ? theme.accent : theme.border)

                        Text {
                            anchors.centerIn: parent
                            visible: settings && settings.showOverviewOnStartup
                            text: "✔"
                            color: theme.accentForeground
                            font.pixelSize: Style.fs(12)
                            font.bold: true
                        }

                        MouseArea {
                            id: alwaysShowFocus
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            activeFocusOnTab: true
                            onClicked: {
                                if (settings)
                                    settings.showOverviewOnStartup = !settings.showOverviewOnStartup;
                            }
                            Keys.onSpacePressed: clicked(null)
                            Keys.onReturnPressed: clicked(null)
                        }
                    }

                    Text {
                        text: qsTr("Always show")
                        color: theme.foreground
                        font.pixelSize: Style.fs(13)

                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                if (settings)
                                    settings.showOverviewOnStartup = !settings.showOverviewOnStartup;
                            }
                        }
                    }
                }

                AccentButton {
                    text: qsTr("Open Workspace →")
                    onClicked: root.dismissOverview()
                }
            }
        }
    }

    Popup {
        id: quickReminderPopup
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
                text: qsTr("Quick Reminder")
                color: theme.foreground
                font.pixelSize: Style.fs(16)
                font.bold: true
            }

            Flow {
                Layout.fillWidth: true
                spacing: Style.padXS()
                Repeater {
                    model: ["15m", "30m", "1h", "tomorrow 09:00", "daily 09:00"]
                    delegate: Chip {
                        text: modelData
                        active: quickRemTimeField.text.trim() === modelData
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: quickRemTimeField.text = modelData
                        }
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Style.padXS()
                Field {
                    id: quickRemTimeField
                    Layout.fillWidth: true
                    placeholderText: qsTr("When? (15m, 14:30, tomorrow 9am)")
                    onAccepted: quickRemMsgField.forceActiveFocus()
                }
                FlatButton {
                    text: qsTr("Date")
                    implicitHeight: Style.dp(38)
                    onClicked: {
                        var m = quickRemTimeField.text.match(/(\d{4}-\d{2}-\d{2})/);
                        quickRemDatePicker.openWithText(m ? m[1] : "");
                    }
                    DatePickerPopup {
                        id: quickRemDatePicker
                        y: parent.height + Style.dp(4)
                        x: parent.width - width
                        onDatePicked: function(iso) {
                            quickRemTimeField.text = root.combineDateTime(quickRemTimeField.text, iso, undefined);
                        }
                    }
                }
                FlatButton {
                    text: qsTr("Time")
                    implicitHeight: Style.dp(38)
                    onClicked: quickRemTimePicker.openWithText(quickRemTimeField.text)
                    TimePickerPopup {
                        id: quickRemTimePicker
                        y: parent.height + Style.dp(4)
                        x: parent.width - width
                        onTimePicked: function(t) {
                            quickRemTimeField.text = root.combineDateTime(quickRemTimeField.text, undefined, t);
                        }
                    }
                }
            }

            Field {
                id: quickRemMsgField
                Layout.fillWidth: true
                placeholderText: qsTr("Remind me to...")
                onAccepted: saveQuickRemBtn.clicked()
            }

            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                FlatButton {
                    text: qsTr("Cancel")
                    onClicked: quickReminderPopup.close()
                }
                AccentButton {
                    id: saveQuickRemBtn
                    text: qsTr("Set Reminder")
                    onClicked: {
                        if (reminders.addReminder(quickRemTimeField.text, quickRemMsgField.text))
                            quickReminderPopup.close();
                    }
                }
            }
        }
    }
}
