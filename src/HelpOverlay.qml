import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Style.js" as Style

Item {
    id: root

    property bool overlayVisible: false
    property var shortcuts: [
        { key: "Ctrl + K", desc: qsTr("Open Command Palette (jump to tabs, notes, presets)") },
        { key: "?", desc: qsTr("Toggle this cheat sheet") },
        { key: "0 – 6", desc: qsTr("Switch Overview or workspace tab") },
        { key: "Ctrl + Shift + N", desc: qsTr("Open Quick Note capture") },
        { key: "Ctrl + S", desc: qsTr("Save current note (Notes tab)") },
        { key: "F11", desc: qsTr("Toggle full-screen reading mode (Notes tab)") },
        { key: "Space / Enter", desc: qsTr("Complete selected task (Routine tab)") },
        { key: "A / E / S / X", desc: qsTr("Add / Edit / Skip / Delete task (Routine tab)") },
        { key: "Z / R / P / T / H", desc: qsTr("Undo / Reorder / Pomodoro / Streaks / History (Routine tab)") },
        { key: "Q", desc: qsTr("Quit application") },
        { key: "Ctrl +", desc: qsTr("Increase UI text size") },
        { key: "Ctrl -", desc: qsTr("Decrease UI text size") },
        { key: "Ctrl 0", desc: qsTr("Reset UI text size") },
        { key: "Esc", desc: qsTr("Close overlay or dialog") }
    ]

    signal dismissed()

    visible: overlayVisible || fadeAnim.running
    focus: true

    Keys.enabled: root.overlayVisible
    Keys.onPressed: function(event) {
        if (event.key === Qt.Key_Escape || event.text === "?") {
            root.dismissed();
            event.accepted = true;
        }
    }

    onOverlayVisibleChanged: {
        if (overlayVisible)
            root.forceActiveFocus();
    }

    Rectangle {
        anchors.fill: parent
        color: "#000000"
        opacity: root.overlayVisible ? 0.72 : 0.0

        Behavior on opacity {
            NumberAnimation { duration: 160 }
        }

        MouseArea {
            anchors.fill: parent
            onClicked: root.dismissed()
        }
    }

    opacity: overlayVisible ? 1.0 : 0.0
    Behavior on opacity {
        NumberAnimation {
            id: fadeAnim
            duration: 160
            easing.type: Easing.OutCubic
        }
    }

    Rectangle {
        anchors.centerIn: parent
        width: Math.min(Style.dp(620), parent.width - Style.dp(48))
        height: Math.min(cardCol.implicitHeight + Style.dp(48), parent.height - Style.dp(48))
        color: theme.cardBackground
        radius: Math.min(10, theme.radius)
        border.color: theme.border
        border.width: 1

        ScrollView {
            id: helpScroll
            anchors.fill: parent
            anchors.margins: Style.padXL()
            clip: true
            ScrollBar.vertical.policy: ScrollBar.AsNeeded

            ColumnLayout {
                id: cardCol
                width: helpScroll.availableWidth
                spacing: Style.padBase()

            RowLayout {
                Layout.fillWidth: true

                Text {
                    text: qsTr("Keyboard Shortcuts")
                    color: theme.foreground
                    font.pixelSize: Style.fs(18)
                    font.weight: Font.Bold
                    Layout.fillWidth: true
                }

                FlatButton {
                    text: "×"
                    Accessible.name: qsTr("Close shortcuts")
                    implicitWidth: Style.dp(34)
                    implicitHeight: Style.dp(30)
                    onClicked: root.dismissed()
                }
            }

            Rectangle {
                Layout.fillWidth: true
                height: 1
                color: theme.border
            }

            GridLayout {
                Layout.fillWidth: true
                columns: 1
                rowSpacing: Style.padSM()

                Repeater {
                    model: root.shortcuts

                    delegate: RowLayout {
                        Layout.fillWidth: true
                        spacing: Style.padMD()

                        Rectangle {
                            Layout.preferredWidth: Style.dp(150)
                            implicitHeight: Style.dp(26)
                            radius: Math.min(4, theme.radius)
                            color: theme.darkerBackground
                            border.color: theme.border
                            border.width: 1

                            Text {
                                id: keyText
                                anchors.centerIn: parent
                                text: modelData.key
                                color: theme.accent
                                font.pixelSize: Style.fs(12)
                                font.weight: Font.DemiBold
                            }
                        }

                        Text {
                            text: modelData.desc
                            color: theme.foreground
                            font.pixelSize: Style.fs(13)
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                        }
                    }
                }
            }
            }
        }
    }
}
