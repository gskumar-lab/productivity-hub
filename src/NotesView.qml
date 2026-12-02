import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Style.js" as Style

Item {
    id: root

    property bool activeTab: false
    property string subMode: "vault" // vault, search, tags, quick
    property string viewStyle: "split" // preview, edit, split
    property bool noteDirty: false
    property string pendingDeleteNote: ""
    property string pendingEditQuickRaw: ""
    property string pendingDeleteQuickRaw: ""

    readonly property bool modalOpen: newNoteDialog.visible || editQuickDialog.visible
                                      || confirmDeleteNoteDlg.visible || confirmDeleteQuickDlg.visible

    function openNewNoteDialog() {
        newNoteTitleField.text = "";
        newNoteFolderField.text = notesModel.folderFilter !== "" ? notesModel.folderFilter : ".";
        newNoteDialog.open();
    }

    function selectNote(relPath, lineNumber) {
        notesModel.openNote(relPath, lineNumber || 0);
        editorArea.text = notesModel.currentNoteContent;
        noteDirty = false;
        subMode = "vault";
    }

    function saveIfEditing() {
        if (notesModel.currentNotePath !== "" && noteDirty) {
            notesModel.saveCurrentNote(editorArea.text);
            noteDirty = false;
        }
    }

    Connections {
        target: notesModel
        function onCurrentNoteChanged() {
            if (!root.noteDirty)
                editorArea.text = notesModel.currentNoteContent;
        }
    }

    Shortcut {
        sequence: "Ctrl+S"
        context: Qt.ApplicationShortcut
        enabled: root.activeTab && notesModel.currentNotePath !== ""
        onActivated: root.saveIfEditing()
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: Style.padBase()

        // Top Mode Bar
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: topRow.implicitHeight + Style.padMD() * 2
            color: theme.cardBackground
            radius: Math.min(8, theme.radius)
            border.color: theme.border
            border.width: 1

            RowLayout {
                id: topRow
                anchors.fill: parent
                anchors.margins: Style.padMD()
                spacing: Style.padSM()

                ChoiceButton {
                    text: qsTr("Vault (%1)").arg(notesModel.notes.length)
                    active: root.subMode === "vault"
                    onClicked: root.subMode = "vault"
                }
                ChoiceButton {
                    text: qsTr("Search")
                    active: root.subMode === "search"
                    onClicked: root.subMode = "search"
                }
                ChoiceButton {
                    text: qsTr("Tags (%1)").arg(notesModel.tags.length)
                    active: root.subMode === "tags"
                    onClicked: root.subMode = "tags"
                }
                ChoiceButton {
                    text: qsTr("Quick Notes (%1)").arg(notesModel.quickNotes.length)
                    active: root.subMode === "quick"
                    onClicked: root.subMode = "quick"
                }

                Item { Layout.fillWidth: true }

                AccentButton {
                    text: qsTr("+ New Note")
                    onClicked: root.openNewNoteDialog()
                }
                FlatButton {
                    text: qsTr("Quick Note")
                    onClicked: quickNotePopup.openCapture()
                }
            }
        }

        // 1. Vault View
        RowLayout {
            visible: root.subMode === "vault"
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: Style.padBase()

            // Left: Folder Filter + Notes List
            Rectangle {
                Layout.preferredWidth: Math.max(Style.dp(280), parent.width * 0.30)
                Layout.fillHeight: true
                color: theme.cardBackground
                radius: Math.min(8, theme.radius)
                border.color: theme.border
                border.width: 1

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: Style.padBase()
                    spacing: Style.padSM()

                    Text {
                        text: qsTr("Folders")
                        color: theme.muted
                        font.pixelSize: Style.fs(11)
                        font.bold: true
                    }

                    Flow {
                        Layout.fillWidth: true
                        spacing: Style.padXS()
                        Repeater {
                            model: notesModel.folders
                            delegate: MouseArea {
                                implicitWidth: fChip.implicitWidth
                                implicitHeight: fChip.implicitHeight
                                cursorShape: Qt.PointingHandCursor
                                onClicked: notesModel.folderFilter = (modelData === "." ? "" : modelData)
                                Chip {
                                    id: fChip
                                    text: modelData === "." ? qsTr("All") : modelData
                                    active: (modelData === "." && notesModel.folderFilter === "")
                                            || notesModel.folderFilter === modelData
                                }
                            }
                        }
                    }

                    Rectangle { Layout.fillWidth: true; height: 1; color: theme.border }

                    ListView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: Style.padXS()
                        model: notesModel.notes

                        delegate: Rectangle {
                            width: ListView.view.width
                            height: Style.dp(40)
                            radius: Math.min(4, theme.radius)
                            color: modelData === notesModel.currentNotePath
                                   ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.14)
                                   : theme.darkerBackground
                            border.color: modelData === notesModel.currentNotePath ? theme.accent : theme.border
                            border.width: 1

                            MouseArea {
                                anchors.fill: parent
                                onClicked: root.selectNote(modelData, 0)
                            }

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: Style.padSM()
                                anchors.rightMargin: Style.padSM()
                                Text {
                                    Layout.fillWidth: true
                                    text: modelData
                                    color: theme.foreground
                                    font.pixelSize: Style.fs(12)
                                    elide: Text.ElideMiddle
                                }
                            }
                        }

                        Text {
                            anchors.centerIn: parent
                            visible: notesModel.notes.length === 0
                            text: qsTr("No Markdown notes found.")
                            color: theme.muted
                            font.pixelSize: Style.fs(13)
                        }
                    }
                }
            }

            // Right: Editor & Markdown Preview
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
                    spacing: Style.padSM()

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Style.padXS()

                        Text {
                            text: notesModel.currentNotePath !== ""
                                  ? notesModel.currentNotePath + (root.noteDirty ? " *" : "")
                                  : qsTr("Select a note")
                            color: theme.foreground
                            font.pixelSize: Style.fs(14)
                            font.bold: true
                            Layout.fillWidth: true
                            elide: Text.ElideMiddle
                        }

                        ChoiceButton { text: qsTr("Preview"); active: root.viewStyle === "preview"; onClicked: root.viewStyle = "preview" }
                        ChoiceButton { text: qsTr("Split"); active: root.viewStyle === "split"; onClicked: root.viewStyle = "split" }
                        ChoiceButton { text: qsTr("Edit"); active: root.viewStyle === "edit"; onClicked: root.viewStyle = "edit" }

                        AccentButton {
                            visible: notesModel.currentNotePath !== ""
                            enabled: root.noteDirty
                            text: qsTr("Save")
                            onClicked: root.saveIfEditing()
                        }

                        FlatButton {
                            visible: notesModel.currentNotePath !== ""
                            text: qsTr("$EDITOR")
                            onClicked: notesModel.openNoteInEditor(notesModel.currentNotePath, notesModel.currentHighlightLine)
                        }

                        FlatButton {
                            visible: notesModel.currentNotePath !== ""
                            text: qsTr("Delete")
                            danger: true
                            onClicked: {
                                root.pendingDeleteNote = notesModel.currentNotePath;
                                confirmDeleteNoteDlg.ask(
                                    qsTr("Delete Note"),
                                    qsTr("Delete '%1' permanently?").arg(root.pendingDeleteNote),
                                    qsTr("Delete"),
                                    true
                                );
                            }
                        }
                    }

                    Text {
                        visible: notesModel.currentNotePath !== "" && notesModel.currentHighlightLine > 0
                        text: qsTr("Matched line %1").arg(notesModel.currentHighlightLine)
                        color: theme.accent
                        font.pixelSize: Style.fs(11)
                    }

                    RowLayout {
                        visible: notesModel.currentNotePath !== ""
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        spacing: Style.padMD()

                        NotesField {
                            id: editorArea
                            visible: root.viewStyle === "edit" || root.viewStyle === "split"
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            onTextChanged: {
                                if (text !== notesModel.currentNoteContent)
                                    root.noteDirty = true;
                            }
                        }

                        Rectangle {
                            visible: root.viewStyle === "preview" || root.viewStyle === "split"
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            color: theme.darkerBackground
                            radius: Math.min(4, theme.radius)
                            border.color: theme.border
                            border.width: 1

                            Flickable {
                                anchors.fill: parent
                                anchors.margins: Style.padMD()
                                contentWidth: width
                                contentHeight: previewText.implicitHeight
                                clip: true

                                Text {
                                    id: previewText
                                    width: parent.width
                                    textFormat: Text.MarkdownText
                                    text: editorArea.text
                                    color: theme.foreground
                                    font.pixelSize: Style.fs(14)
                                    wrapMode: Text.WordWrap
                                }
                            }
                        }
                    }

                    Item {
                        visible: notesModel.currentNotePath === ""
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Text {
                            anchors.centerIn: parent
                            text: qsTr("Pick a note on the left or create a new Markdown note.")
                            color: theme.muted
                            font.pixelSize: Style.fs(14)
                        }
                    }
                }
            }
        }

        // 2. Full-Text Search View
        Rectangle {
            visible: root.subMode === "search"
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

                Field {
                    Layout.fillWidth: true
                    placeholderText: qsTr("Full-text search across all Markdown notes...")
                    text: notesModel.searchQuery
                    onTextChanged: notesModel.searchQuery = text
                }

                ListView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: Style.padXS()
                    model: notesModel.searchResults

                    delegate: Rectangle {
                        width: ListView.view.width
                        height: Style.dp(50)
                        radius: Math.min(4, theme.radius)
                        color: theme.darkerBackground
                        border.color: theme.border
                        border.width: 1

                        MouseArea {
                            anchors.fill: parent
                            onClicked: root.selectNote(modelData.relPath, modelData.line)
                        }

                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: Style.padSM()
                            spacing: 2
                            Text {
                                text: modelData.relPath + ":" + modelData.line
                                color: theme.accent
                                font.pixelSize: Style.fs(12)
                                font.bold: true
                                elide: Text.ElideRight
                            }
                            Text {
                                text: modelData.text
                                color: theme.foreground
                                font.pixelSize: Style.fs(12)
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }
                        }
                    }

                    Text {
                        anchors.centerIn: parent
                        visible: notesModel.searchResults.length === 0
                        text: notesModel.searchQuery.trim() === ""
                              ? qsTr("Type to search across all notes.")
                              : qsTr("No matching lines found.")
                        color: theme.muted
                        font.pixelSize: Style.fs(14)
                    }
                }
            }
        }

        // 3. Tag Browser View
        RowLayout {
            visible: root.subMode === "tags"
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: Style.padBase()

            Rectangle {
                Layout.preferredWidth: Style.dp(280)
                Layout.fillHeight: true
                color: theme.cardBackground
                radius: Math.min(8, theme.radius)
                border.color: theme.border
                border.width: 1

                ListView {
                    anchors.fill: parent
                    anchors.margins: Style.padBase()
                    clip: true
                    spacing: Style.padXS()
                    model: notesModel.tags

                    delegate: Rectangle {
                        width: ListView.view.width
                        height: Style.dp(38)
                        radius: Math.min(4, theme.radius)
                        color: modelData.tag === notesModel.selectedTag
                               ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.14)
                               : theme.darkerBackground
                        border.color: modelData.tag === notesModel.selectedTag ? theme.accent : theme.border
                        border.width: 1

                        MouseArea {
                            anchors.fill: parent
                            onClicked: notesModel.selectedTag = modelData.tag
                        }

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: Style.padSM()
                            anchors.rightMargin: Style.padSM()
                            Text {
                                text: modelData.tag
                                color: theme.foreground
                                font.pixelSize: Style.fs(13)
                                Layout.fillWidth: true
                            }
                            Chip { text: modelData.count; active: modelData.tag === notesModel.selectedTag }
                        }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: theme.cardBackground
                radius: Math.min(8, theme.radius)
                border.color: theme.border
                border.width: 1

                ListView {
                    anchors.fill: parent
                    anchors.margins: Style.padBase()
                    clip: true
                    spacing: Style.padXS()
                    model: notesModel.tagFilteredNotes

                    delegate: Rectangle {
                        width: ListView.view.width
                        height: Style.dp(42)
                        radius: Math.min(4, theme.radius)
                        color: theme.darkerBackground
                        border.color: theme.border
                        border.width: 1

                        MouseArea {
                            anchors.fill: parent
                            onClicked: root.selectNote(modelData, 0)
                        }

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: Style.padMD()
                            anchors.rightMargin: Style.padMD()
                            Text {
                                text: modelData
                                color: theme.foreground
                                font.pixelSize: Style.fs(13)
                                Layout.fillWidth: true
                                elide: Text.ElideMiddle
                            }
                            Text {
                                text: qsTr("Open")
                                color: theme.accent
                                font.pixelSize: Style.fs(12)
                            }
                        }
                    }

                    Text {
                        anchors.centerIn: parent
                        visible: notesModel.selectedTag === ""
                        text: qsTr("Select a #tag on the left to browse matching notes.")
                        color: theme.muted
                        font.pixelSize: Style.fs(14)
                    }
                }
            }
        }

        // 4. Quick Notes View
        Rectangle {
            visible: root.subMode === "quick"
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

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Style.padSM()

                    Field {
                        id: quickCaptureField
                        Layout.fillWidth: true
                        placeholderText: qsTr("Jot a quick timestamped note...")
                        onAccepted: quickAddBtn.clicked()
                    }
                    AccentButton {
                        id: quickAddBtn
                        text: qsTr("Save Quick Note")
                        onClicked: {
                            if (notesModel.addQuickNote(quickCaptureField.text))
                                quickCaptureField.text = "";
                        }
                    }
                    Field {
                        Layout.preferredWidth: Style.dp(220)
                        placeholderText: qsTr("Filter quick notes...")
                        text: notesModel.quickSearchQuery
                        onTextChanged: notesModel.quickSearchQuery = text
                    }
                    FlatButton {
                        text: qsTr("$EDITOR")
                        onClicked: notesModel.openQuickNotesInEditor()
                    }
                }

                ListView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: Style.padXS()
                    model: notesModel.quickNotes

                    delegate: Rectangle {
                        width: ListView.view.width
                        height: Style.dp(46)
                        radius: Math.min(4, theme.radius)
                        color: theme.darkerBackground
                        border.color: theme.border
                        border.width: 1

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: Style.padMD()
                            anchors.rightMargin: Style.padSM()
                            spacing: Style.padSM()

                            Text {
                                visible: modelData.timestamp !== ""
                                text: modelData.timestamp
                                color: theme.muted
                                font.pixelSize: Style.fs(11)
                            }
                            Text {
                                Layout.fillWidth: true
                                text: modelData.text
                                color: theme.foreground
                                font.pixelSize: Style.fs(13)
                                elide: Text.ElideRight
                            }
                            AccentButton {
                                text: qsTr("Copy")
                                implicitHeight: Style.dp(28)
                                onClicked: notesModel.copyQuickNote(modelData.raw)
                            }
                            FlatButton {
                                text: qsTr("Edit")
                                implicitHeight: Style.dp(28)
                                onClicked: {
                                    root.pendingEditQuickRaw = modelData.raw;
                                    editQuickField.text = modelData.text;
                                    editQuickDialog.open();
                                }
                            }
                            FlatButton {
                                text: "✕"
                                danger: true
                                Accessible.name: qsTr("Delete quick note")
                                implicitWidth: Style.dp(28)
                                implicitHeight: Style.dp(28)
                                onClicked: {
                                    root.pendingDeleteQuickRaw = modelData.raw;
                                    confirmDeleteQuickDlg.ask(
                                        qsTr("Delete Quick Note"),
                                        qsTr("Delete '%1'?").arg(modelData.text),
                                        qsTr("Delete"),
                                        true
                                    );
                                }
                            }
                        }
                    }

                    Text {
                        anchors.centerIn: parent
                        visible: notesModel.quickNotes.length === 0
                        text: qsTr("No quick notes yet.")
                        color: theme.muted
                        font.pixelSize: Style.fs(14)
                    }
                }
            }
        }
    }

    // New Note Dialog
    Dialog {
        id: newNoteDialog
        modal: true
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(Style.dp(500), root.width - 48)
        padding: Style.padXL()
        closePolicy: Popup.CloseOnEscape
        background: Rectangle {
            color: theme.panel
            radius: Math.min(8, theme.radius)
            border.color: theme.border
            border.width: 1
        }
        onOpened: Qt.callLater(function() { newNoteTitleField.forceActiveFocus(); })

        contentItem: ColumnLayout {
            spacing: Style.padMD()
            Text { text: qsTr("New Markdown Note"); color: theme.foreground; font.pixelSize: Style.fs(18); font.bold: true }
            Field { id: newNoteTitleField; Layout.fillWidth: true; placeholderText: qsTr("Note Title") }
            Field { id: newNoteFolderField; Layout.fillWidth: true; placeholderText: qsTr("Folder (. for root, or type new folder)") }

            Flow {
                Layout.fillWidth: true
                spacing: Style.padXS()
                Repeater {
                    model: notesModel.folders
                    delegate: MouseArea {
                        implicitWidth: nfChip.implicitWidth
                        implicitHeight: nfChip.implicitHeight
                        cursorShape: Qt.PointingHandCursor
                        onClicked: newNoteFolderField.text = modelData
                        Chip { id: nfChip; text: modelData; active: newNoteFolderField.text === modelData }
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                FlatButton { text: qsTr("Cancel"); onClicked: newNoteDialog.close() }
                AccentButton {
                    text: qsTr("Create")
                    onClicked: {
                        if (notesModel.createNote(newNoteTitleField.text, newNoteFolderField.text)) {
                            editorArea.text = notesModel.currentNoteContent;
                            root.noteDirty = false;
                            root.subMode = "vault";
                            newNoteDialog.close();
                        }
                    }
                }
            }
        }
    }

    // Edit Quick Note Dialog
    Dialog {
        id: editQuickDialog
        modal: true
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(Style.dp(500), root.width - 48)
        padding: Style.padXL()
        closePolicy: Popup.CloseOnEscape
        background: Rectangle {
            color: theme.panel
            radius: Math.min(8, theme.radius)
            border.color: theme.border
            border.width: 1
        }
        onOpened: Qt.callLater(function() { editQuickField.forceActiveFocus(); })

        contentItem: ColumnLayout {
            spacing: Style.padMD()
            Text { text: qsTr("Edit Quick Note"); color: theme.foreground; font.pixelSize: Style.fs(18); font.bold: true }
            Field { id: editQuickField; Layout.fillWidth: true; onAccepted: saveQuickEditBtn.clicked() }
            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                FlatButton { text: qsTr("Cancel"); onClicked: editQuickDialog.close() }
                AccentButton {
                    id: saveQuickEditBtn
                    text: qsTr("Save")
                    onClicked: {
                        if (notesModel.editQuickNote(root.pendingEditQuickRaw, editQuickField.text))
                            editQuickDialog.close();
                    }
                }
            }
        }
    }

    ConfirmDialog {
        id: confirmDeleteNoteDlg
        onConfirmed: notesModel.deleteNote(root.pendingDeleteNote)
    }

    ConfirmDialog {
        id: confirmDeleteQuickDlg
        onConfirmed: notesModel.deleteQuickNote(root.pendingDeleteQuickRaw)
    }
}
