import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Style.js" as Style

Dialog {
    id: root
    modal: true
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(Style.dp(720), parent ? parent.width - Style.dp(48) : 720)
    height: Math.min(Style.dp(540), parent ? parent.height - Style.dp(64) : 540)
    padding: Style.padXL()
    closePolicy: Popup.CloseOnEscape

    property string selectedDate: routine.historyDates.length > 0 ? routine.historyDates[0].date : ""
    property var dayDetails: selectedDate !== "" ? routine.historyForDate(selectedDate) : []

    onOpened: {
        if (routine.historyDates.length > 0) {
            selectedDate = routine.historyDates[0].date;
            dayDetails = routine.historyForDate(selectedDate);
        } else {
            selectedDate = "";
            dayDetails = [];
        }
    }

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
            text: qsTr("Routine History Log (Last 30 Days)")
            color: theme.foreground
            font.pixelSize: Style.fs(18)
            font.bold: true
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: Style.padBase()

            ListView {
                Layout.preferredWidth: Math.min(Style.dp(260), root.availableWidth * 0.38)
                Layout.fillHeight: true
                clip: true
                spacing: Style.padXS()
                model: routine.historyDates

                Text {
                    anchors.centerIn: parent
                    width: parent.width - Style.padMD() * 2
                    wrapMode: Text.WordWrap
                    horizontalAlignment: Text.AlignHCenter
                    visible: routine.historyDates.length === 0
                    text: qsTr("No history logged yet.")
                    color: theme.muted
                    font.pixelSize: Style.fs(13)
                }

                delegate: Rectangle {
                    width: ListView.view.width
                    height: Style.dp(40)
                    radius: Math.min(4, theme.radius)
                    color: modelData.date === root.selectedDate
                           ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.16)
                           : theme.darkerBackground
                    border.color: modelData.date === root.selectedDate ? theme.accent : theme.border
                    border.width: 1

                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            root.selectedDate = modelData.date;
                            root.dayDetails = routine.historyForDate(modelData.date);
                        }
                    }

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: Style.padSM()
                        anchors.rightMargin: Style.padSM()
                        Text {
                            text: modelData.date
                            color: theme.foreground
                            font.pixelSize: Style.fs(13)
                            font.bold: true
                            Layout.fillWidth: true
                        }
                        Text { text: "✔" + modelData.done; color: theme.green; font.pixelSize: Style.fs(11) }
                        Text { text: "✖" + modelData.missed; color: theme.red; font.pixelSize: Style.fs(11) }
                        Text { text: "⊘" + modelData.skipped; color: theme.muted; font.pixelSize: Style.fs(11) }
                    }
                }
            }

            ListView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                spacing: Style.padXS()
                model: root.dayDetails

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

                        Text {
                            text: modelData.status === "DONE" ? qsTr("DONE")
                                 : modelData.status === "MISSED" ? qsTr("MISSED")
                                 : qsTr("SKIPPED")
                            color: modelData.status === "DONE" ? theme.green
                                 : modelData.status === "MISSED" ? theme.red : theme.muted
                            font.pixelSize: Style.fs(11)
                            font.bold: true
                        }
                        Text {
                            Layout.fillWidth: true
                            text: modelData.task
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
                    visible: root.dayDetails.length === 0
                    text: routine.historyDates.length === 0
                          ? qsTr("No history logged yet.")
                          : qsTr("No entries for selected date.")
                    color: theme.muted
                    font.pixelSize: Style.fs(13)
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            FlatButton { text: qsTr("Close"); onClicked: root.close() }
        }
    }
}
