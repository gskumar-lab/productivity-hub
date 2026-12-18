import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Style.js" as Style

Item {
    id: root

    property bool activeTab: false
    property string subMode: "vault" // vault, search, tags, quick
    property string viewStyle: "split" // preview, edit, split
    property bool readingFullscreen: false
    property string preFullscreenViewStyle: "split"
    property bool noteDirty: false
    property string pendingDeleteNote: ""
    property string pendingEditQuickRaw: ""
    property string pendingDeleteQuickRaw: ""
    property string pendingOpenNotePath: ""
    property int pendingOpenNoteLine: 0
    property bool pendingOpenNewNote: false

    readonly property bool modalOpen: newNoteDialog.visible || editQuickDialog.visible
                                      || confirmDeleteNoteDlg.visible || confirmDeleteQuickDlg.visible
                                      || confirmDiscardDirtyDlg.visible

    function openNewNoteDialog() {
        if (noteDirty) {
            pendingOpenNewNote = true;
            confirmDiscardDirtyDlg.ask(
                qsTr("Unsaved Changes"),
                qsTr("Discard unsaved changes to '%1'?").arg(notesModel.currentNotePath),
                qsTr("Discard"),
                true
            );
            return;
        }
        newNoteTitleField.text = "";
        newNoteFolderField.text = notesModel.folderFilter !== "" ? notesModel.folderFilter : ".";
        newNoteDialog.open();
    }

    function performSelectNote(relPath, lineNumber) {
        notesModel.openNote(relPath, lineNumber || 0);
        editorArea.text = notesModel.currentNoteContent;
        noteDirty = false;
        subMode = "vault";
        if (lineNumber > 0) {
            Qt.callLater(function() {
                var lines = editorArea.text.split("\n");
                var pos = 0;
                for (var i = 0; i < Math.min(lineNumber - 1, lines.length); ++i)
                    pos += lines[i].length + 1;
                editorArea.cursorPosition = Math.min(pos, editorArea.text.length);
            });
        } else {
            editorFlick.contentY = 0;
            previewFlick.contentY = 0;
        }
    }

    function selectNote(relPath, lineNumber) {
        if (noteDirty && relPath !== notesModel.currentNotePath) {
            pendingOpenNewNote = false;
            pendingOpenNotePath = relPath;
            pendingOpenNoteLine = lineNumber || 0;
            confirmDiscardDirtyDlg.ask(
                qsTr("Unsaved Changes"),
                qsTr("Discard unsaved changes to '%1'?").arg(notesModel.currentNotePath),
                qsTr("Discard"),
                true
            );
            return;
        }
        performSelectNote(relPath, lineNumber);
    }

    function saveIfEditing() {
        if (notesModel.currentNotePath !== "" && noteDirty) {
            notesModel.saveCurrentNote(editorArea.text);
            noteDirty = false;
        }
    }

    function setReadingFullscreen(enable) {
        if (enable) {
            if (notesModel.currentNotePath === "")
                return;
            if (!readingFullscreen) {
                preFullscreenViewStyle = viewStyle;
                viewStyle = "preview";
                subMode = "vault";
                readingFullscreen = true;
            }
        } else if (readingFullscreen) {
            readingFullscreen = false;
            viewStyle = preFullscreenViewStyle;
        }
    }

    onActiveTabChanged: {
        if (!activeTab && readingFullscreen)
            setReadingFullscreen(false);
    }

    Shortcut {
        sequence: "F11"
        context: Qt.ApplicationShortcut
        enabled: root.activeTab && !mainWindow.modalDialogOpen && notesModel.currentNotePath !== ""
        onActivated: root.setReadingFullscreen(!root.readingFullscreen)
    }

    Shortcut {
        sequence: "Escape"
        context: Qt.ApplicationShortcut
        enabled: root.activeTab && root.readingFullscreen && !mainWindow.modalDialogOpen
        onActivated: root.setReadingFullscreen(false)
    }

    Connections {
        target: notesModel
        function onCurrentNoteChanged() {
            if (!root.noteDirty)
                editorArea.text = notesModel.currentNoteContent;
            if (notesModel.currentNotePath === "" && root.readingFullscreen)
                root.setReadingFullscreen(false);
        }
    }

    Shortcut {
        sequence: "Ctrl+S"
        context: Qt.ApplicationShortcut
        enabled: root.activeTab && !mainWindow.modalDialogOpen && notesModel.currentNotePath !== ""
        onActivated: root.saveIfEditing()
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: Style.padBase()

        // Top Mode Bar
        Rectangle {
            visible: !root.readingFullscreen
            Layout.fillWidth: true
            implicitHeight: topRow.implicitHeight + Style.padMD() * 2
            color: theme.cardBackground
            radius: Math.min(8, theme.radius)
            border.color: theme.border
            border.width: 1

            Flow {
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
                    text: qsTr("Quick Notes (%1)").arg(notesModel.quickNotes.length)
                    active: root.subMode === "quick"
                    onClicked: root.subMode = "quick"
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

                AccentButton {
                    text: qsTr("+ New Note")
                    onClicked: root.openNewNoteDialog()
                }
                AccentButton {
                    text: qsTr("+ Quick Note")
                    onClicked: quickNotePopup.openCapture()
                }
            }
        }

        // 1. Vault View (resizable sidebar + editor/preview)
        SplitView {
            id: vaultSplit
            visible: root.subMode === "vault"
            Layout.fillWidth: true
            Layout.fillHeight: true
            orientation: Qt.Horizontal

            handle: Rectangle {
                implicitWidth: Style.dp(6)
                color: SplitHandle.pressed ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.35)
                     : SplitHandle.hovered ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.15)
                     : "transparent"
                Rectangle {
                    anchors.centerIn: parent
                    width: 2
                    height: Style.dp(36)
                    radius: 1
                    color: SplitHandle.hovered || SplitHandle.pressed ? theme.accent : theme.border
                }
            }

            // Left: Folder Filter + Notes List
            Rectangle {
                visible: !root.readingFullscreen
                SplitView.preferredWidth: Math.min(Style.dp(300), root.width * 0.30)
                SplitView.minimumWidth: Style.dp(200)
                SplitView.maximumWidth: root.width * 0.50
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
                                activeFocusOnTab: true
                                onClicked: notesModel.folderFilter = (modelData === "." ? "" : modelData)
                                Keys.onReturnPressed: notesModel.folderFilter = (modelData === "." ? "" : modelData)
                                Keys.onSpacePressed: notesModel.folderFilter = (modelData === "." ? "" : modelData)
                                Chip {
                                    id: fChip
                                    text: modelData === "." ? qsTr("All") : modelData
                                    active: (modelData === "." && notesModel.folderFilter === "")
                                            || notesModel.folderFilter === modelData
                                    focused: parent.activeFocus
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
                            border.color: activeFocus ? theme.foreground : (modelData === notesModel.currentNotePath ? theme.accent : theme.border)
                            border.width: activeFocus ? 2 : 1
                            activeFocusOnTab: true
                            Keys.onReturnPressed: root.selectNote(modelData, 0)
                            Keys.onSpacePressed: root.selectNote(modelData, 0)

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

                        ColumnLayout {
                            anchors.centerIn: parent
                            visible: notesModel.notes.length === 0
                            spacing: Style.padSM()

                            Text {
                                Layout.alignment: Qt.AlignHCenter
                                text: qsTr("No Markdown notes found.")
                                color: theme.muted
                                font.pixelSize: Style.fs(13)
                            }
                            FlatButton {
                                Layout.alignment: Qt.AlignHCenter
                                text: qsTr("+ New Note")
                                onClicked: {
                                    newNoteTitleField.text = "";
                                    newNoteFolderField.text = "";
                                    newNoteDialog.open();
                                }
                            }
                        }
                    }
                }
            }

            // Right: Editor & Markdown Preview
            Rectangle {
                SplitView.fillWidth: true
                color: theme.cardBackground
                radius: Math.min(8, theme.radius)
                border.color: theme.border
                border.width: 1

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: Style.padBase()
                    spacing: Style.padSM()

                    Flow {
                        id: editorHeaderFlow
                        Layout.fillWidth: true
                        spacing: Style.padXS()

                        Text {
                            width: Math.max(Style.dp(180), editorHeaderFlow.width * 0.35)
                            text: notesModel.currentNotePath !== ""
                                  ? notesModel.currentNotePath + (root.noteDirty ? " *" : "")
                                  : qsTr("Select a note")
                            color: root.noteDirty ? theme.yellow : theme.foreground
                            font.pixelSize: Style.fs(14)
                            font.bold: true
                            elide: Text.ElideMiddle
                        }

                        ChoiceButton { text: qsTr("Preview"); active: root.viewStyle === "preview"; onClicked: root.viewStyle = "preview" }
                        ChoiceButton { text: qsTr("Split"); active: root.viewStyle === "split"; onClicked: root.viewStyle = "split" }
                        ChoiceButton { text: qsTr("Edit"); active: root.viewStyle === "edit"; onClicked: root.viewStyle = "edit" }

                        ChoiceButton {
                            visible: notesModel.currentNotePath !== ""
                            text: root.readingFullscreen ? qsTr("Exit Full Screen") : qsTr("Full Screen")
                            active: root.readingFullscreen
                            onClicked: root.setReadingFullscreen(!root.readingFullscreen)
                        }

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

                    SplitView {
                        id: noteSplitView
                        visible: notesModel.currentNotePath !== ""
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        orientation: Qt.Horizontal

                        handle: Rectangle {
                            implicitWidth: Style.dp(8)
                            color: SplitHandle.pressed ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.35)
                                 : SplitHandle.hovered ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.15)
                                 : "transparent"
                            Rectangle {
                                anchors.centerIn: parent
                                width: 2
                                height: Style.dp(36)
                                radius: 1
                                color: SplitHandle.hovered || SplitHandle.pressed ? theme.accent : theme.border
                            }
                        }

                        ColumnLayout {
                            visible: root.viewStyle === "edit" || root.viewStyle === "split"
                            SplitView.preferredWidth: noteSplitView.width * 0.5
                            SplitView.minimumWidth: Style.dp(180)
                            SplitView.fillWidth: root.viewStyle === "edit"
                            spacing: Style.padXS()

                            Text {
                                visible: root.viewStyle === "split"
                                text: qsTr("Markdown Editor")
                                color: theme.muted
                                font.pixelSize: Style.fs(11)
                                font.bold: true
                            }

                            Rectangle {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                color: theme.isDark ? Qt.rgba(1, 1, 1, 0.04) : Qt.rgba(0, 0, 0, 0.04)
                                radius: Math.min(4, theme.radius)
                                border.width: 1
                                border.color: editorArea.activeFocus ? theme.accent : theme.border

                                Flickable {
                                    id: editorFlick
                                    anchors.fill: parent
                                    contentWidth: width
                                    contentHeight: Math.max(height, editorArea.contentHeight + Style.dp(24))
                                    boundsBehavior: Flickable.StopAtBounds
                                    clip: true
                                    ScrollBar.vertical: ScrollBar {
                                        policy: ScrollBar.AsNeeded
                                    }

                                    TextEdit {
                                        id: editorArea
                                        width: editorFlick.width - Style.dp(12)
                                        height: editorFlick.contentHeight
                                        color: theme.foreground
                                        selectionColor: theme.selection
                                        selectedTextColor: theme.foreground
                                        font.pixelSize: Style.fs(14)
                                        font.family: "monospace"
                                        leftPadding: Style.dp(12)
                                        rightPadding: Style.dp(12)
                                        topPadding: Style.dp(10)
                                        bottomPadding: Style.dp(10)
                                        selectByMouse: true
                                        wrapMode: TextEdit.Wrap
                                        onTextChanged: {
                                            if (text !== notesModel.currentNoteContent)
                                                root.noteDirty = true;
                                        }
                                        onCursorRectangleChanged: {
                                            var r = cursorRectangle;
                                            if (editorFlick.contentY >= r.y)
                                                editorFlick.contentY = Math.max(0, r.y - Style.dp(8));
                                            else if (editorFlick.contentY + editorFlick.height <= r.y + r.height)
                                                editorFlick.contentY = Math.min(editorFlick.contentHeight - editorFlick.height,
                                                                                r.y + r.height - editorFlick.height + Style.dp(8));
                                        }
                                    }
                                }
                            }
                        }

                        ColumnLayout {
                            visible: root.viewStyle === "preview" || root.viewStyle === "split"
                            SplitView.fillWidth: true
                            SplitView.minimumWidth: Style.dp(180)
                            spacing: Style.padXS()

                            Text {
                                visible: root.viewStyle === "split"
                                text: qsTr("Rendered Preview")
                                color: theme.muted
                                font.pixelSize: Style.fs(11)
                                font.bold: true
                            }

                            Rectangle {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                color: theme.darkerBackground
                                radius: Math.min(4, theme.radius)
                                border.color: theme.border
                                border.width: 1

                                Flickable {
                                    id: previewFlick
                                    anchors.fill: parent
                                    anchors.margins: Style.padMD()
                                    contentWidth: width
                                    contentHeight: previewText.implicitHeight
                                    boundsBehavior: Flickable.StopAtBounds
                                    clip: true
                                    ScrollBar.vertical: ScrollBar {
                                        policy: ScrollBar.AsNeeded
                                    }

                                    Text {
                                        id: previewText
                                        width: previewFlick.width - Style.dp(8)
                                        textFormat: Text.MarkdownText
                                        text: editorArea.text
                                        color: theme.foreground
                                        font.pixelSize: Style.fs(14)
                                        wrapMode: Text.WordWrap
                                    }
                                }
                            }
                        }
                    }

                    RowLayout {
                        visible: notesModel.currentNotePath !== ""
                        Layout.fillWidth: true
                        spacing: Style.padSM()

                        Text {
                            text: {
                                var txt = editorArea.text || "";
                                var trimmed = txt.trim();
                                var words = trimmed === "" ? 0 : trimmed.split(/\s+/).length;
                                var lines = txt === "" ? 0 : txt.split("\n").length;
                                return qsTr("%1 words  ·  %2 lines  ·  %3 chars")
                                    .arg(words).arg(lines).arg(txt.length);
                            }
                            color: theme.muted
                            font.pixelSize: Style.fs(11)
                            Layout.fillWidth: true
                        }

                        Text {
                            text: root.noteDirty ? qsTr("● Unsaved changes") : qsTr("Saved")
                            color: root.noteDirty ? theme.yellow : theme.green
                            font.pixelSize: Style.fs(11)
                            font.bold: root.noteDirty
                        }
                    }

                    Item {
                        visible: notesModel.currentNotePath === ""
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Text {
                            anchors.centerIn: parent
                            width: parent.width - Style.padMD() * 2
                            wrapMode: Text.WordWrap
                            horizontalAlignment: Text.AlignHCenter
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
                    placeholderText: qsTr("Full-text search across notes and quick notes...")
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
                        border.color: activeFocus ? theme.foreground : theme.border
                        border.width: activeFocus ? 2 : 1
                        activeFocusOnTab: true
                        function activateResult() {
                            if (modelData.isQuickNote) {
                                notesModel.quickSearchQuery = notesModel.searchQuery;
                                root.subMode = "quick";
                            } else {
                                root.selectNote(modelData.relPath, modelData.line);
                            }
                        }
                        Keys.onReturnPressed: activateResult()
                        Keys.onSpacePressed: activateResult()

                        MouseArea {
                            anchors.fill: parent
                            onClicked: parent.activateResult()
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
                        border.color: activeFocus ? theme.foreground : (modelData.tag === notesModel.selectedTag ? theme.accent : theme.border)
                        border.width: activeFocus ? 2 : 1
                        activeFocusOnTab: true
                        Keys.onReturnPressed: notesModel.selectedTag = modelData.tag
                        Keys.onSpacePressed: notesModel.selectedTag = modelData.tag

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
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }
                            Chip { text: modelData.count; active: modelData.tag === notesModel.selectedTag }
                        }
                    }

                    Text {
                        anchors.centerIn: parent
                        width: parent.width - Style.padMD() * 2
                        wrapMode: Text.WordWrap
                        horizontalAlignment: Text.AlignHCenter
                        visible: notesModel.tags.length === 0
                        text: qsTr("No #tags found in notes.")
                        color: theme.muted
                        font.pixelSize: Style.fs(13)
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
                        border.color: activeFocus ? theme.foreground : theme.border
                        border.width: activeFocus ? 2 : 1
                        activeFocusOnTab: true
                        Keys.onReturnPressed: root.selectNote(modelData, 0)
                        Keys.onSpacePressed: root.selectNote(modelData, 0)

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
                        width: parent.width - Style.padMD() * 2
                        wrapMode: Text.WordWrap
                        horizontalAlignment: Text.AlignHCenter
                        visible: notesModel.selectedTag === "" || notesModel.tagFilteredNotes.length === 0
                        text: notesModel.selectedTag === ""
                              ? qsTr("Select a #tag on the left to browse matching notes.")
                              : qsTr("No notes match this tag.")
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
                        implicitHeight: qnRow.implicitHeight + Style.padXS() * 2
                        radius: Math.min(4, theme.radius)
                        color: theme.darkerBackground
                        border.color: theme.border
                        border.width: 1

                        RowLayout {
                            id: qnRow
                            anchors.fill: parent
                            anchors.topMargin: Style.padXS()
                            anchors.bottomMargin: Style.padXS()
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
                                text: "×"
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
        width: Math.min(Style.dp(500), root.width - Style.dp(48))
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
            LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
            LayoutMirroring.childrenInherit: true
            spacing: Style.padMD()
            Text { text: qsTr("New Markdown Note"); color: theme.foreground; font.pixelSize: Style.fs(18); font.bold: true }
            Field {
                id: newNoteTitleField
                Layout.fillWidth: true
                placeholderText: qsTr("Note Title")
                onAccepted: newNoteFolderField.forceActiveFocus()
            }
            Field {
                id: newNoteFolderField
                Layout.fillWidth: true
                placeholderText: qsTr("Folder (. for root, or type new folder)")
                onAccepted: createNoteBtn.clicked()
            }

            Flow {
                Layout.fillWidth: true
                spacing: Style.padXS()
                Repeater {
                    model: notesModel.folders
                    delegate: MouseArea {
                        implicitWidth: nfChip.implicitWidth
                        implicitHeight: nfChip.implicitHeight
                        cursorShape: Qt.PointingHandCursor
                        activeFocusOnTab: true
                        onClicked: newNoteFolderField.text = modelData
                        Keys.onReturnPressed: newNoteFolderField.text = modelData
                        Keys.onSpacePressed: newNoteFolderField.text = modelData
                        Chip { id: nfChip; text: modelData; active: newNoteFolderField.text === modelData; focused: parent.activeFocus }
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                FlatButton { text: qsTr("Cancel"); onClicked: newNoteDialog.close() }
                AccentButton {
                    id: createNoteBtn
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
        width: Math.min(Style.dp(500), root.width - Style.dp(48))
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
            LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
            LayoutMirroring.childrenInherit: true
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

    ConfirmDialog {
        id: confirmDiscardDirtyDlg
        onConfirmed: {
            root.noteDirty = false;
            if (root.pendingOpenNewNote) {
                root.pendingOpenNewNote = false;
                root.openNewNoteDialog();
            } else {
                root.performSelectNote(root.pendingOpenNotePath, root.pendingOpenNoteLine);
            }
        }
    }
}
