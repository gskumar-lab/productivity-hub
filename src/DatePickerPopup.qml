import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import "Style.js" as Style

Popup {
    id: root

    property int viewYear: (new Date()).getFullYear()
    property int viewMonth: (new Date()).getMonth() // 0-11
    property string selectedIso: ""

    signal datePicked(string isoDate)

    width: Style.dp(276)
    padding: Style.padMD()
    modal: false
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    function openWithText(text) {
        var m = /^\s*(\d{4})-(\d{2})-(\d{2})\s*$/.exec(text || "");
        if (m) {
            viewYear = parseInt(m[1], 10);
            viewMonth = parseInt(m[2], 10) - 1;
            selectedIso = m[1] + "-" + m[2] + "-" + m[3];
        } else {
            var now = new Date();
            viewYear = now.getFullYear();
            viewMonth = now.getMonth();
            selectedIso = "";
        }
        open();
    }

    function formatIso(d) {
        var y = d.getFullYear();
        var m = ("0" + (d.getMonth() + 1)).slice(-2);
        var day = ("0" + d.getDate()).slice(-2);
        return y + "-" + m + "-" + day;
    }

    function prevMonth() {
        if (viewMonth === 0) {
            viewMonth = 11;
            viewYear--;
        } else {
            viewMonth--;
        }
    }

    function nextMonth() {
        if (viewMonth === 11) {
            viewMonth = 0;
            viewYear++;
        } else {
            viewMonth++;
        }
    }

    function monthLabel() {
        var names = [
            qsTr("Jan"), qsTr("Feb"), qsTr("Mar"), qsTr("Apr"),
            qsTr("May"), qsTr("Jun"), qsTr("Jul"), qsTr("Aug"),
            qsTr("Sep"), qsTr("Oct"), qsTr("Nov"), qsTr("Dec")
        ];
        return names[viewMonth] + " " + viewYear;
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

        // Month Header
        RowLayout {
            Layout.fillWidth: true
            FlatButton {
                text: "‹"
                Accessible.name: qsTr("Previous month")
                implicitWidth: Style.dp(30)
                implicitHeight: Style.dp(28)
                onClicked: root.prevMonth()
            }
            Text {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                text: root.monthLabel()
                color: theme.foreground
                font.pixelSize: Style.fs(14)
                font.bold: true
            }
            FlatButton {
                text: "›"
                Accessible.name: qsTr("Next month")
                implicitWidth: Style.dp(30)
                implicitHeight: Style.dp(28)
                onClicked: root.nextMonth()
            }
        }

        // Weekday labels (Mon..Sun)
        GridLayout {
            Layout.fillWidth: true
            columns: 7
            columnSpacing: 2
            rowSpacing: 2

            Repeater {
                model: [qsTr("Mo"), qsTr("Tu"), qsTr("We"), qsTr("Th"), qsTr("Fr"), qsTr("Sa"), qsTr("Su")]
                delegate: Text {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: modelData
                    color: theme.muted
                    font.pixelSize: Style.fs(11)
                    font.bold: true
                }
            }

            Repeater {
                model: {
                    var first = new Date(root.viewYear, root.viewMonth, 1);
                    var offset = (first.getDay() + 6) % 7; // Monday = 0
                    var daysInMonth = new Date(root.viewYear, root.viewMonth + 1, 0).getDate();
                    var cells = [];
                    for (var i = 0; i < offset; ++i)
                        cells.push({ day: 0, iso: "" });
                    for (var d = 1; d <= daysInMonth; ++d) {
                        var dt = new Date(root.viewYear, root.viewMonth, d);
                        cells.push({ day: d, iso: root.formatIso(dt) });
                    }
                    return cells;
                }
                delegate: Rectangle {
                    Layout.fillWidth: true
                    height: Style.dp(28)
                    radius: Math.min(4, theme.radius)
                    visible: modelData.day > 0
                    color: modelData.iso === root.selectedIso
                           ? theme.accent
                           : (dayMouse.containsMouse
                              ? (theme.isDark ? Qt.rgba(1, 1, 1, 0.08) : Qt.rgba(0, 0, 0, 0.06))
                              : "transparent")
                    border.width: modelData.iso === root.formatIso(new Date()) ? 1 : 0
                    border.color: theme.accent

                    Text {
                        anchors.centerIn: parent
                        text: modelData.day > 0 ? modelData.day : ""
                        color: modelData.iso === root.selectedIso ? theme.accentForeground : theme.foreground
                        font.pixelSize: Style.fs(12)
                        font.bold: modelData.iso === root.selectedIso
                    }

                    MouseArea {
                        id: dayMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            root.datePicked(modelData.iso);
                            root.close();
                        }
                    }
                }
            }
        }

        // Quick Presets
        RowLayout {
            Layout.fillWidth: true
            spacing: Style.padXS()
            FlatButton {
                text: qsTr("Today")
                implicitHeight: Style.dp(26)
                onClicked: {
                    root.datePicked(root.formatIso(new Date()));
                    root.close();
                }
            }
            FlatButton {
                text: qsTr("Tomorrow")
                implicitHeight: Style.dp(26)
                onClicked: {
                    var d = new Date();
                    d.setDate(d.getDate() + 1);
                    root.datePicked(root.formatIso(d));
                    root.close();
                }
            }
            Item { Layout.fillWidth: true }
            FlatButton {
                text: qsTr("Clear")
                implicitHeight: Style.dp(26)
                onClicked: {
                    root.datePicked("");
                    root.close();
                }
            }
        }
    }
}
