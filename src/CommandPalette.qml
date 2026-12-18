import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Style.js" as Style

Popup {
    id: root

    property int selectedIndex: 0
    property var filteredItems: []

    signal openOverview()
    signal openTab(int index)
    signal openQuickNote()
    signal openNote(string path)

    width: Math.min(Style.dp(560), Overlay.overlay ? Overlay.overlay.width - Style.dp(48) : Style.dp(560))
    height: Math.min(Style.dp(440), Overlay.overlay ? Overlay.overlay.height - Style.dp(80) : Style.dp(440))
    anchors.centerIn: Overlay.overlay
    padding: Style.padBase()
    modal: true
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    onOpened: {
        searchField.text = "";
        rebuild();
        Qt.callLater(function() { searchField.forceActiveFocus(); });
    }

    function allItems() {
        var list = [
            { kind: "Nav", title: qsTr("Go to Overview (0)"), action: function() { root.openOverview(); } },
            { kind: "Nav", title: qsTr("Go to Notes (1)"), action: function() { root.openTab(0); } },
            { kind: "Nav", title: qsTr("Go to Routine (2)"), action: function() { root.openTab(1); } },
            { kind: "Nav", title: qsTr("Go to Tasks (3)"), action: function() { root.openTab(2); } },
            { kind: "Nav", title: qsTr("Go to Timers (4)"), action: function() { root.openTab(3); } },
            { kind: "Nav", title: qsTr("Go to Reminders (5)"), action: function() { root.openTab(4); } },
            { kind: "Nav", title: qsTr("Go to Settings (6)"), action: function() { root.openTab(5); } },
            { kind: "Action", title: qsTr("New Quick Note"), action: function() { root.openQuickNote(); } },
            { kind: "Action", title: qsTr("Start Pomodoro (25/5)"), action: function() { timers.startPomodoro("25m", "5m"); root.openTab(3); } },
            { kind: "Action", title: qsTr("Start Stopwatch"), action: function() { timers.startStopwatch(); root.openTab(3); } },
            { kind: "Action", title: qsTr("Sync with Git Now"), action: function() { gitSync.sync(true); } },
            { kind: "Action", title: qsTr("Run Master Notification Check"), action: function() { hub.runMasterCheck(false); } },
            { kind: "Action", title: qsTr("Send Test Notification"), action: function() { hub.sendTestNotification(); } },
            { kind: "Action", title: qsTr("Refresh Dependencies Check"), action: function() { hub.refreshDependencies(); root.openTab(5); } }
        ];

        var presets = timers.presets || [];
        for (var i = 0; i < presets.length; ++i) {
            (function(pName) {
                list.push({
                    kind: "Timer",
                    title: qsTr("Start Preset: %1").arg(pName),
                    action: function() { timers.startPreset(pName); root.openTab(3); }
                });
            })(presets[i].name);
        }

        var notes = notesModel.notes || [];
        for (var j = 0; j < notes.length; ++j) {
            (function(n) {
                list.push({
                    kind: "Note",
                    title: n.relPath || n.title || n.name,
                    action: function() { root.openNote(n.path); }
                });
            })(notes[j]);
        }
        return list;
    }

    function rebuild() {
        var q = searchField.text.trim().toLowerCase();
        var items = allItems();
        if (q === "") {
            filteredItems = items.slice(0, 30);
        } else {
            var res = [];
            for (var i = 0; i < items.length; ++i) {
                var hay = (items[i].kind + " " + items[i].title).toLowerCase();
                if (hay.indexOf(q) !== -1) {
                    res.push(items[i]);
                    if (res.length >= 30)
                        break;
                }
            }
            filteredItems = res;
        }
        selectedIndex = filteredItems.length > 0 ? 0 : -1;
    }

    function executeSelected() {
        if (selectedIndex < 0 || selectedIndex >= filteredItems.length)
            return;
        var act = filteredItems[selectedIndex].action;
        root.close();
        if (act)
            act();
    }

    background: Rectangle {
        color: theme.panel
        border.color: theme.accent
        border.width: 1
        radius: Math.min(8, theme.radius)
    }

    contentItem: ColumnLayout {
        spacing: Style.padSM()

        Field {
            id: searchField
            Layout.fillWidth: true
            placeholderText: qsTr("Type a command, tab, note, or timer preset...")
            onTextChanged: root.rebuild()
            onAccepted: root.executeSelected()

            Keys.onDownPressed: {
                if (root.selectedIndex + 1 < root.filteredItems.length) {
                    root.selectedIndex++;
                    resultsList.positionViewAtIndex(root.selectedIndex, ListView.Contain);
                }
            }
            Keys.onUpPressed: {
                if (root.selectedIndex > 0) {
                    root.selectedIndex--;
                    resultsList.positionViewAtIndex(root.selectedIndex, ListView.Contain);
                }
            }
        }

        ListView {
            id: resultsList
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: Style.padXS()
            model: root.filteredItems

            delegate: Rectangle {
                width: ListView.view.width
                implicitHeight: Style.dp(36)
                radius: Math.min(4, theme.radius)
                color: index === root.selectedIndex ? theme.selection : theme.darkerBackground
                border.color: index === root.selectedIndex ? theme.accent : theme.border
                border.width: 1

                MouseArea {
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onEntered: root.selectedIndex = index
                    onClicked: root.executeSelected()
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: Style.padSM()
                    anchors.rightMargin: Style.padSM()
                    spacing: Style.padSM()

                    Chip {
                        text: modelData.kind
                        active: index === root.selectedIndex
                    }

                    Text {
                        Layout.fillWidth: true
                        text: modelData.title
                        color: theme.foreground
                        font.pixelSize: Style.fs(13)
                        elide: Text.ElideRight
                    }
                }
            }

            Text {
                anchors.centerIn: parent
                visible: root.filteredItems.length === 0
                text: qsTr("No matching commands or notes.")
                color: theme.muted
                font.pixelSize: Style.fs(13)
            }
        }
    }
}
