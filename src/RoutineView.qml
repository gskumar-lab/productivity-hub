import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Style.js" as Style

Item {
    id: root

    property bool activeTab: false
    property int selectedIndex: 0
    property string pendingEditTask: ""
    property string pendingDeleteTask: ""

    readonly property bool modalOpen: addDialog.visible || editDialog.visible
                                      || undoDialog.visible || reorderDialog.visible
                                      || analyticsDialog.visible || historyDialog.visible
                                      || pomodoroPickerDialog.visible
                                      || confirmDeleteDialog.visible || routine.pomoActive

    function primaryAction() {
        if (routine.todoTasks.length > 0 && selectedIndex >= 0 && selectedIndex < routine.todoTasks.length)
            routine.completeTask(selectedIndex);
    }

    function openAddDialog() {
        addField.text = "";
        addDialog.open();
    }

    function openEditSelected() {
        if (selectedIndex < 0 || selectedIndex >= routine.todoTasks.length)
            return;
        pendingEditTask = routine.todoTasks[selectedIndex];
        editField.text = pendingEditTask;
        editDialog.open();
    }

    function openDeleteSelected() {
        if (selectedIndex < 0 || selectedIndex >= routine.todoTasks.length)
            return;
        pendingDeleteTask = routine.todoTasks[selectedIndex];
        confirmDeleteDialog.ask(
            qsTr("Delete Routine Task"),
            qsTr("Delete '%1' permanently from routine master and today's logs?").arg(pendingDeleteTask),
            qsTr("Delete"),
            true
        );
    }

    function openPomodoroSelected() {
        pomodoroPickerDialog.chosenIndex = (selectedIndex >= 0 && selectedIndex < routine.todoTasks.length)
                                           ? selectedIndex : 0;
        pomodoroPickerDialog.open();
    }

    onVisibleChanged: {
        if (visible && routine.todoTasks.length > 0 && selectedIndex >= routine.todoTasks.length)
            selectedIndex = 0;
    }

    Connections {
        target: routine
        function onStateChanged() {
            if (root.selectedIndex >= routine.todoTasks.length)
                root.selectedIndex = Math.max(0, routine.todoTasks.length - 1);
        }
    }

    // Routine-specific keyboard shortcuts (active only when tab visible & no modal/typing)
    readonly property bool keysActive: activeTab && !modalOpen && !mainWindow.shortcutBlocked

    Shortcut { sequence: "Return"; context: Qt.ApplicationShortcut; enabled: root.keysActive; onActivated: root.primaryAction() }
    Shortcut { sequence: "S"; context: Qt.ApplicationShortcut; enabled: root.keysActive; onActivated: { if (routine.todoTasks.length > 0) routine.skipTask(root.selectedIndex); } }
    Shortcut { sequence: "A"; context: Qt.ApplicationShortcut; enabled: root.keysActive; onActivated: root.openAddDialog() }
    Shortcut { sequence: "E"; context: Qt.ApplicationShortcut; enabled: root.keysActive; onActivated: root.openEditSelected() }
    Shortcut { sequence: "X"; context: Qt.ApplicationShortcut; enabled: root.keysActive; onActivated: root.openDeleteSelected() }
    Shortcut { sequence: "Z"; context: Qt.ApplicationShortcut; enabled: root.keysActive; onActivated: undoDialog.open() }
    Shortcut { sequence: "R"; context: Qt.ApplicationShortcut; enabled: root.keysActive; onActivated: reorderDialog.open() }
    Shortcut { sequence: "P"; context: Qt.ApplicationShortcut; enabled: root.keysActive; onActivated: root.openPomodoroSelected() }
    Shortcut { sequence: "T"; context: Qt.ApplicationShortcut; enabled: root.keysActive; onActivated: { routine.refreshAnalytics(); analyticsDialog.open(); } }
    Shortcut { sequence: "H"; context: Qt.ApplicationShortcut; enabled: root.keysActive; onActivated: { routine.refreshAnalytics(); historyDialog.open(); } }
    Shortcut {
        sequence: "Up"
        context: Qt.ApplicationShortcut
        enabled: root.keysActive
        onActivated: {
            if (root.selectedIndex > 0) {
                root.selectedIndex--;
                todoList.positionViewAtIndex(root.selectedIndex, ListView.Contain);
            }
        }
    }
    Shortcut {
        sequence: "Down"
        context: Qt.ApplicationShortcut
        enabled: root.keysActive
        onActivated: {
            if (root.selectedIndex + 1 < routine.todoTasks.length) {
                root.selectedIndex++;
                todoList.positionViewAtIndex(root.selectedIndex, ListView.Contain);
            }
        }
    }

    // Pomodoro overlay shortcuts
    readonly property bool pomoKeysActive: activeTab && routine.pomoActive
                                           && !mainWindow.helpVisible && !confirmDialog.visible
                                           && !quickNotePopup.visible && !mainWindow.textInputFocused
    readonly property bool pomoTimerPhase: pomoKeysActive && (routine.pomoPhase === "work" || routine.pomoPhase === "break")
    readonly property bool pomoPostWorkPhase: pomoKeysActive && routine.pomoPhase === "post_work"

    Shortcut { sequence: "P"; context: Qt.ApplicationShortcut; enabled: root.pomoTimerPhase; onActivated: routine.togglePomodoroPause() }
    Shortcut { sequence: "C"; context: Qt.ApplicationShortcut; enabled: root.pomoTimerPhase; onActivated: routine.completePomodoroTask() }
    Shortcut { sequence: "N"; context: Qt.ApplicationShortcut; enabled: root.pomoTimerPhase; onActivated: routine.skipPomodoroPhase() }
    Shortcut { sequence: "Q"; context: Qt.ApplicationShortcut; enabled: root.pomoTimerPhase; onActivated: routine.stopPomodoro() }
    Shortcut { sequence: "1"; context: Qt.ApplicationShortcut; enabled: root.pomoPostWorkPhase; onActivated: routine.completePomodoroTask() }
    Shortcut { sequence: "2"; context: Qt.ApplicationShortcut; enabled: root.pomoPostWorkPhase; onActivated: routine.startPomodoroBreak() }
    Shortcut { sequence: "3"; context: Qt.ApplicationShortcut; enabled: root.pomoPostWorkPhase; onActivated: routine.restartPomodoroWork() }
    Shortcut { sequence: "4"; context: Qt.ApplicationShortcut; enabled: root.pomoPostWorkPhase; onActivated: routine.stopPomodoro() }
    Shortcut { sequence: "Escape"; context: Qt.ApplicationShortcut; enabled: root.pomoKeysActive; onActivated: routine.stopPomodoro() }

    ColumnLayout {
        anchors.fill: parent
        spacing: Style.padBase()

        // Summary & Progress Card
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: summaryCol.implicitHeight + Style.padBase() * 2
            color: theme.cardBackground
            radius: Math.min(8, theme.radius)
            border.color: theme.border
            border.width: 1

            ColumnLayout {
                id: summaryCol
                anchors.fill: parent
                anchors.margins: Style.padBase()
                spacing: Style.padSM()

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: Style.padSM()

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Style.padMD()

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: Style.padXXS()
                            Text {
                                Layout.fillWidth: true
                                text: qsTr("Daily Routine — %1").arg(routine.todayLabel)
                                color: theme.foreground
                                font.pixelSize: Style.fs(18)
                                font.bold: true
                                elide: Text.ElideRight
                            }
                            Text {
                                Layout.fillWidth: true
                                text: qsTr("%1 done · %2 skipped · %3 left")
                                    .arg(routine.doneCount)
                                    .arg(routine.skipCount)
                                    .arg(routine.todoCount)
                                color: theme.muted
                                font.pixelSize: Style.fs(13)
                            }
                        }
                    }

                    Flow {
                        Layout.fillWidth: true
                        spacing: Style.padXS()

                        AccentButton {
                            text: qsTr("Add (A)")
                            onClicked: root.openAddDialog()
                        }
                        FlatButton {
                            text: qsTr("Pomodoro (P)")
                            enabled: routine.todoCount > 0
                            onClicked: root.openPomodoroSelected()
                        }
                        FlatButton {
                            text: qsTr("Undo (Z)")
                            enabled: routine.doneCount > 0 || routine.skipCount > 0
                            onClicked: undoDialog.open()
                        }
                        FlatButton {
                            text: qsTr("Reorder (R)")
                            onClicked: reorderDialog.open()
                        }
                        FlatButton {
                            text: qsTr("Streaks (T)")
                            onClicked: { routine.refreshAnalytics(); analyticsDialog.open(); }
                        }
                        FlatButton {
                            text: qsTr("History (H)")
                            onClicked: { routine.refreshAnalytics(); historyDialog.open(); }
                        }
                    }
                }

                // Progress Bar
                RowLayout {
                    Layout.fillWidth: true
                    spacing: Style.padMD()

                    Rectangle {
                        Layout.fillWidth: true
                        height: Style.dp(10)
                        radius: Math.min(4, theme.radius)
                        color: theme.darkerBackground
                        border.color: theme.border
                        border.width: 1

                        Rectangle {
                            width: parent.width * (routine.progressPercent / 100.0)
                            height: parent.height
                            radius: parent.radius
                            color: theme.green
                            Behavior on width { NumberAnimation { duration: 180 } }
                        }
                    }

                    Text {
                        text: qsTr("%1%").arg(routine.progressPercent)
                        color: theme.foreground
                        font.pixelSize: Style.fs(13)
                        font.bold: true
                    }
                }
            }
        }

        // Main Split: Remaining Tasks (Left) + Completed / Skipped Summary (Right)
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: Style.padBase()

            // Left: Today's Todo Tasks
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

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: Style.padXS()
                        Text {
                            text: qsTr("Remaining Today (%1)").arg(routine.todoCount)
                            color: theme.foreground
                            font.pixelSize: Style.fs(15)
                            font.bold: true
                            Layout.fillWidth: true
                        }
                        Flow {
                            Layout.fillWidth: true
                            spacing: Style.padXS()
                            FlatButton {
                                text: qsTr("Done (Space)")
                                enabled: routine.todoCount > 0
                                onClicked: root.primaryAction()
                            }
                            FlatButton {
                                text: qsTr("Skip (S)")
                                enabled: routine.todoCount > 0
                                onClicked: routine.skipTask(root.selectedIndex)
                            }
                            FlatButton {
                                text: qsTr("Edit (E)")
                                enabled: routine.todoCount > 0
                                onClicked: root.openEditSelected()
                            }
                            FlatButton {
                                text: qsTr("Delete (X)")
                                danger: true
                                enabled: routine.todoCount > 0
                                onClicked: root.openDeleteSelected()
                            }
                        }
                    }

                    ListView {
                        id: todoList
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: Style.padXS()
                        model: routine.todoTasks

                        delegate: Rectangle {
                            width: todoList.width
                            height: Style.dp(44)
                            radius: Math.min(4, theme.radius)
                            color: index === root.selectedIndex
                                   ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.14)
                                   : theme.darkerBackground
                            border.color: index === root.selectedIndex ? theme.accent : theme.border
                            border.width: 1

                            MouseArea {
                                anchors.fill: parent
                                onClicked: root.selectedIndex = index
                                onDoubleClicked: routine.completeTask(index)
                            }

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: Style.padMD()
                                anchors.rightMargin: Style.padSM()
                                spacing: Style.padSM()

                                Text {
                                    text: index === root.selectedIndex ? "▶" : "•"
                                    color: index === root.selectedIndex ? theme.accent : theme.muted
                                    font.pixelSize: Style.fs(13)
                                }

                                Text {
                                    Layout.fillWidth: true
                                    text: modelData
                                    color: theme.foreground
                                    font.pixelSize: Style.fs(14)
                                    elide: Text.ElideRight
                                }

                                FlatButton {
                                    text: qsTr("Done")
                                    implicitHeight: Style.dp(28)
                                    onClicked: routine.completeTask(index)
                                }

                                FlatButton {
                                    text: qsTr("Skip")
                                    implicitHeight: Style.dp(28)
                                    onClicked: routine.skipTask(index)
                                }
                            }
                        }

                        Text {
                            anchors.centerIn: parent
                            width: parent.width - Style.padMD() * 2
                            wrapMode: Text.WordWrap
                            horizontalAlignment: Text.AlignHCenter
                            visible: routine.todoCount === 0
                            text: routine.totalCount === 0
                                  ? qsTr("No routine tasks scheduled for today. Press 'A' to add one.")
                                  : qsTr("All scheduled routine tasks for today are handled!")
                            color: theme.muted
                            font.pixelSize: Style.fs(14)
                        }
                    }
                }
            }

            // Right: Completed & Skipped Logs
            Rectangle {
                Layout.preferredWidth: Math.min(Style.dp(300), root.width * 0.38)
                Layout.fillHeight: true
                color: theme.cardBackground
                radius: Math.min(8, theme.radius)
                border.color: theme.border
                border.width: 1

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: Style.padBase()
                    spacing: Style.padMD()

                    Text {
                        text: qsTr("Completed Today (%1)").arg(routine.doneCount)
                        color: theme.green
                        font.pixelSize: Style.fs(14)
                        font.bold: true
                    }

                    ListView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.minimumHeight: Style.dp(72)
                        clip: true
                        spacing: Style.padXS()
                        model: routine.doneTasks

                        delegate: Rectangle {
                            width: ListView.view.width
                            height: Style.dp(36)
                            radius: Math.min(4, theme.radius)
                            color: theme.darkerBackground
                            border.color: theme.border
                            border.width: 1

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: Style.padSM()
                                anchors.rightMargin: Style.padSM()
                                spacing: Style.padSM()

                                Text { text: "✔"; color: theme.green; font.pixelSize: Style.fs(12) }
                                Text {
                                    Layout.fillWidth: true
                                    text: modelData
                                    color: theme.foreground
                                    font.pixelSize: Style.fs(13)
                                    elide: Text.ElideRight
                                }
                                FlatButton {
                                    text: qsTr("Undo")
                                    implicitHeight: Style.dp(24)
                                    onClicked: routine.undoTask(modelData, true)
                                }
                            }
                        }

                        Text {
                            anchors.centerIn: parent
                            width: parent.width - Style.padMD() * 2
                            wrapMode: Text.WordWrap
                            horizontalAlignment: Text.AlignHCenter
                            visible: routine.doneCount === 0
                            text: qsTr("No tasks completed yet")
                            color: theme.muted
                            font.pixelSize: Style.fs(12)
                        }
                    }

                    Rectangle { Layout.fillWidth: true; height: 1; color: theme.border }

                    Text {
                        text: qsTr("Skipped Today (%1)").arg(routine.skipCount)
                        color: theme.muted
                        font.pixelSize: Style.fs(14)
                        font.bold: true
                    }

                    ListView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.maximumHeight: Style.dp(150)
                        Layout.minimumHeight: Style.dp(56)
                        clip: true
                        spacing: Style.padXS()
                        model: routine.skipTasks

                        delegate: Rectangle {
                            width: ListView.view.width
                            height: Style.dp(34)
                            radius: Math.min(4, theme.radius)
                            color: theme.darkerBackground
                            border.color: theme.border
                            border.width: 1

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: Style.padSM()
                                anchors.rightMargin: Style.padSM()
                                spacing: Style.padSM()

                                Text { text: "⊘"; color: theme.muted; font.pixelSize: Style.fs(12) }
                                Text {
                                    Layout.fillWidth: true
                                    text: modelData
                                    color: theme.muted
                                    font.pixelSize: Style.fs(13)
                                    elide: Text.ElideRight
                                }
                                FlatButton {
                                    text: qsTr("Undo")
                                    implicitHeight: Style.dp(24)
                                    onClicked: routine.undoTask(modelData, false)
                                }
                            }
                        }

                        Text {
                            anchors.centerIn: parent
                            width: parent.width - Style.padMD() * 2
                            wrapMode: Text.WordWrap
                            horizontalAlignment: Text.AlignHCenter
                            visible: routine.skipCount === 0
                            text: qsTr("No skipped tasks")
                            color: theme.muted
                            font.pixelSize: Style.fs(12)
                        }
                    }
                }
            }
        }
    }

    // Integrated Routine Pomodoro Overlay
    Rectangle {
        anchors.fill: parent
        visible: routine.pomoActive
        color: Qt.rgba(0, 0, 0, 0.78)
        z: 50

        MouseArea { anchors.fill: parent }

        Rectangle {
            anchors.centerIn: parent
            width: Math.min(Style.dp(540), parent.width - Style.dp(48))
            height: pomoCol.implicitHeight + Style.padXL() * 2
            color: theme.cardBackground
            radius: Math.min(10, theme.radius)
            border.color: routine.pomoPhase === "break" ? theme.blue : theme.red
            border.width: 2

            ColumnLayout {
                id: pomoCol
                anchors.fill: parent
                anchors.margins: Style.padXL()
                spacing: Style.padBase()

                Text {
                    text: routine.pomoPhase === "break"
                          ? qsTr("Short Break")
                          : routine.pomoPhase === "post_work"
                            ? qsTr("Session Ended")
                            : (routine.pomoPaused ? qsTr("Pomodoro Paused") : qsTr("Pomodoro Focus"))
                    color: routine.pomoPhase === "break" ? theme.blue : theme.accent
                    font.pixelSize: Style.fs(20)
                    font.bold: true
                }

                Text {
                    Layout.fillWidth: true
                    text: routine.pomoPhase === "break"
                          ? qsTr("Rest your mind — %1").arg(routine.pomoTask)
                          : routine.pomoTask
                    color: theme.foreground
                    font.pixelSize: Style.fs(14)
                    wrapMode: Text.WordWrap
                }

                Text {
                    visible: routine.pomoPhase !== "post_work"
                    text: routine.pomoTimeText
                    color: theme.foreground
                    font.pixelSize: Style.fs(42)
                    font.bold: true
                    Layout.alignment: Qt.AlignHCenter
                }

                Rectangle {
                    visible: routine.pomoPhase !== "post_work"
                    Layout.fillWidth: true
                    height: Style.dp(10)
                    radius: Math.min(4, theme.radius)
                    color: theme.darkerBackground
                    border.color: theme.border
                    border.width: 1

                    Rectangle {
                        width: parent.width * routine.pomoProgress
                        height: parent.height
                        radius: parent.radius
                        color: routine.pomoPhase === "break" ? theme.blue : theme.red
                    }
                }

                // Active timer controls
                RowLayout {
                    visible: routine.pomoPhase === "work" || routine.pomoPhase === "break"
                    Layout.fillWidth: true
                    spacing: Style.padSM()

                    FlatButton {
                        text: routine.pomoPaused ? qsTr("Resume (P)") : qsTr("Pause (P)")
                        onClicked: routine.togglePomodoroPause()
                    }
                    AccentButton {
                        text: qsTr("Complete Task (C)")
                        onClicked: routine.completePomodoroTask()
                    }
                    FlatButton {
                        text: qsTr("Skip (N)")
                        onClicked: routine.skipPomodoroPhase()
                    }
                    FlatButton {
                        text: qsTr("Move to Timers")
                        onClicked: {
                            var rem = Math.max(60, routine.pomoRemainingSecs);
                            timers.startPomodoroSecs(rem, 300);
                            routine.stopPomodoro();
                            mainWindow.switchTab(3);
                        }
                    }
                    Item { Layout.fillWidth: true }
                    FlatButton {
                        text: qsTr("Close (Q)")
                        danger: true
                        onClicked: routine.stopPomodoro()
                    }
                }

                // Post-work 5-option menu matching prod-routine
                ColumnLayout {
                    visible: routine.pomoPhase === "post_work"
                    Layout.fillWidth: true
                    spacing: Style.padSM()

                    AccentButton {
                        Layout.fillWidth: true
                        text: qsTr("1. Complete Task (marks done)")
                        onClicked: routine.completePomodoroTask()
                    }
                    ChoiceButton {
                        Layout.fillWidth: true
                        text: qsTr("2. Take 5m Break")
                        onClicked: routine.startPomodoroBreak()
                    }
                    ChoiceButton {
                        Layout.fillWidth: true
                        text: qsTr("3. Work Again (25m)")
                        onClicked: routine.restartPomodoroWork()
                    }
                    FlatButton {
                        Layout.fillWidth: true
                        text: qsTr("4. Pick Different Task / Close")
                        onClicked: routine.stopPomodoro()
                    }
                }
            }
        }
    }

    // Add Task Dialog
    Dialog {
        id: addDialog
        title: qsTr("Add Routine Task")
        modal: true
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(Style.dp(500), root.width - Style.dp(48))
        padding: Style.padXL()
        closePolicy: Popup.CloseOnEscape

        background: Rectangle {
            color: theme.panel
            radius: Math.min(8, theme.radius)
            border.color: theme.border
            border.width: 1
        }
        onOpened: Qt.callLater(function() { addField.forceActiveFocus(); })

        contentItem: ColumnLayout {
            LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
            LayoutMirroring.childrenInherit: true
            spacing: Style.padMD()

            Text {
                text: qsTr("Add Routine Task")
                color: theme.foreground
                font.pixelSize: Style.fs(18)
                font.bold: true
            }

            Field {
                id: addField
                Layout.fillWidth: true
                placeholderText: qsTr("Task description (e.g. Stretch @Daily or Read @Weekday)")
                onAccepted: addSubmitBtn.clicked()
            }

            Flow {
                Layout.fillWidth: true
                spacing: Style.padXS()
                Repeater {
                    model: ["@Daily", "@Weekday", "@Weekend", "@Mon", "@Tue", "@Wed", "@Thu", "@Fri", "@Sat", "@Sun"]
                    delegate: MouseArea {
                        implicitWidth: tagChip.implicitWidth
                        implicitHeight: tagChip.implicitHeight
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            var parts = addField.text.trim().split(/\s+/).filter(function(p) { return p.length > 0; });
                            if (parts.indexOf(modelData) === -1)
                                parts.push(modelData);
                            addField.text = parts.join(" ");
                            addField.forceActiveFocus();
                        }
                        Chip { id: tagChip; text: modelData }
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Style.padSM()
                Item { Layout.fillWidth: true }
                FlatButton { text: qsTr("Cancel"); onClicked: addDialog.close() }
                AccentButton {
                    id: addSubmitBtn
                    text: qsTr("Add")
                    onClicked: {
                        if (routine.addTask(addField.text))
                            addDialog.close();
                    }
                }
            }
        }
    }

    // Edit Task Dialog
    Dialog {
        id: editDialog
        modal: true
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(Style.dp(480), root.width - Style.dp(48))
        padding: Style.padXL()
        closePolicy: Popup.CloseOnEscape

        background: Rectangle {
            color: theme.panel
            radius: Math.min(8, theme.radius)
            border.color: theme.border
            border.width: 1
        }
        onOpened: Qt.callLater(function() { editField.forceActiveFocus(); editField.selectAll(); })

        contentItem: ColumnLayout {
            LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
            LayoutMirroring.childrenInherit: true
            spacing: Style.padMD()
            Text {
                text: qsTr("Edit Routine Task")
                color: theme.foreground
                font.pixelSize: Style.fs(18)
                font.bold: true
            }
            Field {
                id: editField
                Layout.fillWidth: true
                onAccepted: editSaveBtn.clicked()
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: Style.padSM()
                Item { Layout.fillWidth: true }
                FlatButton { text: qsTr("Cancel"); onClicked: editDialog.close() }
                AccentButton {
                    id: editSaveBtn
                    text: qsTr("Save")
                    onClicked: {
                        if (routine.editTask(root.pendingEditTask, editField.text))
                            editDialog.close();
                    }
                }
            }
        }
    }

    // Undo Picker Dialog
    Dialog {
        id: undoDialog
        modal: true
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(Style.dp(480), root.width - Style.dp(48))
        height: Math.min(Style.dp(420), root.height - Style.dp(64))
        padding: Style.padXL()
        closePolicy: Popup.CloseOnEscape

        background: Rectangle {
            color: theme.panel
            radius: Math.min(8, theme.radius)
            border.color: theme.border
            border.width: 1
        }

        contentItem: ColumnLayout {
            LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
            LayoutMirroring.childrenInherit: true
            spacing: Style.padMD()
            Text {
                text: qsTr("Undo Completed or Skipped Task")
                color: theme.foreground
                font.pixelSize: Style.fs(17)
                font.bold: true
            }

            ListView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                spacing: Style.padXS()
                model: {
                    var items = [];
                    for (var i = 0; i < routine.doneTasks.length; ++i)
                        items.push({ task: routine.doneTasks[i], fromDone: true });
                    for (var j = 0; j < routine.skipTasks.length; ++j)
                        items.push({ task: routine.skipTasks[j], fromDone: false });
                    return items;
                }
                delegate: Rectangle {
                    width: ListView.view.width
                    height: Style.dp(38)
                    color: theme.darkerBackground
                    radius: Math.min(4, theme.radius)
                    border.color: theme.border
                    border.width: 1
                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: Style.padSM()
                        anchors.rightMargin: Style.padSM()
                        Text {
                            text: modelData.fromDone ? "✔" : "⊘"
                            color: modelData.fromDone ? theme.green : theme.muted
                        }
                        Text {
                            Layout.fillWidth: true
                            text: modelData.task
                            color: theme.foreground
                            font.pixelSize: Style.fs(13)
                            elide: Text.ElideRight
                        }
                        FlatButton {
                            text: qsTr("Undo")
                            implicitHeight: Style.dp(26)
                            onClicked: {
                                routine.undoTask(modelData.task, modelData.fromDone);
                                if (routine.doneCount === 0 && routine.skipCount === 0)
                                    undoDialog.close();
                            }
                        }
                    }
                }

                Text {
                    anchors.centerIn: parent
                    width: parent.width - Style.padMD() * 2
                    wrapMode: Text.WordWrap
                    horizontalAlignment: Text.AlignHCenter
                    visible: routine.doneCount === 0 && routine.skipCount === 0
                    text: qsTr("No completed or skipped tasks to undo.")
                    color: theme.muted
                    font.pixelSize: Style.fs(13)
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                FlatButton { text: qsTr("Close"); onClicked: undoDialog.close() }
            }
        }
    }

    // Reorder Master Dialog
    Dialog {
        id: reorderDialog
        modal: true
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(Style.dp(520), root.width - Style.dp(48))
        height: Math.min(Style.dp(480), root.height - Style.dp(64))
        padding: Style.padXL()
        closePolicy: Popup.CloseOnEscape

        background: Rectangle {
            color: theme.panel
            radius: Math.min(8, theme.radius)
            border.color: theme.border
            border.width: 1
        }

        contentItem: ColumnLayout {
            LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
            LayoutMirroring.childrenInherit: true
            spacing: Style.padMD()
            RowLayout {
                Layout.fillWidth: true
                Text {
                    text: qsTr("Reorder Master Routine")
                    color: theme.foreground
                    font.pixelSize: Style.fs(17)
                    font.bold: true
                    Layout.fillWidth: true
                }
                FlatButton {
                    text: qsTr("Open in $EDITOR")
                    onClicked: routine.openMasterInEditor()
                }
            }

            ListView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                spacing: Style.padXS()
                model: routine.masterTasks
                delegate: Rectangle {
                    width: ListView.view.width
                    height: Style.dp(38)
                    color: theme.darkerBackground
                    radius: Math.min(4, theme.radius)
                    border.color: theme.border
                    border.width: 1
                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: Style.padSM()
                        anchors.rightMargin: Style.padSM()
                        Text {
                            Layout.fillWidth: true
                            text: modelData
                            color: theme.foreground
                            font.pixelSize: Style.fs(13)
                            elide: Text.ElideRight
                        }
                        FlatButton {
                            text: "↑"
                            Accessible.name: qsTr("Move task up")
                            enabled: index > 0
                            implicitWidth: Style.dp(32)
                            implicitHeight: Style.dp(26)
                            onClicked: routine.moveMasterTask(index, index - 1)
                        }
                        FlatButton {
                            text: "↓"
                            Accessible.name: qsTr("Move task down")
                            enabled: index + 1 < routine.masterTasks.length
                            implicitWidth: Style.dp(32)
                            implicitHeight: Style.dp(26)
                            onClicked: routine.moveMasterTask(index, index + 1)
                        }
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                FlatButton { text: qsTr("Close"); onClicked: reorderDialog.close() }
            }
        }
    }

    RoutineAnalyticsDialog { id: analyticsDialog }
    RoutineHistoryDialog { id: historyDialog }

    // Pomodoro Task Picker Dialog
    Dialog {
        id: pomodoroPickerDialog
        modal: true
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(Style.dp(500), root.width - Style.dp(48))
        height: Math.min(Style.dp(440), root.height - Style.dp(64))
        padding: Style.padXL()
        closePolicy: Popup.CloseOnEscape

        property int chosenIndex: 0

        background: Rectangle {
            color: theme.panel
            radius: Math.min(8, theme.radius)
            border.color: theme.border
            border.width: 1
        }

        contentItem: ColumnLayout {
            LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
            LayoutMirroring.childrenInherit: true
            spacing: Style.padMD()

            Text {
                text: qsTr("Select Task for Pomodoro")
                color: theme.foreground
                font.pixelSize: Style.fs(18)
                font.bold: true
            }

            ListView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                spacing: Style.padXS()
                model: routine.todoTasks

                delegate: Rectangle {
                    width: ListView.view.width
                    height: Style.dp(40)
                    radius: Math.min(4, theme.radius)
                    color: index === pomodoroPickerDialog.chosenIndex
                           ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.16)
                           : theme.darkerBackground
                    border.color: activeFocus ? theme.foreground
                                : (index === pomodoroPickerDialog.chosenIndex ? theme.accent : theme.border)
                    border.width: activeFocus ? 2 : 1
                    activeFocusOnTab: true
                    Keys.onReturnPressed: {
                        root.selectedIndex = index;
                        pomodoroPickerDialog.close();
                        routine.startPomodoro(modelData);
                    }
                    Keys.onSpacePressed: pomodoroPickerDialog.chosenIndex = index

                    MouseArea {
                        anchors.fill: parent
                        onClicked: pomodoroPickerDialog.chosenIndex = index
                        onDoubleClicked: {
                            root.selectedIndex = index;
                            pomodoroPickerDialog.close();
                            routine.startPomodoro(modelData);
                        }
                    }

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: Style.padSM()
                        anchors.rightMargin: Style.padSM()
                        spacing: Style.padSM()
                        Text {
                            text: index === pomodoroPickerDialog.chosenIndex ? "▶" : "•"
                            color: index === pomodoroPickerDialog.chosenIndex ? theme.accent : theme.muted
                            font.pixelSize: Style.fs(13)
                        }
                        Text {
                            Layout.fillWidth: true
                            text: modelData
                            color: theme.foreground
                            font.pixelSize: Style.fs(13)
                            elide: Text.ElideRight
                        }
                    }
                }

                Text {
                    anchors.centerIn: parent
                    width: parent.width - Style.padMD() * 2
                    wrapMode: Text.WordWrap
                    horizontalAlignment: Text.AlignHCenter
                    visible: routine.todoTasks.length === 0
                    text: qsTr("No remaining routine tasks for today.")
                    color: theme.muted
                    font.pixelSize: Style.fs(13)
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                FlatButton { text: qsTr("Cancel"); onClicked: pomodoroPickerDialog.close() }
                AccentButton {
                    text: qsTr("Start Pomodoro")
                    enabled: routine.todoTasks.length > 0
                             && pomodoroPickerDialog.chosenIndex >= 0
                             && pomodoroPickerDialog.chosenIndex < routine.todoTasks.length
                    onClicked: {
                        var t = routine.todoTasks[pomodoroPickerDialog.chosenIndex];
                        root.selectedIndex = pomodoroPickerDialog.chosenIndex;
                        pomodoroPickerDialog.close();
                        routine.startPomodoro(t);
                    }
                }
            }
        }
    }

    ConfirmDialog {
        id: confirmDeleteDialog
        onConfirmed: routine.deleteTask(root.pendingDeleteTask)
    }
}
