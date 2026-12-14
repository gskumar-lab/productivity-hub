import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Style.js" as Style

Dialog {
    id: root
    modal: true
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(Style.dp(580), parent ? parent.width - Style.dp(48) : 580)
    height: Math.min(Style.dp(540), parent ? parent.height - Style.dp(64) : 540)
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
            text: qsTr("Analytics & Streaks")
            color: theme.foreground
            font.pixelSize: Style.fs(18)
            font.bold: true
        }

        ScrollView {
            id: analyticsScroll
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true

            ColumnLayout {
                width: analyticsScroll.availableWidth
                spacing: Style.padBase()

                Text { text: qsTr("Most Completed Tasks"); color: theme.green; font.pixelSize: Style.fs(14); font.bold: true }
                Repeater {
                    model: routine.topCompleted
                    delegate: Text {
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                        text: qsTr("%1 (%2 times)").arg(modelData.task).arg(modelData.count)
                        color: theme.foreground
                        font.pixelSize: Style.fs(13)
                    }
                }
                Text {
                    visible: routine.topCompleted.length === 0
                    text: qsTr("No completions logged yet.")
                    color: theme.muted
                    font.pixelSize: Style.fs(12)
                }

                Text { text: qsTr("Most Missed Tasks"); color: theme.red; font.pixelSize: Style.fs(14); font.bold: true }
                Repeater {
                    model: routine.topMissed
                    delegate: Text {
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                        text: qsTr("%1 (%2 times)").arg(modelData.task).arg(modelData.count)
                        color: theme.foreground
                        font.pixelSize: Style.fs(13)
                    }
                }
                Text {
                    visible: routine.topMissed.length === 0
                    text: qsTr("No missed tasks logged.")
                    color: theme.muted
                    font.pixelSize: Style.fs(12)
                }

                Text { text: qsTr("Most Skipped Tasks"); color: theme.muted; font.pixelSize: Style.fs(14); font.bold: true }
                Repeater {
                    model: routine.topSkipped
                    delegate: Text {
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                        text: qsTr("%1 (%2 times)").arg(modelData.task).arg(modelData.count)
                        color: theme.foreground
                        font.pixelSize: Style.fs(13)
                    }
                }
                Text {
                    visible: routine.topSkipped.length === 0
                    text: qsTr("No skipped tasks logged.")
                    color: theme.muted
                    font.pixelSize: Style.fs(12)
                }

                Text { text: qsTr("Current Streaks (Consecutive Completed Days)"); color: theme.yellow; font.pixelSize: Style.fs(14); font.bold: true }
                Repeater {
                    model: routine.streaks
                    delegate: Text {
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                        text: qsTr("%1 days — %2").arg(modelData.days).arg(modelData.task)
                        color: theme.foreground
                        font.pixelSize: Style.fs(13)
                    }
                }
                Text {
                    visible: routine.streaks.length === 0
                    text: qsTr("No active multi-day streaks. Keep going!")
                    color: theme.muted
                    font.pixelSize: Style.fs(12)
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
