import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Style.js" as Style

Item {
    id: root

    property bool activeTab: false
    property string subMode: "tasks" // "tasks" or "checklists"
    property int pendingLineNumber: -1
    property string pendingDeleteRaw: ""

    readonly property bool modalOpen: editTaskDialog.visible || confirmDeleteTaskDlg.visible
                                      || checklistsView.modalOpen

    function openQuickAdd() {
        subMode = "tasks";
        quickTaskField.forceActiveFocus();
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: Style.padBase()

        // Top Mode Bar & Task Counters
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: topBarFlow.implicitHeight + Style.padMD() * 2
            color: theme.cardBackground
            radius: Math.min(8, theme.radius)
            border.color: theme.border
            border.width: 1

            Flow {
                id: topBarFlow
                anchors.fill: parent
                anchors.margins: Style.padMD()
                spacing: Style.padSM()

                ChoiceButton {
                    text: qsTr("Tasks (%1)").arg(tasksModel.pendingCount)
                    active: root.subMode === "tasks"
                    onClicked: root.subMode = "tasks"
                }

                ChoiceButton {
                    text: qsTr("Checklists (%1)").arg(tasksModel.activeChecklists.length)
                    active: root.subMode === "checklists"
                    onClicked: root.subMode = "checklists"
                }

                Chip { text: qsTr("Today: %1").arg(tasksModel.todayCount); active: tasksModel.todayCount > 0 }
                Chip { text: qsTr("Overdue: %1").arg(tasksModel.overdueCount); active: false }

                FlatButton {
                    text: tasksModel.todayCronEnabled ? qsTr("Cron Today: ON") : qsTr("Cron Today: OFF")
                    active: tasksModel.todayCronEnabled
                    onClicked: tasksModel.toggleTasksCron("today")
                }

                FlatButton {
                    text: tasksModel.overdueCronEnabled ? qsTr("Cron Overdue: ON") : qsTr("Cron Overdue: OFF")
                    active: tasksModel.overdueCronEnabled
                    onClicked: tasksModel.toggleTasksCron("overdue")
                }

                FlatButton {
                    text: qsTr("Notify Due")
                    onClicked: {
                        tasksModel.notifyReminders("overdue", false);
                        tasksModel.notifyReminders("today", false);
                    }
                }
            }
        }

        // Tasks Pane
        ColumnLayout {
            visible: root.subMode === "tasks"
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: Style.padBase()

            // Quick Add Card
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: addRow.implicitHeight + Style.padMD() * 2
                color: theme.cardBackground
                radius: Math.min(8, theme.radius)
                border.color: theme.border
                border.width: 1

                Flow {
                    id: addRow
                    anchors.fill: parent
                    anchors.margins: Style.padMD()
                    spacing: Style.padSM()

                    ThemedComboBox {
                        id: quickPrioCombo
                        width: Style.dp(82)
                        accentWhenSelected: true
                        textRole: "label"
                        valueRole: "value"
                        model: [
                            { value: "", label: qsTr("Prio") },
                            { value: "A", label: "(A)" },
                            { value: "B", label: "(B)" },
                            { value: "C", label: "(C)" },
                            { value: "D", label: "(D)" },
                            { value: "E", label: "(E)" },
                            { value: "F", label: "(F)" }
                        ]
                    }
                    Field {
                        id: quickTaskField
                        width: Math.max(Style.dp(220), addRow.width - Style.dp(82 + 168 + 290))
                        placeholderText: qsTr("Add task (+project @context due:tomorrow rec:1w)...")
                        onAccepted: addTaskBtn.clicked()
                    }
                    Field {
                        id: quickDueField
                        width: Style.dp(168)
                        rightPadding: duePickerBtn.width + Style.dp(6)
                        placeholderText: qsTr("Due (today, +3d)")
                        onAccepted: addTaskBtn.clicked()

                        FlatButton {
                            id: duePickerBtn
                            anchors.right: parent.right
                            anchors.rightMargin: Style.dp(4)
                            anchors.verticalCenter: parent.verticalCenter
                            text: "▾"
                            Accessible.name: qsTr("Pick due date")
                            implicitWidth: Style.dp(28)
                            implicitHeight: Style.dp(28)
                            onClicked: duePicker.openWithText(quickDueField.text)

                            DatePickerPopup {
                                id: duePicker
                                y: duePickerBtn.height + Style.dp(6)
                                x: duePickerBtn.width - width
                                onDatePicked: function(iso) {
                                    quickDueField.text = iso;
                                }
                            }
                        }
                    }
                    AccentButton {
                        id: addTaskBtn
                        text: qsTr("Add Task")
                        onClicked: {
                            if (tasksModel.addTask(quickTaskField.text, quickPrioCombo.currentValue, quickDueField.text)) {
                                quickTaskField.text = "";
                                quickPrioCombo.currentIndex = 0;
                                quickDueField.text = "";
                            }
                        }
                    }
                    FlatButton {
                        text: qsTr("Archive Done (%1)").arg(tasksModel.completedCount)
                        enabled: tasksModel.completedCount > 0
                        onClicked: tasksModel.archiveCompleted()
                    }
                }
            }

            // Filters & Search
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: filterCol.implicitHeight + Style.padMD() * 2
                color: theme.cardBackground
                radius: Math.min(8, theme.radius)
                border.color: theme.border
                border.width: 1

                ColumnLayout {
                    id: filterCol
                    anchors.fill: parent
                    anchors.margins: Style.padMD()
                    spacing: Style.padSM()

                    Flow {
                        id: filterFlow
                        Layout.fillWidth: true
                        spacing: Style.padSM()

                        Repeater {
                            model: [
                                { id: "pending", label: qsTr("Pending") },
                                { id: "today", label: qsTr("Due Today") },
                                { id: "overdue", label: qsTr("Overdue") },
                                { id: "completed", label: qsTr("Completed") },
                                { id: "all", label: qsTr("All") }
                            ]
                            delegate: ChoiceButton {
                                text: modelData.label
                                active: tasksModel.filterMode === modelData.id
                                onClicked: tasksModel.filterMode = modelData.id
                            }
                        }

                        Field {
                            width: Math.max(Style.dp(220), filterFlow.width * 0.30)
                            placeholderText: qsTr("Search tasks, +projects, @contexts...")
                            text: tasksModel.searchQuery
                            onTextChanged: tasksModel.searchQuery = text
                        }
                    }

                    Flow {
                        visible: tasksModel.projects.length > 0 || tasksModel.contexts.length > 0
                        Layout.fillWidth: true
                        spacing: Style.padXS()

                        Repeater {
                            model: tasksModel.projects
                            delegate: MouseArea {
                                implicitWidth: projChip.implicitWidth
                                implicitHeight: projChip.implicitHeight
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    tasksModel.projectFilter =
                                        (tasksModel.projectFilter === modelData) ? "" : modelData;
                                }
                                Chip {
                                    id: projChip
                                    text: "+" + modelData
                                    active: tasksModel.projectFilter === modelData
                                }
                            }
                        }

                        Repeater {
                            model: tasksModel.contexts
                            delegate: MouseArea {
                                implicitWidth: ctxChip.implicitWidth
                                implicitHeight: ctxChip.implicitHeight
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    tasksModel.contextFilter =
                                        (tasksModel.contextFilter === modelData) ? "" : modelData;
                                }
                                Chip {
                                    id: ctxChip
                                    text: "@" + modelData
                                    active: tasksModel.contextFilter === modelData
                                }
                            }
                        }
                    }
                }
            }

            // Task List
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: theme.cardBackground
                radius: Math.min(8, theme.radius)
                border.color: theme.border
                border.width: 1

                ListView {
                    anchors.fill: parent
                    anchors.margins: Style.padMD()
                    clip: true
                    spacing: Style.padXS()
                    model: tasksModel.tasks

                    delegate: Rectangle {
                        width: ListView.view.width
                        height: Style.dp(46)
                        radius: Math.min(4, theme.radius)
                        color: theme.darkerBackground
                        border.color: modelData.overdue ? theme.red
                                    : modelData.dueToday ? theme.yellow
                                    : theme.border
                        border.width: 1

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: Style.padSM()
                            anchors.rightMargin: Style.padSM()
                            spacing: Style.padSM()

                            ChoiceButton {
                                text: modelData.done ? "✔" : " "
                                Accessible.name: modelData.done ? qsTr("Mark incomplete: %1").arg(modelData.text) : qsTr("Mark complete: %1").arg(modelData.text)
                                active: modelData.done
                                implicitWidth: Style.dp(34)
                                implicitHeight: Style.dp(28)
                                onClicked: tasksModel.toggleDone(modelData.n)
                            }

                            Chip {
                                visible: modelData.priority !== ""
                                text: "(" + modelData.priority + ")"
                                active: modelData.priority === "A"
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
                                active: modelData.dueToday
                            }

                            FlatButton {
                                visible: !modelData.done
                                text: qsTr("Prio")
                                implicitHeight: Style.dp(26)
                                onClicked: {
                                    var next = modelData.priority === "" ? "A"
                                             : modelData.priority === "A" ? "B"
                                             : modelData.priority === "B" ? "C" : "";
                                    tasksModel.setPriority(modelData.n, next);
                                }
                            }

                            FlatButton {
                                text: qsTr("Edit")
                                implicitHeight: Style.dp(26)
                                onClicked: {
                                    root.pendingLineNumber = modelData.n;
                                    editTaskField.text = modelData.raw;
                                    editTaskDialog.open();
                                }
                            }

                            FlatButton {
                                text: "×"
                                danger: true
                                Accessible.name: qsTr("Delete task")
                                implicitWidth: Style.dp(28)
                                implicitHeight: Style.dp(26)
                                onClicked: {
                                    root.pendingLineNumber = modelData.n;
                                    root.pendingDeleteRaw = modelData.raw;
                                    confirmDeleteTaskDlg.ask(
                                        qsTr("Delete Task"),
                                        qsTr("Delete '%1'?").arg(modelData.raw),
                                        qsTr("Delete"),
                                        true
                                    );
                                }
                            }
                        }
                    }

                    Text {
                        anchors.centerIn: parent
                        visible: tasksModel.tasks.length === 0
                        text: qsTr("No matching tasks.")
                        color: theme.muted
                        font.pixelSize: Style.fs(14)
                    }
                }
            }
        }

        // Checklists Pane
        ChecklistsView {
            id: checklistsView
            visible: root.subMode === "checklists"
            Layout.fillWidth: true
            Layout.fillHeight: true
        }
    }

    Dialog {
        id: editTaskDialog
        modal: true
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(Style.dp(560), root.width - Style.dp(48))
        padding: Style.padXL()
        closePolicy: Popup.CloseOnEscape
        background: Rectangle {
            color: theme.panel
            radius: Math.min(8, theme.radius)
            border.color: theme.border
            border.width: 1
        }
        onOpened: Qt.callLater(function() {
            editTaskField.forceActiveFocus();
            editTaskField.selectAll();
        })

        contentItem: ColumnLayout {
            LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
            LayoutMirroring.childrenInherit: true
            spacing: Style.padMD()
            Text { text: qsTr("Edit Task"); color: theme.foreground; font.pixelSize: Style.fs(18); font.bold: true }
            Field {
                id: editTaskField
                Layout.fillWidth: true
                onAccepted: saveEditTaskBtn.clicked()
            }
            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                FlatButton { text: qsTr("Cancel"); onClicked: editTaskDialog.close() }
                AccentButton {
                    id: saveEditTaskBtn
                    text: qsTr("Save")
                    onClicked: {
                        if (tasksModel.replaceTask(root.pendingLineNumber, editTaskField.text))
                            editTaskDialog.close();
                    }
                }
            }
        }
    }

    ConfirmDialog {
        id: confirmDeleteTaskDlg
        onConfirmed: tasksModel.deleteTask(root.pendingLineNumber)
    }
}
