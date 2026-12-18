import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Style.js" as Style

Item {
    id: root

    property var selectedForExport: ({})
    property string pendingDeleteChecklist: ""
    property string pendingDeleteTemplate: ""
    property int pendingDeleteItemIndex: -1
    readonly property bool modalOpen: blankDialog.visible || templateDialog.visible
                                      || confirmDeleteChecklistDlg.visible || confirmDeleteTemplateDlg.visible
                                      || confirmDeleteItemDlg.visible

    function toggleExportSelection(idx) {
        var copy = Object.assign({}, selectedForExport);
        if (copy[idx])
            delete copy[idx];
        else
            copy[idx] = true;
        selectedForExport = copy;
    }

    function exportSelected() {
        var indices = [];
        for (var k in selectedForExport) {
            if (selectedForExport[k])
                indices.push(parseInt(k));
        }
        if (indices.length === 0)
            tasksModel.exportAllUncheckedToTodo();
        else
            tasksModel.exportChecklistItemsToTodo(indices);
        selectedForExport = ({});
    }

    Connections {
        target: tasksModel
        function onChecklistsChanged() {
            root.selectedForExport = ({});
        }
    }

    RowLayout {
        anchors.fill: parent
        spacing: Style.padBase()

        // Left Column: Templates & Active Checklists
        Rectangle {
            Layout.preferredWidth: Math.min(Style.dp(320), parent.width * 0.40)
            Layout.fillHeight: true
            color: theme.cardBackground
            radius: Math.min(8, theme.radius)
            border.color: theme.border
            border.width: 1

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: Style.padBase()
                spacing: Style.padMD()

                RowLayout {
                    Layout.fillWidth: true
                    Text {
                        text: qsTr("Active Checklists (%1)").arg(tasksModel.activeChecklists.length)
                        color: theme.foreground
                        font.pixelSize: Style.fs(15)
                        font.bold: true
                        Layout.fillWidth: true
                    }
                    AccentButton {
                        text: qsTr("+ Blank")
                        implicitHeight: Style.dp(30)
                        onClicked: {
                            blankNameField.text = "";
                            blankItemsField.text = "";
                            blankDialog.open();
                        }
                    }
                }

                ListView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: Style.padXS()
                    model: tasksModel.activeChecklists

                    delegate: Rectangle {
                        width: ListView.view.width
                        height: Style.dp(46)
                        radius: Math.min(4, theme.radius)
                        color: modelData.fileName === tasksModel.currentChecklistFile
                               ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.14)
                               : theme.darkerBackground
                        border.color: modelData.fileName === tasksModel.currentChecklistFile
                                      ? theme.accent : theme.border
                        border.width: 1

                        MouseArea {
                            anchors.fill: parent
                            onClicked: tasksModel.openChecklist(modelData.fileName)
                        }

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: Style.padSM()
                            anchors.rightMargin: Style.padXS()
                            spacing: Style.padXS()

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 0
                                Text {
                                    Layout.fillWidth: true
                                    text: modelData.title
                                    color: theme.foreground
                                    font.pixelSize: Style.fs(13)
                                    font.bold: true
                                    elide: Text.ElideRight
                                }
                                Text {
                                    text: qsTr("%1 left of %2").arg(modelData.unchecked).arg(modelData.total)
                                    color: theme.muted
                                    font.pixelSize: Style.fs(11)
                                }
                            }

                            FlatButton {
                                text: "×"
                                danger: true
                                Accessible.name: qsTr("Delete active checklist")
                                implicitWidth: Style.dp(30)
                                implicitHeight: Style.dp(28)
                                onClicked: {
                                    root.pendingDeleteChecklist = modelData.fileName;
                                    confirmDeleteChecklistDlg.ask(
                                        qsTr("Delete Active Checklist"),
                                        qsTr("Delete '%1'?").arg(modelData.fileName),
                                        qsTr("Delete"),
                                        true
                                    );
                                }
                            }
                        }
                    }

                    Text {
                        anchors.centerIn: parent
                        visible: tasksModel.activeChecklists.length === 0
                        text: qsTr("No active checklists")
                        color: theme.muted
                        font.pixelSize: Style.fs(12)
                    }
                }

                Rectangle { Layout.fillWidth: true; height: 1; color: theme.border }

                RowLayout {
                    Layout.fillWidth: true
                    Text {
                        text: qsTr("Templates (%1)").arg(tasksModel.checklistTemplates.length)
                        color: theme.foreground
                        font.pixelSize: Style.fs(14)
                        font.bold: true
                        Layout.fillWidth: true
                    }
                    FlatButton {
                        text: qsTr("+ Template")
                        implicitHeight: Style.dp(28)
                        onClicked: {
                            tplNameField.text = "";
                            tplItemsField.text = "";
                            templateDialog.open();
                        }
                    }
                }

                ListView {
                    Layout.fillWidth: true
                    Layout.preferredHeight: Style.dp(150)
                    clip: true
                    spacing: Style.padXS()
                    model: tasksModel.checklistTemplates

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
                            anchors.rightMargin: Style.padXS()
                            spacing: Style.padXS()

                            Text {
                                Layout.fillWidth: true
                                text: modelData
                                color: theme.foreground
                                font.pixelSize: Style.fs(12)
                                elide: Text.ElideRight
                            }

                            FlatButton {
                                text: qsTr("Start")
                                implicitHeight: Style.dp(26)
                                onClicked: tasksModel.startChecklistFromTemplate(modelData)
                            }

                            FlatButton {
                                text: "×"
                                danger: true
                                Accessible.name: qsTr("Delete template")
                                implicitWidth: Style.dp(26)
                                implicitHeight: Style.dp(26)
                                onClicked: {
                                    root.pendingDeleteTemplate = modelData;
                                    confirmDeleteTemplateDlg.ask(
                                        qsTr("Delete Template"),
                                        qsTr("Delete template '%1'?").arg(modelData),
                                        qsTr("Delete"),
                                        true
                                    );
                                }
                            }
                        }
                    }

                    ColumnLayout {
                        anchors.centerIn: parent
                        width: parent.width - Style.padMD() * 2
                        visible: tasksModel.checklistTemplates.length === 0
                        spacing: Style.padXS()

                        Text {
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            horizontalAlignment: Text.AlignHCenter
                            text: qsTr("No templates saved yet.")
                            color: theme.muted
                            font.pixelSize: Style.fs(12)
                        }
                        FlatButton {
                            Layout.alignment: Qt.AlignHCenter
                            text: qsTr("+ New Template")
                            implicitHeight: Style.dp(28)
                            onClicked: newTemplateDialog.open()
                        }
                    }
                }
            }
        }

        // Right Column: Active Checklist Items Runner
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            color: theme.cardBackground
            radius: Math.min(8, theme.radius)
            border.color: theme.border
            border.width: 1

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: Style.padBase()
                spacing: Style.padMD()

                Flow {
                    Layout.fillWidth: true
                    spacing: Style.padSM()

                    Text {
                        width: Math.max(Style.dp(200), parent.width * 0.45)
                        text: tasksModel.currentChecklistFile !== ""
                              ? tasksModel.currentChecklistTitle
                              : qsTr("Select or Start a Checklist")
                        color: theme.foreground
                        font.pixelSize: Style.fs(17)
                        font.bold: true
                        elide: Text.ElideRight
                    }

                    FlatButton {
                        visible: tasksModel.currentChecklistFile !== ""
                        text: Object.keys(root.selectedForExport).length > 0
                              ? qsTr("Export Selected (%1) to Tasks").arg(Object.keys(root.selectedForExport).length)
                              : qsTr("Export Unchecked to Tasks")
                        onClicked: root.exportSelected()
                    }

                    FlatButton {
                        visible: tasksModel.currentChecklistFile !== ""
                        text: qsTr("Open in $EDITOR")
                        onClicked: tasksModel.openChecklistInEditor(tasksModel.currentChecklistFile)
                    }
                }

                RowLayout {
                    visible: tasksModel.currentChecklistFile !== ""
                    Layout.fillWidth: true
                    spacing: Style.padSM()

                    Field {
                        id: newItemField
                        Layout.fillWidth: true
                        placeholderText: qsTr("Add new checklist item...")
                        onAccepted: addClItemBtn.clicked()
                    }
                    AccentButton {
                        id: addClItemBtn
                        text: qsTr("Add Item")
                        onClicked: {
                            if (tasksModel.addChecklistItem(newItemField.text))
                                newItemField.text = "";
                        }
                    }
                }

                ListView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: Style.padXS()
                    model: tasksModel.currentChecklistItems

                    delegate: Rectangle {
                        width: ListView.view.width
                        height: Style.dp(40)
                        radius: Math.min(4, theme.radius)
                        color: theme.darkerBackground
                        border.color: root.selectedForExport[modelData.index] ? theme.accent : theme.border
                        border.width: 1

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: Style.padSM()
                            anchors.rightMargin: Style.padSM()
                            spacing: Style.padSM()

                            ChoiceButton {
                                visible: modelData.isCheckbox
                                text: modelData.checked ? "✔" : " "
                                Accessible.name: modelData.checked ? qsTr("Mark unchecked: %1").arg(modelData.text) : qsTr("Mark checked: %1").arg(modelData.text)
                                active: modelData.checked
                                implicitWidth: Style.dp(34)
                                implicitHeight: Style.dp(28)
                                onClicked: tasksModel.toggleChecklistItem(modelData.index)
                            }

                            Text {
                                Layout.fillWidth: true
                                text: modelData.text
                                color: modelData.checked ? theme.muted : theme.foreground
                                font.strikeout: modelData.checked
                                font.pixelSize: Style.fs(14)
                                elide: Text.ElideRight

                                MouseArea {
                                    anchors.fill: parent
                                    onClicked: {
                                        if (modelData.isCheckbox)
                                            tasksModel.toggleChecklistItem(modelData.index);
                                    }
                                }
                            }

                            FlatButton {
                                visible: modelData.isCheckbox && !modelData.checked
                                text: root.selectedForExport[modelData.index] ? qsTr("Selected") : qsTr("Select")
                                active: !!root.selectedForExport[modelData.index]
                                implicitHeight: Style.dp(26)
                                onClicked: root.toggleExportSelection(modelData.index)
                            }

                            FlatButton {
                                text: "×"
                                danger: true
                                Accessible.name: qsTr("Remove checklist item")
                                implicitWidth: Style.dp(28)
                                implicitHeight: Style.dp(26)
                                onClicked: {
                                    root.pendingDeleteItemIndex = modelData.index;
                                    confirmDeleteItemDlg.ask(
                                        qsTr("Remove Checklist Item"),
                                        qsTr("Remove '%1' from this checklist?").arg(modelData.text),
                                        qsTr("Remove"),
                                        true
                                    );
                                }
                            }
                        }
                    }

                    Text {
                        anchors.centerIn: parent
                        width: parent.width - Style.padMD() * 2
                        wrapMode: Text.WordWrap
                        horizontalAlignment: Text.AlignHCenter
                        visible: tasksModel.currentChecklistFile === "" || tasksModel.currentChecklistItems.length === 0
                        text: tasksModel.currentChecklistFile === ""
                              ? qsTr("Pick an active checklist on the left or start one from a template.")
                              : qsTr("No items in this checklist yet.")
                        color: theme.muted
                        font.pixelSize: Style.fs(14)
                    }
                }
            }
        }
    }

    // Blank Checklist Dialog
    Dialog {
        id: blankDialog
        modal: true
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(Style.dp(500), root.width - Style.dp(48))
        padding: Style.padXL()
        closePolicy: Popup.CloseOnEscape
        background: Rectangle {
            color: theme.panel
            radius: Math.min(8, theme.radius)
            border.color: theme.border
            border.width: 1
        }
        onOpened: Qt.callLater(function() { blankNameField.forceActiveFocus(); })

        contentItem: ColumnLayout {
            LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
            LayoutMirroring.childrenInherit: true
            spacing: Style.padMD()
            Text { text: qsTr("New Blank Checklist"); color: theme.foreground; font.pixelSize: Style.fs(18); font.bold: true }
            Field { id: blankNameField; Layout.fillWidth: true; placeholderText: qsTr("Checklist name") }
            NotesField {
                id: blankItemsField
                Layout.fillWidth: true
                implicitHeight: Style.dp(160)
                placeholderText: qsTr("One item per line...")
            }
            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                FlatButton { text: qsTr("Cancel"); onClicked: blankDialog.close() }
                AccentButton {
                    text: qsTr("Create")
                    onClicked: {
                        if (tasksModel.createBlankChecklist(blankNameField.text, blankItemsField.text))
                            blankDialog.close();
                    }
                }
            }
        }
    }

    // Template Dialog
    Dialog {
        id: templateDialog
        modal: true
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(Style.dp(500), root.width - Style.dp(48))
        padding: Style.padXL()
        closePolicy: Popup.CloseOnEscape
        background: Rectangle {
            color: theme.panel
            radius: Math.min(8, theme.radius)
            border.color: theme.border
            border.width: 1
        }
        onOpened: Qt.callLater(function() { tplNameField.forceActiveFocus(); })

        contentItem: ColumnLayout {
            LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
            LayoutMirroring.childrenInherit: true
            spacing: Style.padMD()
            Text { text: qsTr("Save Checklist Template"); color: theme.foreground; font.pixelSize: Style.fs(18); font.bold: true }
            Field { id: tplNameField; Layout.fillWidth: true; placeholderText: qsTr("Template name (e.g. weekly-review)") }
            NotesField {
                id: tplItemsField
                Layout.fillWidth: true
                implicitHeight: Style.dp(160)
                placeholderText: qsTr("One checklist item per line...")
            }
            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                FlatButton { text: qsTr("Cancel"); onClicked: templateDialog.close() }
                AccentButton {
                    text: qsTr("Save")
                    onClicked: {
                        if (tasksModel.saveChecklistTemplate(tplNameField.text, tplItemsField.text))
                            templateDialog.close();
                    }
                }
            }
        }
    }

    ConfirmDialog {
        id: confirmDeleteChecklistDlg
        onConfirmed: tasksModel.deleteActiveChecklist(root.pendingDeleteChecklist)
    }

    ConfirmDialog {
        id: confirmDeleteTemplateDlg
        onConfirmed: tasksModel.deleteChecklistTemplate(root.pendingDeleteTemplate)
    }

    ConfirmDialog {
        id: confirmDeleteItemDlg
        onConfirmed: tasksModel.removeChecklistItem(root.pendingDeleteItemIndex)
    }
}
