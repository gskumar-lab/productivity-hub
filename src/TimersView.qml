import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Style.js" as Style

Item {
    id: root

    property bool activeTab: false
    property string pendingDeletePreset: ""
    property int pendingStopId: -1
    readonly property bool modalOpen: confirmDeletePresetDlg.visible || confirmStopTimerDlg.visible

    ColumnLayout {
        anchors.fill: parent
        spacing: Style.padBase()

        // Quick-Start Launcher Card
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: launchCol.implicitHeight + Style.padBase() * 2
            color: theme.cardBackground
            radius: Math.min(8, theme.radius)
            border.color: theme.border
            border.width: 1

            ColumnLayout {
                id: launchCol
                anchors.fill: parent
                anchors.margins: Style.padBase()
                spacing: Style.padMD()

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Style.padSM()

                    Text {
                        text: qsTr("Timers, Stopwatch & Pomodoro")
                        color: theme.foreground
                        font.pixelSize: Style.fs(18)
                        font.bold: true
                        Layout.fillWidth: true
                    }

                    ChoiceButton {
                        text: qsTr("Auto-next")
                        active: timers.autoAdvancePomodoro
                        onClicked: timers.autoAdvancePomodoro = !timers.autoAdvancePomodoro
                    }

                    AccentButton {
                        text: qsTr("Pomodoro (25/5)")
                        onClicked: timers.startPomodoro("25m", "5m")
                    }

                    FlatButton {
                        text: qsTr("Stopwatch")
                        onClicked: timers.startStopwatch()
                    }
                }

                Flow {
                    id: quickStartFlow
                    Layout.fillWidth: true
                    spacing: Style.padSM()

                    Field {
                        id: countdownInput
                        width: Style.dp(220)
                        placeholderText: qsTr("Duration (e.g. 10m, 1h30m, 45s)")
                        onAccepted: startCountdownBtn.clicked()
                    }
                    Field {
                        id: countdownLabelInput
                        width: Math.max(Style.dp(150), quickStartFlow.width - Style.dp(220 + 160 + 380))
                        placeholderText: qsTr("Optional label")
                        onAccepted: startCountdownBtn.clicked()
                    }
                    AccentButton {
                        id: startCountdownBtn
                        text: qsTr("Start Countdown")
                        onClicked: {
                            if (timers.startCountdown(countdownInput.text, countdownLabelInput.text) > 0) {
                                countdownInput.text = "";
                                countdownLabelInput.text = "";
                            }
                        }
                    }

                    Rectangle { width: 1; height: Style.dp(28); color: theme.border }

                    Field {
                        id: pomoWorkInput
                        width: Style.dp(90)
                        text: "25m"
                        placeholderText: qsTr("Work")
                        onAccepted: pomoBreakInput.forceActiveFocus()
                    }
                    Field {
                        id: pomoBreakInput
                        width: Style.dp(90)
                        text: "5m"
                        placeholderText: qsTr("Break")
                        onAccepted: customPomoBtn.clicked()
                    }
                    FlatButton {
                        id: customPomoBtn
                        text: qsTr("Custom Pomodoro")
                        onClicked: timers.startPomodoro(pomoWorkInput.text, pomoBreakInput.text)
                    }
                }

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
                        model: ["1m", "5m", "10m", "15m", "30m", "1h"]
                        delegate: Chip {
                            text: modelData
                            focused: timerChipMouse.activeFocus
                            MouseArea {
                                id: timerChipMouse
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                activeFocusOnTab: true
                                onClicked: {
                                    timers.startCountdown(modelData, countdownLabelInput.text);
                                    countdownLabelInput.text = "";
                                }
                                Keys.onReturnPressed: clicked(null)
                                Keys.onSpacePressed: clicked(null)
                            }
                        }
                    }
                }
            }
        }

        // Main Split: Active Timers (Left) + Presets Manager (Right)
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: Style.padBase()

            // Left Column: Active Timers + Recent Timers
            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: Style.padBase()

                // Active Timers List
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
                            text: qsTr("Active Timers (%1)").arg(timers.activeTimers.length)
                            color: theme.foreground
                            font.pixelSize: Style.fs(15)
                            font.bold: true
                        }

                        ListView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: Style.padSM()
                        model: timers.activeTimers
                        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                        delegate: Rectangle {
                            readonly property var live: (timers.tick >= 0) ? (timers.timerLive(modelData.id) || modelData) : modelData
                            width: ListView.view.width - Style.dp(8)
                            implicitHeight: timerCardCol.implicitHeight + Style.padBase() * 2
                            radius: Math.min(6, theme.radius)
                            color: theme.darkerBackground
                            border.color: live.urgent ? theme.red
                                        : live.paused ? theme.yellow
                                        : theme.border
                            border.width: 1

                            ColumnLayout {
                                id: timerCardCol
                                anchors.fill: parent
                                anchors.margins: Style.padBase()
                                spacing: Style.padSM()

                                RowLayout {
                                    Layout.fillWidth: true
                                    Text {
                                        text: modelData.label
                                        color: theme.foreground
                                        font.pixelSize: Style.fs(15)
                                        font.bold: true
                                        elide: Text.ElideRight
                                        Layout.fillWidth: true
                                    }
                                    Chip {
                                        visible: live.paused || live.finished || live.urgent
                                        text: live.finished ? qsTr("DONE")
                                            : live.paused ? qsTr("PAUSED")
                                            : qsTr("< 10s")
                                        active: live.urgent
                                    }
                                }

                                Text {
                                    text: live.timeText || modelData.timeText
                                    color: live.urgent ? theme.red
                                         : live.paused ? theme.yellow
                                         : theme.accent
                                    font.pixelSize: Style.fs(32)
                                    font.bold: true
                                }

                                Rectangle {
                                    visible: modelData.kind !== "stopwatch"
                                    Layout.fillWidth: true
                                    height: Style.dp(8)
                                    radius: Math.min(4, theme.radius)
                                    color: theme.cardBackground
                                    border.color: theme.border
                                    border.width: 1

                                    Rectangle {
                                        width: parent.width * (live.progress !== undefined ? live.progress : modelData.progress)
                                        height: parent.height
                                        radius: parent.radius
                                        color: live.urgent ? theme.red : theme.green
                                    }
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: Style.padSM()

                                    FlatButton {
                                        visible: !modelData.finished && modelData.phase !== "await_break" && modelData.phase !== "await_work"
                                        text: modelData.paused ? qsTr("Resume") : qsTr("Pause")
                                        onClicked: timers.togglePause(modelData.id)
                                    }

                                    AccentButton {
                                        visible: modelData.kind === "pomodoro" && (modelData.phase === "await_break" || modelData.phase === "await_work")
                                        text: modelData.phase === "await_break" ? qsTr("Start Break") : qsTr("Next Cycle")
                                        onClicked: timers.advancePomodoro(modelData.id)
                                    }

                                    FlatButton {
                                        visible: modelData.kind === "stopwatch" && !modelData.finished
                                        text: qsTr("Lap")
                                        onClicked: timers.lapStopwatch(modelData.id)
                                    }

                                    FlatButton {
                                        visible: modelData.kind !== "stopwatch"
                                        text: qsTr("+1m")
                                        onClicked: timers.extendTimer(modelData.id, 60)
                                    }

                                    FlatButton {
                                        visible: modelData.kind !== "stopwatch"
                                        text: qsTr("+5m")
                                        onClicked: timers.extendTimer(modelData.id, 300)
                                    }

                                    FlatButton {
                                        visible: !modelData.finished
                                        text: modelData.kind === "stopwatch" ? qsTr("Stop") : qsTr("Skip")
                                        onClicked: timers.skipTimer(modelData.id)
                                    }

                                    FlatButton {
                                        text: qsTr("Reset")
                                        onClicked: timers.resetTimer(modelData.id)
                                    }

                                    Item { Layout.fillWidth: true }

                                    FlatButton {
                                        text: qsTr("Close")
                                        danger: true
                                        onClicked: {
                                            root.pendingStopId = modelData.id;
                                            confirmStopTimerDlg.ask(
                                                qsTr("Stop Timer"),
                                                qsTr("Stop active timer '%1'?").arg(modelData.label),
                                                qsTr("Stop Timer"),
                                                true
                                            );
                                        }
                                    }
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    visible: modelData.laps && modelData.laps.length > 0
                                    spacing: Style.padSM()

                                    Text {
                                        Layout.fillWidth: true
                                        text: {
                                            var laps = modelData.laps || [];
                                            var shown = laps.slice(0, 6).join("  ·  ");
                                            return laps.length > 6
                                                ? qsTr("Laps (%1): %2  (+%3 more)").arg(laps.length).arg(shown).arg(laps.length - 6)
                                                : qsTr("Laps (%1): %2").arg(laps.length).arg(shown);
                                        }
                                        color: theme.muted
                                        font.pixelSize: Style.fs(12)
                                        wrapMode: Text.WordWrap
                                    }

                                    FlatButton {
                                        text: qsTr("Copy Laps")
                                        implicitHeight: Style.dp(26)
                                        onClicked: timers.copyLaps(modelData.id)
                                    }
                                }
                            }
                        }

                        Text {
                            anchors.centerIn: parent
                            width: parent.width - Style.padMD() * 2
                            wrapMode: Text.WordWrap
                            horizontalAlignment: Text.AlignHCenter
                            visible: timers.activeTimers.length === 0
                            text: qsTr("No active timers. Start a countdown, stopwatch, Pomodoro, or preset.")
                            color: theme.muted
                            font.pixelSize: Style.fs(14)
                        }
                    }
                }
            }

            // Recent Finished Timers
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: Style.dp(170)
                visible: timers.recentTimers.length > 0
                color: theme.cardBackground
                radius: Math.min(8, theme.radius)
                border.color: theme.border
                border.width: 1

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: Style.padBase()
                    spacing: Style.padXS()

                    RowLayout {
                        Layout.fillWidth: true
                        Text {
                            text: qsTr("Recent Timers (%1)").arg(timers.recentTimers.length)
                            color: theme.foreground
                            font.pixelSize: Style.fs(14)
                            font.bold: true
                            Layout.fillWidth: true
                        }
                        FlatButton {
                            text: qsTr("Clear")
                            implicitHeight: Style.dp(28)
                            onClicked: timers.clearFinished()
                        }
                    }

                    ListView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: Style.padXS()
                        model: timers.recentTimers
                        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                        delegate: Rectangle {
                            width: ListView.view.width - Style.dp(8)
                            implicitHeight: recTimerRow.implicitHeight + Style.padXS() * 2
                            radius: Math.min(4, theme.radius)
                            color: theme.darkerBackground
                            border.color: theme.border
                            border.width: 1

                            RowLayout {
                                id: recTimerRow
                                anchors.fill: parent
                                anchors.leftMargin: Style.padSM()
                                anchors.rightMargin: Style.padSM()
                                anchors.topMargin: Style.padXS()
                                anchors.bottomMargin: Style.padXS()
                                spacing: Style.padSM()

                                Chip {
                                    text: qsTr("DONE")
                                    badgeColor: theme.green
                                }

                                Text {
                                    visible: (modelData.finishedAtText || "") !== ""
                                    text: modelData.finishedAtText || ""
                                    color: theme.muted
                                    font.pixelSize: Style.fs(12)
                                }

                                Text {
                                    Layout.fillWidth: true
                                    text: modelData.label + (modelData.kind === "stopwatch" ? (" (" + modelData.timeText + ")") : "")
                                    color: theme.foreground
                                    font.pixelSize: Style.fs(13)
                                    elide: Text.ElideRight
                                }

                                FlatButton {
                                    text: qsTr("Re-run")
                                    implicitHeight: Style.dp(26)
                                    onClicked: timers.resetTimer(modelData.id)
                                }

                                FlatButton {
                                    text: qsTr("Remove")
                                    danger: true
                                    implicitHeight: Style.dp(26)
                                    onClicked: timers.stopTimer(modelData.id)
                                }
                            }
                        }
                    }
                }
            }
            }

            // Presets Manager
            Rectangle {
                Layout.preferredWidth: Math.min(Style.dp(320), root.width * 0.36)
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
                        text: qsTr("Saved Presets")
                        color: theme.foreground
                        font.pixelSize: Style.fs(15)
                        font.bold: true
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Style.padXS()
                        Field {
                            id: presetNameField
                            Layout.fillWidth: true
                            placeholderText: qsTr("Name")
                            onAccepted: presetDurField.forceActiveFocus()
                        }
                        Field {
                            id: presetDurField
                            Layout.preferredWidth: Style.dp(84)
                            placeholderText: qsTr("15m")
                            onAccepted: addPresetBtn.clicked()
                        }
                        AccentButton {
                            id: addPresetBtn
                            text: qsTr("Save")
                            onClicked: {
                                if (timers.createPreset(presetNameField.text, presetDurField.text)) {
                                    presetNameField.text = "";
                                    presetDurField.text = "";
                                }
                            }
                        }
                    }

                    ListView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: Style.padXS()
                        model: timers.presets

                        delegate: Rectangle {
                            width: ListView.view.width
                            implicitHeight: presetRow.implicitHeight + Style.padXS() * 2
                            radius: Math.min(4, theme.radius)
                            color: theme.darkerBackground
                            border.color: theme.border
                            border.width: 1

                            RowLayout {
                                id: presetRow
                                anchors.fill: parent
                                anchors.leftMargin: Style.padSM()
                                anchors.rightMargin: Style.padSM()
                                anchors.topMargin: Style.padXS()
                                anchors.bottomMargin: Style.padXS()
                                spacing: Style.padXS()

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 0
                                    Text {
                                        Layout.fillWidth: true
                                        text: modelData.name
                                        color: theme.foreground
                                        font.pixelSize: Style.fs(13)
                                        font.bold: true
                                        elide: Text.ElideRight
                                    }
                                    Text {
                                        Layout.fillWidth: true
                                        text: modelData.formatted
                                        color: theme.muted
                                        font.pixelSize: Style.fs(11)
                                    }
                                }

                                AccentButton {
                                    text: qsTr("Run")
                                    implicitHeight: Style.dp(28)
                                    onClicked: timers.startPreset(modelData.name)
                                }

                                FlatButton {
                                    text: "×"
                                    danger: true
                                    Accessible.name: qsTr("Delete preset")
                                    implicitWidth: Style.dp(28)
                                    implicitHeight: Style.dp(28)
                                    onClicked: {
                                        root.pendingDeletePreset = modelData.name;
                                        confirmDeletePresetDlg.ask(
                                            qsTr("Delete Preset"),
                                            qsTr("Delete timer preset '%1'?").arg(modelData.name),
                                            qsTr("Delete"),
                                            true
                                        );
                                    }
                                }
                            }
                        }

                        Text {
                            anchors.centerIn: parent
                            width: parent.width - Style.padMD() * 2
                            wrapMode: Text.WordWrap
                            horizontalAlignment: Text.AlignHCenter
                            visible: timers.presets.length === 0
                            text: qsTr("No saved presets yet.")
                            color: theme.muted
                            font.pixelSize: Style.fs(12)
                        }
                    }
                }
            }
        }
    }

    ConfirmDialog {
        id: confirmDeletePresetDlg
        onConfirmed: timers.deletePreset(root.pendingDeletePreset)
    }

    ConfirmDialog {
        id: confirmStopTimerDlg
        onConfirmed: timers.stopTimer(root.pendingStopId)
    }
}
