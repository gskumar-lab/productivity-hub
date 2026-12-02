import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Style.js" as Style

Item {
    id: root

    property bool activeTab: false
    property string logSource: "hub" // "hub" or "sync"
    property string manualTopic: "hub"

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
                Layout.preferredWidth: Math.max(Style.dp(420), parent.width * 0.48)
                Layout.fillHeight: true
                clip: true

                ColumnLayout {
                    width: parent.width - Style.padSM()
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

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: Style.padSM()
                                Field {
                                    id: dataFolderInput
                                    Layout.fillWidth: true
                                    text: paths.suiteRoot
                                    onAccepted: applyFolderBtn.clicked()
                                }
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

                            Text {
                                Layout.fillWidth: true
                                text: gitSync.statusText
                                color: gitSync.conflict ? theme.red : theme.muted
                                font.pixelSize: Style.fs(13)
                                wrapMode: Text.WordWrap
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: Style.padSM()
                                Field {
                                    id: remoteField
                                    Layout.fillWidth: true
                                    text: gitSync.remoteUrl
                                    placeholderText: qsTr("Git Remote URL (e.g. git@github.com:user/repo.git)")
                                }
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

                            // Interactive Conflict Resolution Bar
                            RowLayout {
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

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: Style.padSM()
                                AccentButton {
                                    text: qsTr("Run Master Check")
                                    onClicked: hub.runMasterCheck(false)
                                }
                                ChoiceButton {
                                    text: hub.masterCronEnabled ? qsTr("Master Cron: ON") : qsTr("Master Cron: OFF")
                                    active: hub.masterCronEnabled
                                    onClicked: hub.toggleMasterCron()
                                }
                            }
                        }
                    }
                }
            }

            // Right Column: Logs & Module Manuals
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

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Style.padSM()

                        ChoiceButton { text: qsTr("Hub Log"); active: root.logSource === "hub"; onClicked: root.logSource = "hub" }
                        ChoiceButton { text: qsTr("Sync Log"); active: root.logSource === "sync"; onClicked: root.logSource = "sync" }
                        ChoiceButton { text: qsTr("Manuals"); active: root.logSource === "manuals"; onClicked: root.logSource = "manuals" }

                        Item { Layout.fillWidth: true }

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
                                onClicked: root.manualTopic = modelData.id
                                Chip { id: mChip; text: modelData.label; active: root.manualTopic === modelData.id }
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
