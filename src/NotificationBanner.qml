import QtQuick
import QtQuick.Layouts
import "Style.js" as Style

Item {
    id: root

    property string message: ""
    property bool isError: false
    property bool bannerVisible: false

    function show(msg, durationMs, error) {
        message = msg;
        isError = !!error;
        bannerVisible = true;
        toastTimer.interval = durationMs || 3000;
        toastTimer.restart();
    }

    function hide() {
        bannerVisible = false;
        toastTimer.stop();
    }

    Timer {
        id: toastTimer
        onTriggered: root.bannerVisible = false
    }

    clip: true
    height: bannerVisible ? contentRect.height : 0
    Behavior on height {
        NumberAnimation { duration: 180; easing.type: Easing.OutCubic }
    }

    Rectangle {
        id: contentRect
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        height: Math.max(Style.dp(46), bannerText.implicitHeight + Style.padSM() * 2)
        color: theme.cardBackground
        border.color: root.isError ? theme.red : theme.border
        border.width: 1

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: Style.padLG()
            anchors.rightMargin: Style.padBase()
            spacing: Style.padMD()

            Rectangle {
                width: Style.dp(8)
                height: Style.dp(8)
                radius: Style.dp(4)
                color: root.isError ? theme.red : theme.accent
            }

            Text {
                id: bannerText
                Layout.fillWidth: true
                text: root.message
                color: root.isError ? theme.red : theme.foreground
                font.pixelSize: Style.fs(13)
                wrapMode: Text.WordWrap
                maximumLineCount: 3
                elide: Text.ElideRight
            }

            FlatButton {
                text: qsTr("Dismiss")
                implicitHeight: Style.dp(28)
                onClicked: root.hide()
            }
        }
    }
}
