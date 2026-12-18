import QtQuick
import QtQuick.Layouts
import "Style.js" as Style

Item {
    id: root

    property string message: ""
    property bool isError: false
    property bool bannerVisible: false
    property string actionLabel: ""
    property var actionCallback: null
    property var queue: []

    function displayNow(msg, durationMs, error, actLabel, actCb) {
        message = msg;
        isError = !!error;
        actionLabel = actLabel || "";
        actionCallback = actCb || null;
        bannerVisible = true;
        toastTimer.interval = durationMs || 3000;
        toastTimer.restart();
    }

    function show(msg, durationMs, error, actLabel, actCb) {
        if (!msg || msg === "")
            return;
        if (!bannerVisible) {
            displayNow(msg, durationMs, error, actLabel, actCb);
            return;
        }
        if (message === msg) {
            toastTimer.restart();
            return;
        }
        var q = queue.slice();
        if (q.length > 0 && q[q.length - 1].msg === msg)
            return;
        if (!!error && !isError) {
            q.unshift({ msg: message, durationMs: toastTimer.interval, error: isError,
                        actLabel: actionLabel, actCb: actionCallback });
            queue = q.slice(0, 5);
            displayNow(msg, durationMs, error, actLabel, actCb);
            return;
        }
        if (q.length < 5) {
            q.push({ msg: msg, durationMs: durationMs, error: !!error,
                     actLabel: actLabel || "", actCb: actCb || null });
            queue = q;
        }
    }

    function showNextOrHide() {
        if (queue.length > 0) {
            var q = queue.slice();
            var next = q.shift();
            queue = q;
            displayNow(next.msg, next.durationMs, next.error, next.actLabel, next.actCb);
        } else {
            bannerVisible = false;
            actionLabel = "";
            actionCallback = null;
            toastTimer.stop();
        }
    }

    function hide() {
        showNextOrHide();
    }

    Timer {
        id: toastTimer
        onTriggered: root.showNextOrHide()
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
                visible: root.actionLabel !== ""
                text: root.actionLabel
                active: true
                implicitHeight: Style.dp(28)
                onClicked: {
                    var cb = root.actionCallback;
                    root.hide();
                    if (cb)
                        cb();
                }
            }

            FlatButton {
                text: qsTr("Dismiss")
                implicitHeight: Style.dp(28)
                onClicked: root.hide()
            }
        }
    }
}
