import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Style.js" as Style

Item {
    id: root

    property bool activeTab: false
    property string logSource: "hub" // "hub" or "sync"
    property string manualTopic: "hub"

    signal openOverviewRequested()

    Connections {
        target: paths
        function onPathsChanged() {
            dataFolderInput.text = paths.suiteRoot;
        }
    }

    Connections {
        target: gitSync
        function onStateChanged() {
            if (!remoteField.activeFocus)
                remoteField.text = gitSync.remoteUrl;
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: Style.padBase()

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: Style.padBase()

            // Left Column: Data Folder, Git Sync & Master Options
            ScrollView {
                id: settingsScroll
                Layout.preferredWidth: Math.min(Style.dp(460), root.width * 0.48)
                Layout.fillHeight: true
                clip: true

                ColumnLayout {
                    width: settingsScroll.availableWidth
                    spacing: Style.padBase()

                    // Data Folder Setting Card
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: folderCol.implicitHeight + Style.padBase() * 2
                        color: theme.cardBackground
                        radius: Math.min(8, theme.radius)
                        border.color: theme.border
                        border.width: 1

                        ColumnLayout {
                            id: folderCol
                            anchors.fill: parent
                            anchors.margins: Style.padBase()
                            spacing: Style.padSM()

                            Text {
                                text: qsTr("Data Folder")
                                color: theme.foreground
                                font.pixelSize: Style.fs(16)
                                font.bold: true
                            }
                            Text {
                                Layout.fillWidth: true
                                text: qsTr("Stores your notes, routine logs, tasks, checklists, presets, and reminders. Changes reload live.")
                                color: theme.muted
                                font.pixelSize: Style.fs(12)
                                wrapMode: Text.WordWrap
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: Style.padSM()
                                Field {
                                    id: dataFolderInput
                                    Layout.fillWidth: true
                                    text: paths.suiteRoot
                                    onAccepted: applyFolderBtn.clicked()
                                }
                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: Style.padSM()
                                    Item { Layout.fillWidth: true }
                                    FlatButton {
                                        text: qsTr("Browse...")
                                        onClicked: hub.browseDataFolder()
                                    }
                                    AccentButton {
                                        id: applyFolderBtn
                                        text: qsTr("Apply")
                                        onClicked: hub.applyDataFolder(dataFolderInput.text)
                                    }
                                }
                            }
                        }
                    }

                    // Git Sync Card
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: syncCol.implicitHeight + Style.padBase() * 2
                        color: theme.cardBackground
                        radius: Math.min(8, theme.radius)
                        border.color: gitSync.conflict ? theme.red : theme.border
                        border.width: 1

                        ColumnLayout {
                            id: syncCol
                            anchors.fill: parent
                            anchors.margins: Style.padBase()
                            spacing: Style.padSM()

                            RowLayout {
                                Layout.fillWidth: true
                                Text {
                                    text: qsTr("Git Cloud Sync")
                                    color: theme.foreground
                                    font.pixelSize: Style.fs(16)
                                    font.bold: true
                                    Layout.fillWidth: true
                                }
                                ChoiceButton {
                                    text: paths.autosyncEnabled ? qsTr("Autosync: ON") : qsTr("Autosync: OFF")
                                    active: paths.autosyncEnabled
                                    onClicked: paths.toggleAutosync()
                                }
                            }

                            Flow {
                                visible: paths.autosyncEnabled
                                Layout.fillWidth: true
                                spacing: Style.padMD()

                                RowLayout {
                                    spacing: Style.padXS()
                                    height: Style.dp(38)

                                    Rectangle {
                                        width: Style.dp(20)
                                        height: Style.dp(20)
                                        radius: Math.min(4, theme.radius)
                                        color: settings && settings.autosyncOnStartupAndClose ? theme.accent : "transparent"
                                        border.width: startupCheckFocus.activeFocus ? 2 : 1
                                        border.color: startupCheckFocus.activeFocus ? theme.foreground
                                                    : (settings && settings.autosyncOnStartupAndClose ? theme.accent : theme.border)

                                        Text {
                                            anchors.centerIn: parent
                                            visible: settings && settings.autosyncOnStartupAndClose
                                            text: "✔"
                                            color: theme.accentForeground
                                            font.pixelSize: Style.fs(12)
                                            font.bold: true
                                        }

                                        MouseArea {
                                            id: startupCheckFocus
                                            anchors.fill: parent
                                            cursorShape: Qt.PointingHandCursor
                                            activeFocusOnTab: true
                                            onClicked: {
                                                if (settings)
                                                    settings.autosyncOnStartupAndClose = !settings.autosyncOnStartupAndClose;
                                            }
                                            Keys.onSpacePressed: clicked(null)
                                            Keys.onReturnPressed: clicked(null)
                                        }
                                    }

                                    Text {
                                        text: qsTr("Sync on startup & close")
                                        color: theme.foreground
                                        font.pixelSize: Style.fs(13)

                                        MouseArea {
                                            anchors.fill: parent
                                            cursorShape: Qt.PointingHandCursor
                                            onClicked: {
                                                if (settings)
                                                    settings.autosyncOnStartupAndClose = !settings.autosyncOnStartupAndClose;
                                            }
                                        }
                                    }
                                }

                                RowLayout {
                                    spacing: Style.padXS()
                                    height: Style.dp(38)

                                    Text {
                                        text: qsTr("Interval:")
                                        color: theme.muted
                                        font.pixelSize: Style.fs(13)
                                        Layout.alignment: Qt.AlignVCenter
                                    }

                                    ThemedComboBox {
                                        id: syncIntervalCombo
                                        width: Style.dp(132)
                                        Layout.alignment: Qt.AlignVCenter
                                        textRole: "label"
                                        valueRole: "mins"
                                        model: [
                                            { mins: 0, label: qsTr("Off") },
                                            { mins: 1, label: qsTr("1 min") },
                                            { mins: 2, label: qsTr("2 min") },
                                            { mins: 5, label: qsTr("5 min") },
                                            { mins: 10, label: qsTr("10 min") },
                                            { mins: 15, label: qsTr("15 min") },
                                            { mins: 30, label: qsTr("30 min") },
                                            { mins: 45, label: qsTr("45 min") },
                                            { mins: 60, label: qsTr("1 hour") },
                                            { mins: 90, label: qsTr("1.5 hours") },
                                            { mins: 120, label: qsTr("2 hours") }
                                        ]
                                        currentIndex: {
                                            var target = settings ? settings.autosyncIntervalMinutes : 0;
                                            for (var i = 0; i < model.length; ++i) {
                                                if (model[i].mins === target)
                                                    return i;
                                            }
                                            return 0;
                                        }
                                        onActivated: {
                                            if (settings)
                                                settings.autosyncIntervalMinutes = currentValue;
                                        }
                                    }
                                }
                            }

                            Text {
                                Layout.fillWidth: true
                                text: gitSync.statusText
                                color: gitSync.conflict ? theme.red : theme.muted
                                font.pixelSize: Style.fs(13)
                                wrapMode: Text.WordWrap
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: Style.padSM()
                                Field {
                                    id: remoteField
                                    Layout.fillWidth: true
                                    text: gitSync.remoteUrl
                                    placeholderText: qsTr("Git Remote URL (e.g. git@github.com:user/repo.git)")
                                    onAccepted: gitSync.setRemoteUrl(remoteField.text, false)
                                }
                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: Style.padSM()
                                    Item { Layout.fillWidth: true }
                                    FlatButton {
                                        text: qsTr("Set Remote")
                                        onClicked: gitSync.setRemoteUrl(remoteField.text, false)
                                    }
                                    AccentButton {
                                        text: gitSync.syncing ? qsTr("Syncing...") : qsTr("Force Sync")
                                        enabled: !gitSync.syncing
                                        onClicked: {
                                            if (remoteField.text.trim() !== "" && remoteField.text.trim() !== gitSync.remoteUrl)
                                                gitSync.setRemoteUrl(remoteField.text, true);
                                            else
                                                gitSync.sync(true);
                                        }
                                    }
                                }
                            }

                            // Interactive Conflict Resolution Bar
                            Flow {
                                visible: gitSync.conflict
                                Layout.fillWidth: true
                                spacing: Style.padSM()

                                AccentButton {
                                    text: qsTr("Keep Local")
                                    onClicked: gitSync.resolveConflict(0)
                                }
                                ChoiceButton {
                                    text: qsTr("Use Remote")
                                    onClicked: gitSync.resolveConflict(1)
                                }
                                FlatButton {
                                    text: qsTr("Abort")
                                    danger: true
                                    onClicked: gitSync.resolveConflict(2)
                                }
                            }
                        }
                    }

                    // Window & Tray Card
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: trayCol.implicitHeight + Style.padBase() * 2
                        color: theme.cardBackground
                        radius: Math.min(8, theme.radius)
                        border.color: theme.border
                        border.width: 1

                        ColumnLayout {
                            id: trayCol
                            anchors.fill: parent
                            anchors.margins: Style.padBase()
                            spacing: Style.padSM()

                            Text {
                                text: qsTr("Startup, Window & System Tray")
                                color: theme.foreground
                                font.pixelSize: Style.fs(16)
                                font.bold: true
                            }

                            Flow {
                                Layout.fillWidth: true
                                spacing: Style.padSM()

                                RowLayout {
                                    spacing: Style.padXS()
                                    height: Style.dp(36)

                                    Rectangle {
                                        width: Style.dp(20)
                                        height: Style.dp(20)
                                        radius: Math.min(4, theme.radius)
                                        color: settings && settings.showOverviewOnStartup ? theme.accent : "transparent"
                                        border.width: overviewCheckFocus.activeFocus ? 2 : 1
                                        border.color: overviewCheckFocus.activeFocus ? theme.foreground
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
                                            id: overviewCheckFocus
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
                                        text: qsTr("Show Overview / Dashboard on startup")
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

                                FlatButton {
                                    text: qsTr("Open Overview")
                                    implicitHeight: Style.dp(36)
                                    onClicked: root.openOverviewRequested()
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: Style.padSM()

                                ChoiceButton {
                                    implicitHeight: Style.dp(36)
                                    text: settings && settings.minimizeToTray
                                          ? qsTr("Minimize to Tray on Close: ON")
                                          : qsTr("Minimize to Tray on Close: OFF")
                                    active: settings && settings.minimizeToTray
                                    enabled: trayAvailable
                                    onClicked: {
                                        if (settings)
                                            settings.minimizeToTray = !settings.minimizeToTray;
                                    }
                                }

                                Text {
                                    Layout.fillWidth: true
                                    text: trayAvailable
                                          ? qsTr("Closing the window hides it to the system tray; press 'Q' to quit.")
                                          : qsTr("System tray is not available in this desktop session.")
                                    color: theme.muted
                                    font.pixelSize: Style.fs(12)
                                    wrapMode: Text.WordWrap
                                }
                            }
                        }
                    }
                }
            }

            // Right Column: Automation, Dependencies, Logs & Manuals
            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: Style.padBase()

                // Master Reminders & Cron Card
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: cronCol.implicitHeight + Style.padBase() * 2
                    color: theme.cardBackground
                    radius: Math.min(8, theme.radius)
                    border.color: theme.border
                    border.width: 1

                    ColumnLayout {
                        id: cronCol
                        anchors.fill: parent
                        anchors.margins: Style.padBase()
                        spacing: Style.padSM()

                        Text {
                            text: qsTr("Master Notifications & Cron")
                            color: theme.foreground
                            font.pixelSize: Style.fs(16)
                            font.bold: true
                        }

                        Flow {
                            Layout.fillWidth: true
                            spacing: Style.padSM()
                            AccentButton {
                                text: qsTr("Run Master Check")
                                onClicked: hub.runMasterCheck(false)
                            }
                            FlatButton {
                                text: qsTr("Test Notification")
                                onClicked: hub.sendTestNotification()
                            }
                            ChoiceButton {
                                implicitHeight: Style.dp(36)
                                text: settings.soundEnabled ? qsTr("Sound: ON") : qsTr("Sound: Muted")
                                active: settings.soundEnabled
                                onClicked: settings.soundEnabled = !settings.soundEnabled
                            }
                            ThemedComboBox {
                                id: cronSchedCombo
                                Layout.preferredWidth: Style.dp(120)
                                implicitHeight: Style.dp(36)
                                enabled: !hub.masterCronEnabled
                                textRole: "label"
                                valueRole: "value"
                                model: [
                                    { value: "4h", label: qsTr("Every 4h") },
                                    { value: "2h", label: qsTr("Every 2h") },
                                    { value: "1h", label: qsTr("Hourly") },
                                    { value: "daily", label: qsTr("Daily 09:00") }
                                ]
                            }
                            ChoiceButton {
                                implicitHeight: Style.dp(36)
                                text: hub.masterCronEnabled ? qsTr("Master Cron: ON") : qsTr("Master Cron: OFF")
                                active: hub.masterCronEnabled
                                onClicked: hub.toggleMasterCron(cronSchedCombo.currentValue)
                            }
                        }
                    }
                }

                // System Dependencies Card
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: depsCol.implicitHeight + Style.padBase() * 2
                    color: theme.cardBackground
                    radius: Math.min(8, theme.radius)
                    border.color: theme.border
                    border.width: 1

                    ColumnLayout {
                        id: depsCol
                        anchors.fill: parent
                        anchors.margins: Style.padBase()
                        spacing: Style.padSM()

                        RowLayout {
                            Layout.fillWidth: true
                            Text {
                                text: qsTr("System Dependencies")
                                color: theme.foreground
                                font.pixelSize: Style.fs(16)
                                font.bold: true
                                Layout.fillWidth: true
                            }
                            FlatButton {
                                text: qsTr("Re-check")
                                implicitHeight: Style.dp(30)
                                onClicked: hub.refreshDependencies()
                            }
                            AccentButton {
                                text: qsTr("Install Missing")
                                implicitHeight: Style.dp(30)
                                onClicked: hub.installDependencies()
                            }
                        }

                        Flow {
                            Layout.fillWidth: true
                            spacing: Style.padSM()

                            Repeater {
                                model: hub.dependencies
                                delegate: RowLayout {
                                    spacing: Style.padXS()
                                    Chip {
                                        text: modelData.name + ": " + (modelData.available ? qsTr("OK")
                                            : modelData.required ? qsTr("Missing")
                                            : qsTr("Opt"))
                                        badgeColor: modelData.available ? theme.green
                                                  : modelData.required ? theme.red
                                                  : theme.yellow
                                    }
                                }
                            }
                        }

                        Text {
                            Layout.fillWidth: true
                            text: qsTr("Run './bin/check-deps --install' or click Install Missing.")
                            color: theme.muted
                            font.pixelSize: Style.fs(11)
                            wrapMode: Text.WordWrap
                        }
                    }
                }

                // Logs & Module Manuals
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

                    Flow {
                        Layout.fillWidth: true
                        spacing: Style.padSM()

                        ChoiceButton { text: qsTr("Hub Log"); active: root.logSource === "hub"; onClicked: root.logSource = "hub" }
                        ChoiceButton { text: qsTr("Sync Log"); active: root.logSource === "sync"; onClicked: root.logSource = "sync" }
                        ChoiceButton { text: qsTr("Manuals"); active: root.logSource === "manuals"; onClicked: root.logSource = "manuals" }

                        FlatButton {
                            visible: root.logSource !== "manuals"
                            text: qsTr("Refresh")
                            onClicked: hub.refreshLogs()
                        }
                    }

                    Flow {
                        visible: root.logSource === "manuals"
                        Layout.fillWidth: true
                        spacing: Style.padXS()
                        Repeater {
                            model: [
                                { id: "hub", label: qsTr("Hub") },
                                { id: "notes", label: qsTr("Notes") },
                                { id: "timers", label: qsTr("Timers") },
                                { id: "routine", label: qsTr("Routine") },
                                { id: "tasks", label: qsTr("Tasks") },
                                { id: "reminders", label: qsTr("Reminders") },
                                { id: "notify", label: qsTr("Notify") }
                            ]
                            delegate: MouseArea {
                                implicitWidth: mChip.implicitWidth
                                implicitHeight: mChip.implicitHeight
                                cursorShape: Qt.PointingHandCursor
                                activeFocusOnTab: true
                                onClicked: root.manualTopic = modelData.id
                                Keys.onReturnPressed: root.manualTopic = modelData.id
                                Keys.onSpacePressed: root.manualTopic = modelData.id
                                Chip { id: mChip; text: modelData.label; active: root.manualTopic === modelData.id; focused: parent.activeFocus }
                            }
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        color: theme.darkerBackground
                        radius: Math.min(4, theme.radius)
                        border.color: theme.border
                        border.width: 1

                        Flickable {
                            anchors.fill: parent
                            anchors.margins: Style.padMD()
                            contentWidth: width
                            contentHeight: logTextItem.implicitHeight
                            clip: true

                            Text {
                                id: logTextItem
                                width: parent.width
                                text: root.logSource === "manuals" ? hub.manualText(root.manualTopic)
                                    : root.logSource === "sync" ? (hub.syncLogText !== "" ? hub.syncLogText : qsTr("No sync log entries yet."))
                                    : (hub.hubLogText !== "" ? hub.hubLogText : qsTr("No hub log entries yet."))
                                color: theme.foreground
                                font.pixelSize: Style.fs(12)
                                wrapMode: Text.WordWrap
                            }
                        }
                    }
                }
                }
            }
        }
    }
}
