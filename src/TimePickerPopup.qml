import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import "Style.js" as Style

Popup {
    id: root

    property int selectedHour: 9
    property int selectedMinute: 0

    signal timePicked(string timeStr)

    width: Style.dp(276)
    padding: Style.padMD()
    modal: false
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    function pad2(n) {
        return (n < 10 ? "0" : "") + n;
    }

    function formattedTime() {
        return pad2(selectedHour) + ":" + pad2(selectedMinute);
    }

    function openWithText(text) {
        var m = /(\d{1,2}):(\d{2})(?:\s*([ap]m))?/i.exec(text || "");
        if (m) {
            var h = parseInt(m[1], 10);
            var min = parseInt(m[2], 10);
            var ap = (m[3] || "").toLowerCase();
            if (ap === "pm" && h < 12) h += 12;
            if (ap === "am" && h === 12) h = 0;
            selectedHour = Math.max(0, Math.min(23, h));
            selectedMinute = Math.max(0, Math.min(59, min));
        } else {
            var now = new Date();
            selectedHour = (now.getHours() + 1) % 24;
            selectedMinute = 0;
        }
        open();
    }

    background: Rectangle {
        color: theme.panel
        border.color: theme.border
        border.width: 1
        radius: Math.min(8, theme.radius)
    }

    contentItem: ColumnLayout {
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true
        spacing: Style.padSM()

        Text {
            text: qsTr("Select Time")
            color: theme.foreground
            font.pixelSize: Style.fs(14)
            font.bold: true
            Layout.alignment: Qt.AlignHCenter
        }

        // Hour & Minute Steppers
        RowLayout {
            Layout.fillWidth: true
            spacing: Style.padSM()

            Item { Layout.fillWidth: true }

            // Hour
            ColumnLayout {
                spacing: Style.padXS()
                FlatButton {
                    text: "+"
                    Accessible.name: qsTr("Increase hour")
                    implicitWidth: Style.dp(48)
                    implicitHeight: Style.dp(28)
                    onClicked: root.selectedHour = (root.selectedHour + 1) % 24
                }
                Rectangle {
                    implicitWidth: Style.dp(48)
                    implicitHeight: Style.dp(36)
                    radius: Math.min(4, theme.radius)
                    color: theme.darkerBackground
                    border.color: theme.accent
                    border.width: 1
                    Text {
                        anchors.centerIn: parent
                        text: root.pad2(root.selectedHour)
                        color: theme.foreground
                        font.pixelSize: Style.fs(16)
                        font.bold: true
                    }
                }
                FlatButton {
                    text: "-"
                    Accessible.name: qsTr("Decrease hour")
                    implicitWidth: Style.dp(48)
                    implicitHeight: Style.dp(28)
                    onClicked: root.selectedHour = (root.selectedHour + 23) % 24
                }
            }

            Text {
                text: ":"
                color: theme.foreground
                font.pixelSize: Style.fs(18)
                font.bold: true
            }

            // Minute
            ColumnLayout {
                spacing: Style.padXS()
                FlatButton {
                    text: "+"
                    Accessible.name: qsTr("Increase minute")
                    implicitWidth: Style.dp(48)
                    implicitHeight: Style.dp(28)
                    onClicked: root.selectedMinute = (root.selectedMinute + 5) % 60
                }
                Rectangle {
                    implicitWidth: Style.dp(48)
                    implicitHeight: Style.dp(36)
                    radius: Math.min(4, theme.radius)
                    color: theme.darkerBackground
                    border.color: theme.accent
                    border.width: 1
                    Text {
                        anchors.centerIn: parent
                        text: root.pad2(root.selectedMinute)
                        color: theme.foreground
                        font.pixelSize: Style.fs(16)
                        font.bold: true
                    }
                }
                FlatButton {
                    text: "-"
                    Accessible.name: qsTr("Decrease minute")
                    implicitWidth: Style.dp(48)
                    implicitHeight: Style.dp(28)
                    onClicked: root.selectedMinute = (root.selectedMinute + 55) % 60
                }
            }

            Item { Layout.fillWidth: true }
        }

        // Minute quick-select chips
        RowLayout {
            Layout.fillWidth: true
            spacing: Style.padXS()
            Repeater {
                model: [0, 15, 30, 45]
                delegate: ChoiceButton {
                    Layout.fillWidth: true
                    text: ":" + root.pad2(modelData)
                    active: root.selectedMinute === modelData
                    implicitHeight: Style.dp(26)
                    onClicked: root.selectedMinute = modelData
                }
            }
        }

        // Common times
        Flow {
            Layout.fillWidth: true
            spacing: Style.padXS()
            Repeater {
                model: ["09:00", "12:00", "14:00", "17:00", "19:00", "21:00"]
                delegate: Chip {
                    text: modelData
                    active: root.formattedTime() === modelData
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            root.timePicked(modelData);
                            root.close();
                        }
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
                    root.timePicked("");
                    root.close();
                }
            }
            Item { Layout.fillWidth: true }
            AccentButton {
                text: qsTr("Set %1").arg(root.formattedTime())
                implicitHeight: Style.dp(30)
                onClicked: {
                    root.timePicked(root.formattedTime());
                    root.close();
                }
            }
        }
    }
}
