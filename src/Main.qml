import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import "Style.js" as Style

ApplicationWindow {
    id: mainWindow
    width: settings ? settings.windowWidth : 1140
    height: settings ? settings.windowHeight : 760
    minimumWidth: 820
    minimumHeight: 540
    visible: true
    title: qsTr("Productivity Hub")
    color: theme.darkerBackground

    Component.onCompleted: {
        if (settings && settings.fontScalePercent !== 100)
            theme.fontScale = settings.fontScalePercent / 100.0;
    }

    onWidthChanged: {
        if (settings && visibility === Window.Windowed && width >= minimumWidth)
            settings.windowWidth = width;
    }
    onHeightChanged: {
        if (settings && visibility === Window.Windowed && height >= minimumHeight)
            settings.windowHeight = height;
    }

    Connections {
        target: theme
        function onChanged() {
            if (settings)
                settings.fontScalePercent = theme.fontScalePercent;
        }
    }

    Material.theme: theme.isDark ? Material.Dark : Material.Light
    Material.accent: theme.accent
    Material.primary: theme.accent
    Material.foreground: theme.foreground
    Material.background: theme.panel

    property bool helpVisible: false
    property int currentTab: settings ? settings.activeTab : 0
    property bool overviewOpen: settings ? settings.showOverviewOnStartup : false
    property int preFullscreenVisibility: Window.Windowed

    Connections {
        target: notesView
        function onReadingFullscreenChanged() {
            if (notesView.readingFullscreen) {
                if (mainWindow.visibility !== Window.FullScreen) {
                    mainWindow.preFullscreenVisibility = mainWindow.visibility;
                    mainWindow.showFullScreen();
                }
            } else if (mainWindow.visibility === Window.FullScreen) {
                mainWindow.visibility = mainWindow.preFullscreenVisibility;
            }
        }
    }

    onClosing: function(close) {
        if (settings && settings.minimizeToTray && trayAvailable) {
            close.accepted = false;
            mainWindow.hide();
        }
    }

    readonly property bool textInputFocused: {
        var item = mainWindow.activeFocusItem;
        return item instanceof TextInput || item instanceof TextEdit;
    }
    readonly property bool modalDialogOpen: helpVisible || confirmDialog.visible
                                          || quickNotePopup.visible || reminderAlertPopup.visible
                                          || commandPalette.visible
                                          || routineView.modalOpen || tasksView.modalOpen
                                          || notesView.modalOpen || timersView.modalOpen
                                          || remindersView.modalOpen || overviewView.modalOpen
    readonly property bool shortcutBlocked: textInputFocused || modalDialogOpen

    function switchTab(index) {
        overviewOpen = false;
        currentTab = index;
        if (settings)
            settings.activeTab = index;
    }

    function showUndoToast(msg, callback) {
        toast.show(msg, 5000, false, qsTr("Undo"), callback);
    }

    function applyActivation(action, arg) {
        if (action === "notes") {
            switchTab(0);
            if (arg === "new") notesView.openNewNoteDialog();
            else if (arg === "search") notesView.subMode = "search";
            else if (arg === "tags") notesView.subMode = "tags";
            else if (arg === "quick") notesView.subMode = "quick";
            else notesView.subMode = "vault";
        } else if (action === "quicknote") {
            quickNotePopup.openCapture();
        } else if (action === "routine") {
            switchTab(1);
            if (arg === "pomodoro")
                routineView.openPomodoroSelected();
        } else if (action === "tasks") {
            switchTab(2);
            if (arg === "checklists") tasksView.subMode = "checklists";
            else if (arg === "add") tasksView.openQuickAdd();
            else tasksView.subMode = "tasks";
        } else if (action === "timers") {
            switchTab(3);
            if (arg && arg !== "") {
                var parts = arg.split("|");
                var sub = parts[0];
                if (sub === "c" || sub === "countdown")
                    timers.startCountdown(parts.slice(1).join(" "));
                else if (sub === "s" || sub === "stopwatch")
                    timers.startStopwatch();
                else if (sub === "p" || sub === "pomodoro")
                    timers.startPomodoro(parts[1] || "25m", parts[2] || "5m");
                else if (sub === "preset")
                    timers.startPreset(parts.slice(1).join(" "));
            }
        } else if (action === "reminders") {
            switchTab(4);
            remindersView.focusInput();
        } else if (action === "logs" || action === "settings") {
            switchTab(5);
            if (action === "logs")
                syncOptionsView.logSource = "hub";
        }
    }

    function requestQuit() {
        if (routine.pomoActive) {
            confirmDialog.ask(
                qsTr("Routine Pomodoro Active"),
                qsTr("A Routine Pomodoro session is currently active and will stop if you quit. Quit anyway?"),
                qsTr("Quit"),
                true
            );
        } else {
            Qt.quit();
        }
    }

    Connections {
        target: routine
        function onNotice(msg) { toast.show(msg, 2500, false); }
        function onErrorOccurred(msg) { toast.show(msg, 4000, true); }
    }

    Connections {
        target: timers
        function onNotice(msg) { toast.show(msg, 2500, false); }
        function onErrorOccurred(msg) { toast.show(msg, 4000, true); }
    }

    Connections {
        target: tasksModel
        function onNotice(msg) { toast.show(msg, 2500, false); }
        function onErrorOccurred(msg) { toast.show(msg, 4000, true); }
    }

    Connections {
        target: reminders
        function onNotice(msg) { toast.show(msg, 2500, false); }
        function onErrorOccurred(msg) { toast.show(msg, 4000, true); }
        function onReminderFired(msg) {
            reminderAlertMsg.text = msg;
            reminderAlertPopup.open();
        }
    }

    Connections {
        target: notesModel
        function onNotice(msg) { toast.show(msg, 2500, false); }
        function onErrorOccurred(msg) { toast.show(msg, 4000, true); }
    }

    Connections {
        target: hub
        function onNotice(msg) { toast.show(msg, 2500, false); }
        function onErrorOccurred(msg) { toast.show(msg, 4000, true); }
    }

    Connections {
        target: gitSync
        function onFinished(ok, message) {
            if (message && message !== "")
                toast.show(message, ok ? 3000 : 5000, !ok);
        }
        function onRemoteUrlRequired() {
            toast.show(qsTr("Git remote URL required. Configure it in Settings."), 4000, true);
        }
        function onConflictDetected() {
            toast.show(qsTr("Sync conflict detected. Resolve it in Settings."), 5000, true);
        }
    }

    Shortcut {
        sequence: "Ctrl+Shift+N"
        context: Qt.ApplicationShortcut
        enabled: !mainWindow.modalDialogOpen
        onActivated: quickNotePopup.openCapture()
    }
    Shortcut {
        sequence: "Ctrl+K"
        context: Qt.ApplicationShortcut
        onActivated: commandPalette.visible ? commandPalette.close() : commandPalette.open()
    }

    Shortcut {
        sequence: "?"
        context: Qt.ApplicationShortcut
        enabled: !mainWindow.shortcutBlocked
        onActivated: mainWindow.helpVisible = !mainWindow.helpVisible
    }

    Shortcut {
        sequence: "Q"
        context: Qt.ApplicationShortcut
        enabled: !mainWindow.shortcutBlocked
        onActivated: mainWindow.requestQuit()
    }

    Shortcut {
        sequence: "Space"
        context: Qt.ApplicationShortcut
        enabled: !mainWindow.shortcutBlocked && mainWindow.currentTab === 1
                 && !(mainWindow.activeFocusItem instanceof AbstractButton)
        onActivated: routineView.primaryAction()
    }

    Shortcut {
        sequence: "0"
        context: Qt.ApplicationShortcut
        enabled: !mainWindow.shortcutBlocked
        onActivated: mainWindow.overviewOpen = !mainWindow.overviewOpen
    }

    Shortcut {
        sequence: "1"
        context: Qt.ApplicationShortcut
        enabled: !mainWindow.shortcutBlocked
        onActivated: mainWindow.switchTab(0)
    }

    Shortcut {
        sequence: "2"
        context: Qt.ApplicationShortcut
        enabled: !mainWindow.shortcutBlocked
        onActivated: mainWindow.switchTab(1)
    }

    Shortcut {
        sequence: "3"
        context: Qt.ApplicationShortcut
        enabled: !mainWindow.shortcutBlocked
        onActivated: mainWindow.switchTab(2)
    }

    Shortcut {
        sequence: "4"
        context: Qt.ApplicationShortcut
        enabled: !mainWindow.shortcutBlocked
        onActivated: mainWindow.switchTab(3)
    }

    Shortcut {
        sequence: "5"
        context: Qt.ApplicationShortcut
        enabled: !mainWindow.shortcutBlocked
        onActivated: mainWindow.switchTab(4)
    }

    Shortcut {
        sequence: "6"
        context: Qt.ApplicationShortcut
        enabled: !mainWindow.shortcutBlocked
        onActivated: mainWindow.switchTab(5)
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

            // Top workspace bar (content-aware height so zoom + long translations never clip)
            Rectangle {
                visible: !notesView.readingFullscreen
                Layout.fillWidth: true
                implicitHeight: topBarRow.implicitHeight + Style.padSM() * 2
                color: theme.darkBackground
                border.color: theme.border
                border.width: 1

                RowLayout {
                    id: topBarRow
                    readonly property bool compactNav: mainWindow.width < 1040
                    anchors.fill: parent
                    anchors.leftMargin: compactNav ? Style.padMD() : Style.padLG()
                    anchors.rightMargin: compactNav ? Style.padMD() : Style.padLG()
                    anchors.topMargin: Style.padSM()
                    anchors.bottomMargin: Style.padSM()
                    spacing: compactNav ? Style.padXS() : Style.padSM()

                    Text {
                        visible: mainWindow.width >= 940
                        text: qsTr("Productivity Hub")
                        color: theme.foreground
                        font.pixelSize: Style.fs(16)
                        font.bold: true
                        Layout.rightMargin: topBarRow.compactNav ? Style.padXS() : Style.padSM()
                    }

                    Flow {
                        Layout.fillWidth: true
                        spacing: Style.padXS()

                        ChoiceButton {
                            leftPadding: topBarRow.compactNav ? Style.dp(8) : Style.dp(12)
                            rightPadding: topBarRow.compactNav ? Style.dp(8) : Style.dp(12)
                            text: qsTr("0 Overview")
                            active: mainWindow.overviewOpen
                            onClicked: mainWindow.overviewOpen = true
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
                                leftPadding: topBarRow.compactNav ? Style.dp(8) : Style.dp(12)
                                rightPadding: topBarRow.compactNav ? Style.dp(8) : Style.dp(12)
                                text: modelData
                                active: !mainWindow.overviewOpen && mainWindow.currentTab === index
                                onClicked: mainWindow.switchTab(index)
                            }
                        }
                    }

                    MouseArea {
                        id: depsPillArea
                        implicitWidth: depsPill.implicitWidth
                        implicitHeight: depsPill.implicitHeight
                        cursorShape: Qt.PointingHandCursor
                        activeFocusOnTab: true
                        onClicked: {
                            hub.refreshDependencies();
                            mainWindow.switchTab(5);
                        }
                        Keys.onReturnPressed: clicked(null)
                        Keys.onSpacePressed: clicked(null)

                        Chip {
                            id: depsPill
                            readonly property var depSummary: {
                                var reqMiss = 0;
                                var optMiss = 0;
                                var deps = hub ? hub.dependencies : [];
                                for (var i = 0; i < deps.length; ++i) {
                                    if (!deps[i].available) {
                                        if (deps[i].required) reqMiss++;
                                        else optMiss++;
                                    }
                                }
                                return { req: reqMiss, opt: optMiss };
                            }
                            text: depSummary.req > 0 ? qsTr("Deps: %1 missing").arg(depSummary.req)
                                : depSummary.opt > 0 ? qsTr("Deps: %1 opt").arg(depSummary.opt)
                                : qsTr("Deps: OK")
                            badgeColor: depSummary.req > 0 ? theme.red
                                      : depSummary.opt > 0 ? theme.yellow
                                      : theme.green
                            focused: depsPillArea.activeFocus
                        }
                    }

                    FlatButton {
                        text: "?"
                        Accessible.name: qsTr("Keyboard shortcuts")
                        implicitWidth: Style.dp(34)
                        onClicked: mainWindow.helpVisible = !mainWindow.helpVisible
                    }
                }
            }

            // Active workspace views
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: theme.darkerBackground

                OverviewView {
                    id: overviewView
                    visible: mainWindow.overviewOpen
                    anchors.fill: parent
                    anchors.margins: Style.padLG()
                    onOpenTab: function(tabIndex) { mainWindow.switchTab(tabIndex); }
                    onDismissOverview: mainWindow.overviewOpen = false
                    onOpenQuickNote: quickNotePopup.openCapture()
                }

                StackLayout {
                    visible: !mainWindow.overviewOpen
                    anchors.fill: parent
                    anchors.margins: Style.padLG()
                    currentIndex: mainWindow.currentTab

                    // 0: Notes
                    NotesView {
                        id: notesView
                        activeTab: !mainWindow.overviewOpen && mainWindow.currentTab === 0
                    }

                    // 1: Routine
                    RoutineView {
                        id: routineView
                        activeTab: !mainWindow.overviewOpen && mainWindow.currentTab === 1
                    }

                    // 2: Tasks & Checklists
                    TasksView {
                        id: tasksView
                        activeTab: !mainWindow.overviewOpen && mainWindow.currentTab === 2
                    }

                    // 3: Timers
                    TimersView {
                        id: timersView
                        activeTab: !mainWindow.overviewOpen && mainWindow.currentTab === 3
                    }

                    // 4: Reminders
                    RemindersView {
                        id: remindersView
                        activeTab: !mainWindow.overviewOpen && mainWindow.currentTab === 4
                    }

                    // 5: Sync & Settings
                    SyncOptionsView {
                        id: syncOptionsView
                        activeTab: !mainWindow.overviewOpen && mainWindow.currentTab === 5
                        onOpenOverviewRequested: mainWindow.overviewOpen = true
                    }
                }
            }

            // Bottom status bar
            Rectangle {
                visible: !notesView.readingFullscreen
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
                        text: qsTr("Press '?' for shortcuts, '0–6' to switch tabs, 'Q' to quit")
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
            overlayVisible: mainWindow.helpVisible
            onDismissed: mainWindow.helpVisible = false
        }

        ConfirmDialog {
            id: confirmDialog
            onConfirmed: Qt.quit()
        }

        QuickNoteDialog {
            id: quickNotePopup
        }

        CommandPalette {
            id: commandPalette
            onOpenOverview: mainWindow.overviewOpen = true
            onOpenTab: function(idx) { mainWindow.switchTab(idx); }
            onOpenQuickNote: quickNotePopup.openCapture()
            onOpenNote: function(path) {
                mainWindow.switchTab(0);
                notesModel.openNote(path);
            }
        }

        Popup {
            id: reminderAlertPopup
            anchors.centerIn: Overlay.overlay
            width: Math.min(Style.dp(420), mainWindow.width - Style.dp(32))
            padding: Style.padBase()
            modal: true
            focus: true
            closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

            background: Rectangle {
                color: theme.panel
                border.color: theme.accent
                border.width: 2
                radius: Math.min(8, theme.radius)
            }

            contentItem: ColumnLayout {
                spacing: Style.padSM()

                Text {
                    text: qsTr("Reminder")
                    color: theme.accent
                    font.pixelSize: Style.fs(16)
                    font.bold: true
                }

                Text {
                    id: reminderAlertMsg
                    Layout.fillWidth: true
                    color: theme.foreground
                    font.pixelSize: Style.fs(14)
                    wrapMode: Text.WordWrap
                }

                RowLayout {
                    Layout.fillWidth: true
                    Item { Layout.fillWidth: true }
                    FlatButton {
                        text: qsTr("Snooze 10m")
                        onClicked: {
                            reminders.addReminder("10m", reminderAlertMsg.text);
                            reminderAlertPopup.close();
                        }
                    }
                    AccentButton {
                        text: qsTr("Dismiss")
                        onClicked: reminderAlertPopup.close()
                    }
                }
            }
        }
    }
}
