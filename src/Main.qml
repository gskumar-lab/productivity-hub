import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import "Style.js" as Style

ApplicationWindow {
    id: root
    width: 1140
    height: 760
    minimumWidth: 820
    minimumHeight: 540
    visible: true
    title: qsTr("Productivity Hub")
    color: theme.darkerBackground

    Material.theme: theme.isDark ? Material.Dark : Material.Light
    Material.accent: theme.accent
    Material.primary: theme.accent
    Material.foreground: theme.foreground
    Material.background: theme.panel

    property bool helpVisible: false
    property int currentTab: settings ? settings.activeTab : 0

    readonly property bool textInputFocused: {
        var item = root.activeFocusItem;
        return item instanceof TextInput || item instanceof TextEdit;
    }
    readonly property bool shortcutBlocked: textInputFocused || helpVisible || confirmDialog.visible

    function switchTab(index) {
        currentTab = index;
        if (settings)
            settings.activeTab = index;
    }

    Shortcut {
        sequence: "?"
        context: Qt.ApplicationShortcut
        enabled: !root.textInputFocused && !confirmDialog.visible
        onActivated: root.helpVisible = !root.helpVisible
    }

    Shortcut {
        sequence: "Q"
        context: Qt.ApplicationShortcut
        enabled: !root.shortcutBlocked
        onActivated: Qt.quit()
    }

    Shortcut {
        sequence: "1"
        context: Qt.ApplicationShortcut
        enabled: !root.shortcutBlocked
        onActivated: root.switchTab(0)
    }

    Shortcut {
        sequence: "2"
        context: Qt.ApplicationShortcut
        enabled: !root.shortcutBlocked
        onActivated: root.switchTab(1)
    }

    Shortcut {
        sequence: "3"
        context: Qt.ApplicationShortcut
        enabled: !root.shortcutBlocked
        onActivated: root.switchTab(2)
    }

    Shortcut {
        sequence: "4"
        context: Qt.ApplicationShortcut
        enabled: !root.shortcutBlocked
        onActivated: root.switchTab(3)
    }

    Shortcut {
        sequence: "5"
        context: Qt.ApplicationShortcut
        enabled: !root.shortcutBlocked
        onActivated: root.switchTab(4)
    }

    Shortcut {
        sequence: "6"
        context: Qt.ApplicationShortcut
        enabled: !root.shortcutBlocked
        onActivated: root.switchTab(5)
    }

    Shortcut {
        sequence: "Ctrl++"
        context: Qt.ApplicationShortcut
        onActivated: {
            theme.increaseFont();
            toast.show(qsTr("UI Text Size: %1%").arg(theme.fontScalePercent));
        }
    }

    Shortcut {
        sequence: "Ctrl+="
        context: Qt.ApplicationShortcut
        onActivated: {
            theme.increaseFont();
            toast.show(qsTr("UI Text Size: %1%").arg(theme.fontScalePercent));
        }
    }

    Shortcut {
        sequence: "Ctrl+-"
        context: Qt.ApplicationShortcut
        onActivated: {
            theme.decreaseFont();
            toast.show(qsTr("UI Text Size: %1%").arg(theme.fontScalePercent));
        }
    }

    Shortcut {
        sequence: "Ctrl+0"
        context: Qt.ApplicationShortcut
        onActivated: {
            theme.resetFont();
            toast.show(qsTr("UI Text Size reset: 100%"));
        }
    }

    Item {
        id: rtlRoot
        anchors.fill: parent
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true

        ColumnLayout {
            anchors.fill: parent
            spacing: 0

            // Top workspace bar
            Rectangle {
                Layout.fillWidth: true
                height: Style.dp(56)
                color: theme.darkBackground
                border.color: theme.border
                border.width: 1

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: Style.padLG()
                    anchors.rightMargin: Style.padLG()
                    spacing: Style.padSM()

                    Text {
                        text: qsTr("Productivity Hub")
                        color: theme.foreground
                        font.pixelSize: Style.fs(16)
                        font.bold: true
                        Layout.rightMargin: Style.padMD()
                    }

                    Repeater {
                        model: [
                            qsTr("1 Notes"),
                            qsTr("2 Routine"),
                            qsTr("3 Tasks"),
                            qsTr("4 Timers"),
                            qsTr("5 Reminders"),
                            qsTr("6 Settings")
                        ]

                        delegate: ChoiceButton {
                            text: modelData
                            active: root.currentTab === index
                            onClicked: root.switchTab(index)
                        }
                    }

                    Item { Layout.fillWidth: true }

                    FlatButton {
                        text: "?"
                        Accessible.name: qsTr("Keyboard shortcuts")
                        implicitWidth: Style.dp(34)
                        onClicked: root.helpVisible = !root.helpVisible
                    }
                }
            }

            // Active workspace placeholder (populated in Phases 2–4)
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: theme.darkerBackground

                StackLayout {
                    anchors.fill: parent
                    anchors.margins: Style.padLG()
                    currentIndex: root.currentTab

                    Repeater {
                        model: [
                            { title: qsTr("Notes & Quick Notes"), desc: qsTr("Markdown vault, full-text search, #tags, and quick-notes.txt.") },
                            { title: qsTr("Daily Routine"), desc: qsTr("Daily habit rollover, @tags, streaks, history, and integrated Pomodoro.") },
                            { title: qsTr("Tasks & Checklists"), desc: qsTr("Native todo.txt manager, templates, active checklists, and due alerts.") },
                            { title: qsTr("Timers & Pomodoro"), desc: qsTr("Countdown, stopwatch, Pomodoro intervals, and presets.") },
                            { title: qsTr("Quick Reminders"), desc: qsTr("Detached background reminders with snooze and dismiss actions.") },
                            { title: qsTr("Sync & Settings"), desc: qsTr("User data folder, Git sync, autosync, cron jobs, and logs.") }
                        ]

                        delegate: Rectangle {
                            color: theme.cardBackground
                            radius: Math.min(8, theme.radius)
                            border.color: theme.border
                            border.width: 1

                            ColumnLayout {
                                anchors.centerIn: parent
                                width: Math.min(Style.dp(520), parent.width - Style.padXXL() * 2)
                                spacing: Style.padSM()

                                Text {
                                    Layout.fillWidth: true
                                    horizontalAlignment: Text.AlignHCenter
                                    text: modelData.title
                                    color: theme.foreground
                                    font.pixelSize: Style.fs(20)
                                    font.bold: true
                                }

                                Text {
                                    Layout.fillWidth: true
                                    horizontalAlignment: Text.AlignHCenter
                                    wrapMode: Text.WordWrap
                                    text: modelData.desc
                                    color: theme.muted
                                    font.pixelSize: Style.fs(14)
                                }
                            }
                        }
                    }
                }
            }

            // Bottom status bar
            Rectangle {
                Layout.fillWidth: true
                height: Style.dp(40)
                color: theme.darkBackground
                border.color: theme.border
                border.width: 1

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: Style.padLG()
                    anchors.rightMargin: Style.padLG()
                    spacing: Style.padBase()

                    Text {
                        text: qsTr("Press '?' for shortcuts, '1–6' to switch tabs, 'Q' to quit")
                        color: theme.muted
                        font.pixelSize: Style.fs(12)
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }

                    RowLayout {
                        spacing: Style.padXS()

                        FlatButton {
                            text: "-"
                            Accessible.name: qsTr("Decrease text size")
                            implicitWidth: Style.dp(28)
                            implicitHeight: Style.dp(26)
                            onClicked: theme.decreaseFont()
                        }

                        Text {
                            text: qsTr("%1%").arg(theme.fontScalePercent)
                            color: theme.foreground
                            font.pixelSize: Style.fs(12)
                            font.bold: true
                        }

                        FlatButton {
                            text: "+"
                            Accessible.name: qsTr("Increase text size")
                            implicitWidth: Style.dp(28)
                            implicitHeight: Style.dp(26)
                            onClicked: theme.increaseFont()
                        }
                    }
                }
            }
        }

        NotificationBanner {
            id: toast
            anchors.bottom: parent.bottom
            anchors.bottomMargin: Style.dp(40)
            anchors.left: parent.left
            anchors.right: parent.right
        }

        HelpOverlay {
            id: helpOverlay
            anchors.fill: parent
            z: 100
            overlayVisible: root.helpVisible
            onDismissed: root.helpVisible = false
        }

        ConfirmDialog {
            id: confirmDialog
        }
    }
}
