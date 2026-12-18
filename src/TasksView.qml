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
    property string quickDueDate: ""
    property string quickReminderExpr: ""
    property string taskRemDue: ""

    readonly property bool modalOpen: editTaskDialog.visible || confirmDeleteTaskDlg.visible
                                      || taskReminderPopup.visible || addRemindPopup.visible
                                      || checklistsView.modalOpen

    function duePresetExpr(dueIso) {
        if (!dueIso || !/^\d{4}-\d{2}-\d{2}$/.test(dueIso))
            return "";
        var now = new Date();
        var y = now.getFullYear();
        var m = ("0" + (now.getMonth() + 1)).slice(-2);
        var d = ("0" + now.getDate()).slice(-2);
        var todayIso = y + "-" + m + "-" + d;
        if (dueIso > todayIso)
            return dueIso + " 09:00";
        if (dueIso === todayIso) {
            if (now.getHours() < 9)
                return dueIso + " 09:00";
            if (now.getHours() < 23)
                return dueIso + " " + ("0" + (now.getHours() + 1)).slice(-2) + ":00";
        }
        return "";
    }

    function defaultReminderForDue(dueIso) {
        var preset = duePresetExpr(dueIso);
        return preset !== "" ? preset : "1h";
    }

    function priorityColor(prio) {
        if (prio === "A") return theme.red;
        if (prio === "B") return theme.yellow;
        if (prio === "C") return theme.accent;
        if (prio === "D") return theme.green;
        if (prio !== "") return theme.muted;
        return "transparent";
    }

    function combineDateTime(existingExpr, fallbackDate, pickedDate, pickedTime) {
        var cur = (existingExpr || "").trim();
        var dateMatch = cur.match(/^(\d{4}-\d{2}-\d{2}|today|tomorrow)\b/i);
        var timeMatch = cur.match(/(\d{1,2}:\d{2}(?:\s*[ap]m)?)/i);
        var d = pickedDate !== undefined ? pickedDate : (dateMatch ? dateMatch[1] : (fallbackDate || ""));
        var t = pickedTime !== undefined ? pickedTime : (timeMatch ? timeMatch[1] : "09:00");
        if (t === "")
            return d;
        return d !== "" ? (d + " " + t) : t;
    }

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

                ChoiceButton {
                    text: tasksModel.todayCronEnabled ? qsTr("Daily Due Alert: ON") : qsTr("Daily Due Alert: OFF")
                    active: tasksModel.todayCronEnabled
                    onClicked: tasksModel.toggleTasksCron("today")
                }

                ChoiceButton {
                    text: tasksModel.overdueCronEnabled ? qsTr("Overdue Alert: ON") : qsTr("Overdue Alert: OFF")
                    active: tasksModel.overdueCronEnabled
                    onClicked: tasksModel.toggleTasksCron("overdue")
                }

                FlatButton {
                    text: qsTr("Notify Due")
                    implicitHeight: Style.dp(34)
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
                        width: Math.max(Style.dp(200), addRow.width - Style.dp(82 + addDueContainer.width + addRemindContainer.width + 300))
                        placeholderText: qsTr("Add task (+project @context due:tomorrow rec:1w)...")
                        onAccepted: addTaskBtn.clicked()
                    }
                    Item {
                        id: addDueContainer
                        implicitWidth: root.quickDueDate !== "" ? addDueChip.implicitWidth : addDueBtn.implicitWidth
                        implicitHeight: Style.dp(38)

                        Chip {
                            id: addDueChip
                            visible: root.quickDueDate !== ""
                            anchors.verticalCenter: parent.verticalCenter
                            text: root.quickDueDate
                            focused: addDueChipMouse.activeFocus
                            badgeColor: theme.accent

                            MouseArea {
                                id: addDueChipMouse
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                activeFocusOnTab: true
                                onClicked: duePicker.openWithText(root.quickDueDate)
                                Keys.onReturnPressed: duePicker.openWithText(root.quickDueDate)
                                Keys.onSpacePressed: duePicker.openWithText(root.quickDueDate)
                            }
                        }

                        FlatButton {
                            id: addDueBtn
                            visible: root.quickDueDate === ""
                            text: qsTr("Due")
                            Accessible.name: qsTr("Pick due date")
                            implicitHeight: Style.dp(38)
                            onClicked: duePicker.openWithText("")
                        }

                        DatePickerPopup {
                            id: duePicker
                            y: parent.height + Style.dp(4)
                            x: parent.width - width
                            onDatePicked: function(iso) {
                                root.quickDueDate = iso;
                            }
                        }
                    }
                    Item {
                        id: addRemindContainer
                        implicitWidth: root.quickReminderExpr !== "" ? addRemChip.implicitWidth : addRemBtn.implicitWidth
                        implicitHeight: Style.dp(38)

                        Chip {
                            id: addRemChip
                            visible: root.quickReminderExpr !== ""
                            anchors.verticalCenter: parent.verticalCenter
                            text: qsTr("Remind: %1").arg(root.quickReminderExpr)
                            focused: addRemChipMouse.activeFocus
                            badgeColor: theme.accent

                            MouseArea {
                                id: addRemChipMouse
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                activeFocusOnTab: true
                                onClicked: {
                                    addRemField.text = root.quickReminderExpr;
                                    addRemindPopup.open();
                                    addRemField.forceActiveFocus();
                                }
                                Keys.onReturnPressed: onClicked(null)
                                Keys.onSpacePressed: onClicked(null)
                            }
                        }

                        FlatButton {
                            id: addRemBtn
                            visible: root.quickReminderExpr === ""
                            text: qsTr("Remind")
                            Accessible.name: qsTr("Set optional task reminder")
                            implicitHeight: Style.dp(38)
                            onClicked: {
                                addRemField.text = root.defaultReminderForDue(root.quickDueDate);
                                addRemindPopup.open();
                                addRemField.forceActiveFocus();
                            }
                        }

                        Popup {
                            id: addRemindPopup
                            y: parent.height + Style.dp(4)
                            x: parent.width - width
                            width: Style.dp(320)
                            padding: Style.padMD()
                            modal: false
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
                                    text: qsTr("Optional Task Reminder")
                                    color: theme.foreground
                                    font.pixelSize: Style.fs(14)
                                    font.bold: true
                                }
                                Flow {
                                    Layout.fillWidth: true
                                    spacing: Style.padXS()
                                    Repeater {
                                        model: {
                                            var items = ["15m", "30m", "1h", "tomorrow 09:00"];
                                            var dueExpr = root.duePresetExpr(root.quickDueDate);
                                            if (dueExpr !== "")
                                                items.push(dueExpr);
                                            return items;
                                        }
                                        delegate: Chip {
                                            text: modelData
                                            active: addRemField.text.trim() === modelData
                                            MouseArea {
                                                anchors.fill: parent
                                                cursorShape: Qt.PointingHandCursor
                                                onClicked: addRemField.text = modelData
                                            }
                                        }
                                    }
                                }
                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: Style.padXS()
                                    Field {
                                        id: addRemField
                                        Layout.fillWidth: true
                                        placeholderText: qsTr("15m, 14:30, 2026-12-20 09:00...")
                                        onAccepted: addRemApplyBtn.clicked()
                                    }
                                    FlatButton {
                                        id: addRemTimeBtn
                                        text: qsTr("Due Time")
                                        implicitHeight: Style.dp(34)
                                        onClicked: addRemTimePicker.openWithText(addRemField.text)

                                        TimePickerPopup {
                                            id: addRemTimePicker
                                            y: parent.height + Style.dp(4)
                                            x: parent.width - width
                                            onTimePicked: function(t) {
                                                addRemField.text = root.combineDateTime(addRemField.text, root.quickDueDate, undefined, t);
                                            }
                                        }
                                    }
                                }
                                RowLayout {
                                    Layout.fillWidth: true
                                    FlatButton {
                                        text: qsTr("Clear")
                                        implicitHeight: Style.dp(30)
                                        onClicked: {
                                            root.quickReminderExpr = "";
                                            addRemindPopup.close();
                                        }
                                    }
                                    Item { Layout.fillWidth: true }
                                    AccentButton {
                                        id: addRemApplyBtn
                                        text: qsTr("Use")
                                        implicitHeight: Style.dp(30)
                                        onClicked: {
                                            root.quickReminderExpr = addRemField.text.trim();
                                            addRemindPopup.close();
                                        }
                                    }
                                }
                            }
                        }
                    }
                    AccentButton {
                        id: addTaskBtn
                        text: qsTr("Add Task")
                        onClicked: {
                            var taskText = quickTaskField.text.trim();
                            var remExpr = root.quickReminderExpr;
                            if (tasksModel.addTask(quickTaskField.text, quickPrioCombo.currentValue, root.quickDueDate)) {
                                if (remExpr !== "" && taskText !== "")
                                    reminders.addReminder(remExpr, taskText, "task");
                                quickTaskField.text = "";
                                quickPrioCombo.currentIndex = 0;
                                root.quickDueDate = "";
                                root.quickReminderExpr = "";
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
                            width: Math.max(Style.dp(200), filterFlow.width * 0.25)
                            placeholderText: qsTr("Search tasks, +projects, @contexts...")
                            text: tasksModel.searchQuery
                            onTextChanged: tasksModel.searchQuery = text
                        }

                        ThemedComboBox {
                            Layout.preferredWidth: Style.dp(140)
                            implicitHeight: Style.dp(38)
                            textRole: "label"
                            valueRole: "value"
                            model: [
                                { value: "priority", label: qsTr("Sort: Priority") },
                                { value: "due", label: qsTr("Sort: Due Date") },
                                { value: "recent", label: qsTr("Sort: Recent") }
                            ]
                            currentIndex: tasksModel.sortMode === "due" ? 1
                                        : tasksModel.sortMode === "recent" ? 2 : 0
                            onActivated: tasksModel.sortMode = currentValue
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
                                Accessible.name: modelData.done ? qsTr("Mark incomplete: %1").arg(modelData.raw) : qsTr("Mark complete: %1").arg(modelData.raw)
                                active: modelData.done
                                implicitWidth: Style.dp(34)
                                implicitHeight: Style.dp(28)
                                onClicked: {
                                    var lineNum = modelData.n;
                                    var wasDone = modelData.done;
                                    if (tasksModel.toggleDone(lineNum)) {
                                        mainWindow.showUndoToast(
                                            wasDone ? qsTr("Task marked incomplete") : qsTr("Task completed"),
                                            function() { tasksModel.toggleDone(lineNum); }
                                        );
                                    }
                                }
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

                            Item {
                                visible: !modelData.done || modelData.due !== ""
                                implicitWidth: modelData.due !== "" ? dueChip.implicitWidth : inlineDueBtn.implicitWidth
                                implicitHeight: Style.dp(28)

                                Chip {
                                    id: dueChip
                                    visible: modelData.due !== ""
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: modelData.due
                                    focused: dueChipMouse.activeFocus
                                    badgeColor: modelData.overdue ? theme.red
                                              : modelData.dueToday ? theme.yellow
                                              : "transparent"

                                    MouseArea {
                                        id: dueChipMouse
                                        anchors.fill: parent
                                        enabled: !modelData.done
                                        cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
                                        activeFocusOnTab: enabled
                                        onClicked: inlineDuePicker.openWithText(modelData.due)
                                        Keys.onReturnPressed: inlineDuePicker.openWithText(modelData.due)
                                        Keys.onSpacePressed: inlineDuePicker.openWithText(modelData.due)
                                    }
                                }

                                FlatButton {
                                    id: inlineDueBtn
                                    visible: !modelData.done && modelData.due === ""
                                    text: qsTr("Due")
                                    implicitHeight: Style.dp(28)
                                    onClicked: inlineDuePicker.openWithText("")
                                }

                                DatePickerPopup {
                                    id: inlineDuePicker
                                    y: parent.height + Style.dp(4)
                                    x: parent.width - width
                                    onDatePicked: function(iso) {
                                        if (modelData.due === "") {
                                            if (iso !== "")
                                                tasksModel.appendTask(modelData.n, "due:" + iso);
                                        } else {
                                            var updated = iso === ""
                                                ? modelData.raw.replace(/\s*\bdue:\S+/g, "").trim()
                                                : modelData.raw.replace(/\bdue:\S+/g, "due:" + iso);
                                            tasksModel.replaceTask(modelData.n, updated);
                                        }
                                    }
                                }
                            }

                            ThemedComboBox {
                                visible: !modelData.done
                                Layout.preferredWidth: Style.dp(76)
                                implicitHeight: Style.dp(28)
                                accentWhenSelected: true
                                font.pixelSize: Style.fs(12)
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
                                currentIndex: {
                                    var p = modelData.priority || "";
                                    for (var i = 0; i < model.length; ++i) {
                                        if (model[i].value === p)
                                            return i;
                                    }
                                    return 0;
                                }
                                onActivated: tasksModel.setPriority(modelData.n, currentValue)
                            }

                            Item {
                                visible: !modelData.done
                                readonly property var remStatus: (reminders.activeReminders.length >= 0)
                                    ? reminders.taskReminderStatus(modelData.raw)
                                    : ({ active: false })
                                implicitWidth: remStatus.active ? taskRemActiveBtn.implicitWidth : taskRemSetBtn.implicitWidth
                                implicitHeight: Style.dp(28)

                                FlatButton {
                                    id: taskRemActiveBtn
                                    visible: parent.remStatus.active
                                    active: true
                                    text: {
                                        if (!parent.remStatus.active)
                                            return "";
                                        var live = (reminders.tick >= 0)
                                            ? reminders.reminderLive(parent.remStatus.id)
                                            : null;
                                        return "🔔 " + ((live && live.remainingText) || parent.remStatus.remainingText || parent.remStatus.fireAtText || "");
                                    }
                                    Accessible.name: qsTr("Open Reminders for %1").arg(modelData.raw)
                                    implicitHeight: Style.dp(28)
                                    onClicked: mainWindow.switchTab(4)
                                }

                                FlatButton {
                                    id: taskRemSetBtn
                                    visible: !parent.remStatus.active
                                    text: qsTr("Remind")
                                    implicitHeight: Style.dp(28)
                                    onClicked: {
                                        root.taskRemDue = modelData.due || "";
                                        taskRemTimeField.text = root.defaultReminderForDue(root.taskRemDue);
                                        taskRemMsgField.text = modelData.raw;
                                        taskReminderPopup.open();
                                        taskRemTimeField.forceActiveFocus();
                                    }
                                }
                            }

                            FlatButton {
                                text: qsTr("Edit")
                                implicitHeight: Style.dp(28)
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
                                implicitHeight: Style.dp(28)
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

    Popup {
        id: taskReminderPopup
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
                text: qsTr("Set Task Reminder")
                color: theme.foreground
                font.pixelSize: Style.fs(16)
                font.bold: true
            }

            Flow {
                Layout.fillWidth: true
                spacing: Style.padXS()
                Repeater {
                    model: {
                        var items = ["15m", "30m", "1h", "tomorrow 09:00"];
                        var dueExpr = root.duePresetExpr(root.taskRemDue);
                        if (dueExpr !== "")
                            items.push(dueExpr);
                        return items;
                    }
                    delegate: Chip {
                        text: modelData
                        active: taskRemTimeField.text.trim() === modelData
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: taskRemTimeField.text = modelData
                        }
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Style.padXS()
                Field {
                    id: taskRemTimeField
                    Layout.fillWidth: true
                    placeholderText: qsTr("When? (15m, 14:30, tomorrow 9am, 2026-12-20 09:00)")
                    onAccepted: taskRemMsgField.forceActiveFocus()
                }
                FlatButton {
                    id: taskRemDateBtn
                    text: qsTr("Date")
                    implicitHeight: Style.dp(38)
                    onClicked: {
                        var m = taskRemTimeField.text.match(/(\d{4}-\d{2}-\d{2})/);
                        taskRemDatePicker.openWithText(m ? m[1] : root.taskRemDue);
                    }

                    DatePickerPopup {
                        id: taskRemDatePicker
                        y: parent.height + Style.dp(4)
                        x: parent.width - width
                        onDatePicked: function(iso) {
                            taskRemTimeField.text = root.combineDateTime(taskRemTimeField.text, root.taskRemDue, iso, undefined);
                        }
                    }
                }
                FlatButton {
                    id: taskRemTimeBtn
                    text: qsTr("Time")
                    implicitHeight: Style.dp(38)
                    onClicked: taskRemTimePicker.openWithText(taskRemTimeField.text)

                    TimePickerPopup {
                        id: taskRemTimePicker
                        y: parent.height + Style.dp(4)
                        x: parent.width - width
                        onTimePicked: function(t) {
                            taskRemTimeField.text = root.combineDateTime(taskRemTimeField.text, root.taskRemDue, undefined, t);
                        }
                    }
                }
            }

            Field {
                id: taskRemMsgField
                Layout.fillWidth: true
                placeholderText: qsTr("Reminder message...")
                onAccepted: setTaskRemBtn.clicked()
            }

            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                FlatButton {
                    text: qsTr("Cancel")
                    onClicked: taskReminderPopup.close()
                }
                AccentButton {
                    id: setTaskRemBtn
                    text: qsTr("Set Reminder")
                    onClicked: {
                        if (reminders.addReminder(taskRemTimeField.text, taskRemMsgField.text, "task"))
                            taskReminderPopup.close();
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
