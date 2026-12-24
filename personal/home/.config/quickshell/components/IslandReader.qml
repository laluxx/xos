pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as QQC
import "../theme"
import "ReaderPolicy.js" as Policy

// One read-only document per surface. The caller owns content and identity;
// the reader owns transient selection, find state, and viewport position.
// Search indexes the rendered plain text only on demand, not the Markdown
// source. Streaming logs are coalesced and tail following yields to selection.
FocusScope {
    id: root
    property string documentText: ""
    property string documentKey: ""
    property bool markdown: false
    property bool monospace: !markdown
    property string fontFamily: monospace ? Theme.fontMono : Theme.fontFamily
    property int fontPixelSize: markdown ? Theme.fontSizeRegular : Theme.fontSizeSmall
    property bool streaming: false
    property bool followTail: false
    property int zoomOffset: 0
    readonly property int effectiveFontSize: Math.max(10, Math.min(30, fontPixelSize + zoomOffset))
    property bool searchOpen: false
    property bool caseSensitive: false
    property var matches: []
    property bool matchLimitReached: false
    property int matchIndex: -1
    property int publication: 0
    property int indexedPublication: -1
    property bool initialized: false
    property bool queryDirty: false
    property var pendingSearchRange: null
    property bool outlineOpen: false
    property var sections: []
    property int anchorPosition: 0
    property real anchorInset: 0
    property bool anchorPending: false
    property bool anchorTail: false
    property bool publishing: false
    readonly property int currentSection: Policy.sectionAt(sections, anchorPosition)
    readonly property real readingProgress: Policy.progress(view.contentY, view.contentHeight, view.height)
    readonly property bool compact: width < 420
    readonly property bool atTail: Policy.atEnd(view.contentY, view.contentHeight, view.height)
    readonly property bool truncated: documentText.length > 262144
    readonly property bool hasSelection: editor.selectionEnd > editor.selectionStart
    readonly property bool readingFocus: activeFocus
    readonly property int inset: Math.max(8, Theme.padding.normal)
    function zoom(delta: int): void {
        preserveLayout()
        zoomOffset = Math.max(10, Math.min(30, effectiveFontSize + delta)) - fontPixelSize
    }
    function focusDocument(): void { editor.forceActiveFocus() }
    function find(): void {
        if (compact) outlineOpen = false
        searchOpen = true; query.forceActiveFocus(); query.selectAll()
    }
    function dismissFind(): void {
        const selected = isSearchSelection()
        searchOpen = false; searchDelay.stop(); query.text = ""; matches = []; matchIndex = -1
        queryDirty = false; matchLimitReached = false; pendingSearchRange = null
        if (selected) editor.deselect()
        focusDocument()
    }
    function resetPosition(): void {
        scrollTo(0); editor.deselect(); matchIndex = -1
    }
    function scrollTo(value: real): void {
        anchorPending = false
        view.cancelFlick(); view.contentY = Policy.position(value, view.contentHeight, view.height)
        captureAnchor()
    }
    function captureAnchor(): void {
        if (!initialized || publishing || anchorPending || view.width <= 0) return
        anchorPosition = editor.positionAt(0, view.contentY)
        anchorInset = Math.max(0, view.contentY - editor.positionToRectangle(anchorPosition).y)
    }
    function queueAnchor(position: int, inset: real, tail: bool): void {
        anchorPosition = Math.max(0, position); anchorInset = inset; anchorTail = tail
        anchorPending = true
        Qt.callLater(restoreAnchor)
    }
    function preserveLayout(): void {
        if (initialized && !publishing && !anchorPending)
            queueAnchor(anchorPosition, anchorInset, followTail && atTail && !hasSelection && !searchOpen)
    }
    function restoreAnchor(): void {
        if (!anchorPending) return
        const rect = editor.positionToRectangle(Math.min(anchorPosition, editor.length))
        scrollTo(anchorTail ? view.contentHeight : rect.y + Math.min(anchorInset, Math.max(0, rect.height - 1)))
    }
    function isSearchSelection(): bool {
        const range = pendingSearchRange || matches[matchIndex]
        return !!range && editor.selectionStart === range[0] && editor.selectionEnd === range[1]
    }
    function invalidateQuery(): void {
        if (isSearchSelection()) editor.deselect()
        queryDirty = true; matches = []; matchIndex = -1; matchLimitReached = false; pendingSearchRange = null
        searchDelay.restart()
    }
    function selectMatch(index: int): void {
        if (index < 0 || index >= matches.length) return
        matchIndex = index
        const range = matches[index]
        editor.select(range[0], range[1])
        const rect = editor.positionToRectangle(range[0])
        scrollTo(Policy.reveal(view.contentY, view.contentHeight, view.height, rect.y, rect.y + rect.height, root.inset))
    }
    function jump(direction: int): void {
        if (indexedPublication !== publication || searchDelay.running) {
            searchDelay.stop(); rebuildSearch(direction, true); return
        }
        if (!matches.length) return
        selectMatch(Policy.step(matchIndex, matches.length, direction))
    }
    function rebuildSearch(direction: int, navigate: bool): void {
        if (!searchOpen) return
        const wasDirty = queryDirty
        const prior = !wasDirty && isSearchSelection() ? [editor.selectionStart, editor.selectionEnd] : null
        const result = Policy.matches(editor.getText(0, editor.length), query.text, caseSensitive)
        indexedPublication = publication
        queryDirty = false; pendingSearchRange = null
        matches = result.ranges; matchLimitReached = result.limited
        matchIndex = prior ? Policy.exactMatch(matches, prior[0], prior[1]) : -1
        if (navigate || wasDirty) selectMatch(Policy.step(matchIndex, matches.length, direction))
    }
    function jumpSection(index: int): void {
        if (index < 0 || index >= sections.length) return
        const rect = editor.positionToRectangle(sections[index].offset)
        scrollTo(rect.y)
        focusDocument()
    }
    function copyDocument(): void {
        const start = editor.selectionStart, end = editor.selectionEnd
        if (!hasSelection) editor.selectAll()
        editor.copy()
        if (start === end) editor.deselect()
        else editor.select(start, end)
    }
    function publish(reset: bool): void {
        if (!initialized) return
        let next = truncated ? (markdown ? documentText.slice(0,262144) : documentText.slice(-262144)) : documentText
        if (!markdown) next = next.replace(/\r\n?/g, "\n")
        if (truncated && !markdown && /^[\uDC00-\uDFFF]/.test(next)) next = next.slice(1)
        if (truncated && markdown && /[\uD800-\uDBFF]$/.test(next)) next = next.slice(0,-1)
        if (!reset && editor.textFormat === (markdown ? TextEdit.MarkdownText : TextEdit.PlainText) && lastPayload === next) return
        const tail = followTail && atTail && !hasSelection && !searchOpen
        captureAnchor()
        const previous = anchorPosition, inset = anchorInset, start = editor.selectionStart, end = editor.selectionEnd
        const searchSelected = isSearchSelection()
        const append = !reset && !markdown && next.startsWith(lastPayload)
        const retained = append ? lastPayload.length : !reset && streaming && !markdown ? Policy.overlap(lastPayload, next) : 0
        const shared = append || retained >= 32
        const dropped = lastPayload.length - retained
        const mapped = shared ? Policy.retainedOffset(previous, dropped, retained) : -1
        const mappedStart = shared ? Policy.retainedOffset(start, dropped, retained) : -1
        const mappedEnd = shared ? Policy.retainedOffset(end, dropped, retained) : -1
        const suffix = shared ? next.slice(retained) : ""
        publishing = true
        lastPayload = next
        if (shared) {
            if (dropped) editor.remove(0, dropped)
            if (suffix) editor.insert(editor.length, suffix)
        }
        else editor.text = next
        if (end > start && mappedStart >= 0 && mappedEnd >= mappedStart) {
            editor.select(mappedStart, mappedEnd)
            if (searchSelected) {
                // Keep the prior range in the new coordinate space until the
                // debounced index catches up; do not navigate on publication.
                pendingSearchRange = [mappedStart, mappedEnd]
            }
        } else { editor.deselect(); matchIndex = -1; pendingSearchRange = null }
        publication++
        if (markdown) sections = Policy.outline(next, editor.getText(0, editor.length))
        else if (sections.length) { sections = []; outlineOpen = false }
        publishing = false
        queueAnchor(reset ? 0 : shared ? Math.max(0, mapped) : streaming ? 0 : Math.min(previous, editor.length),
                    reset || (shared && mapped < 0) ? 0 : inset, reset ? streaming && followTail && !searchOpen : tail)
        if (searchOpen && !searchDelay.running) searchDelay.start()
    }
    property string lastPayload: ""
    onDocumentTextChanged: if (initialized && !publishDelay.running) publishDelay.start()
    onDocumentKeyChanged: if (initialized) { publishDelay.stop(); publish(true) }
    onMarkdownChanged: if (initialized) { publishDelay.stop(); publish(true) }
    onCaseSensitiveChanged: if (searchOpen) invalidateQuery()
    onEffectiveFontSizeChanged: preserveLayout()
    Component.onCompleted: { initialized = true; publish(true) }
    Timer { id: publishDelay; interval: 35; onTriggered: root.publish(false) }
    Timer { id: searchDelay; interval: 100; onTriggered: root.rebuildSearch(1, false) }
    Shortcut { sequence: "Ctrl+F"; enabled: root.visible && root.enabled; autoRepeat: false; onActivated: root.find() }
    Shortcut { sequence: "Ctrl+="; enabled: root.activeFocus; onActivated: root.zoom(1) }
    Shortcut { sequence: "Ctrl+-"; enabled: root.activeFocus; onActivated: root.zoom(-1) }
    Shortcut { sequence: "Ctrl+0"; enabled: root.activeFocus; onActivated: { root.preserveLayout(); root.zoomOffset = 0 } }
    Shortcut { sequence: "F3"; enabled: root.activeFocus && root.searchOpen; onActivated: root.jump(1) }
    Shortcut { sequence: "Shift+F3"; enabled: root.activeFocus && root.searchOpen; onActivated: root.jump(-1) }
    Rectangle {
        anchors.fill: parent
        color: Theme.surface; radius: Theme.radiusMedium; clip: true
        ColumnLayout {
            anchors.fill: parent; anchors.margins: root.inset; spacing: Theme.padding.small
            Flow {
                Layout.fillWidth: true; spacing: 5
                Text {
                    width: Math.max(0, Math.min(implicitWidth, parent.width))
                    height: 28; verticalAlignment: Text.AlignVCenter
                    color: Theme.textMuted; font.family: Theme.fontFamily; font.pixelSize: Theme.fontSizeSmall
                    text: root.truncated ? Tr.t("Truncated") : root.streaming ? (root.followTail && root.atTail && !root.hasSelection && !root.searchOpen ? Tr.t("Following") : Tr.t("Output")) : root.markdown ? Tr.t("Document") : Tr.t("Plain text")
                    elide: Text.ElideRight
                }
                PillButton { text: "−"; horizontalPadding: root.compact ? 7 : Theme.padding.normal; accessibleName: Tr.t("Decrease text size"); enabled: root.effectiveFontSize > 10; onClicked: root.zoom(-1) }
                PillButton { text: "+"; horizontalPadding: root.compact ? 7 : Theme.padding.normal; accessibleName: Tr.t("Increase text size"); enabled: root.effectiveFontSize < 30; onClicked: root.zoom(1) }
                PillButton { text: Tr.t("Find"); horizontalPadding: root.compact ? 7 : Theme.padding.normal; active: root.searchOpen; accessibleName: Tr.t("Find in document (Ctrl+F)"); onClicked: root.searchOpen ? root.dismissFind() : root.find() }
                PillButton { text: Tr.t("Copy"); horizontalPadding: root.compact ? 7 : Theme.padding.normal; accessibleName: Tr.t("Copy selection or document"); onClicked: root.copyDocument() }
                PillButton { text: Tr.t("Outline"); horizontalPadding: root.compact ? 7 : Theme.padding.normal; visible: root.sections.length > 0; active: root.outlineOpen; onClicked: { if (!root.outlineOpen && root.compact && root.searchOpen) root.dismissFind(); root.outlineOpen = !root.outlineOpen } }
                PillButton { text: Tr.t("End") + " ↓"; horizontalPadding: root.compact ? 7 : Theme.padding.normal; visible: root.streaming; enabled: !root.atTail || root.hasSelection || root.searchOpen; onClicked: { if (root.searchOpen) root.dismissFind(); editor.deselect(); root.scrollTo(view.contentHeight) } }
            }
            Flow {
                Layout.fillWidth: true; visible: root.searchOpen; spacing: 5
                QQC.TextField {
                    id: query
                    objectName: "readerQuery"
                    width: root.compact ? parent.width : Math.max(80, parent.width - searchCount.width - caseButton.width - previousButton.width - nextButton.width - closeButton.width - 25)
                    maximumLength: 256; selectByMouse: true
                    placeholderText: Tr.t("Find in document…"); color: Theme.text; font.family: Theme.fontFamily; font.pixelSize: Theme.fontSizeRegular
                    background: Rectangle { color: Theme.surfaceHover; radius: Theme.radiusSmall; border.color: query.activeFocus ? Theme.accent : Theme.border }
                    onTextChanged: if (root.searchOpen) root.invalidateQuery()
                    Keys.onEscapePressed: event => { event.accepted = true; root.dismissFind() }
                    Keys.onReturnPressed: event => { event.accepted = true; root.jump(event.modifiers & Qt.ShiftModifier ? -1 : 1) }
                    Keys.onEnterPressed: event => { event.accepted = true; root.jump(event.modifiers & Qt.ShiftModifier ? -1 : 1) }
                }
                Text { id: searchCount; height: 28; verticalAlignment: Text.AlignVCenter; color: Theme.textMuted; font.pixelSize: Theme.fontSizeSmall; text: root.queryDirty || root.indexedPublication !== root.publication ? "…" : root.matches.length ? `${root.matchIndex + 1} / ${root.matches.length}${root.matchLimitReached ? "+" : ""}` : "0" }
                PillButton { id: caseButton; text: "Aa"; active: root.caseSensitive; horizontalPadding: 7; accessibleName: Tr.t("Match case"); onClicked: root.caseSensitive = !root.caseSensitive }
                PillButton { id: previousButton; text: "↑"; horizontalPadding: 7; enabled: query.text.length > 0 && (root.queryDirty || root.indexedPublication !== root.publication || root.matches.length > 0); accessibleName: Tr.t("Previous match"); onClicked: root.jump(-1) }
                PillButton { id: nextButton; text: "↓"; horizontalPadding: 7; enabled: query.text.length > 0 && (root.queryDirty || root.indexedPublication !== root.publication || root.matches.length > 0); accessibleName: Tr.t("Next match"); onClicked: root.jump(1) }
                PillButton { id: closeButton; text: "×"; horizontalPadding: 7; accessibleName: Tr.t("Close search"); onClicked: root.dismissFind() }
            }
            ListView {
                id: outline
                objectName: "readerOutline"
                Layout.fillWidth: true
                Layout.preferredHeight: Math.min(104, Math.max(26, root.height * .26), root.sections.length * 26)
                visible: root.outlineOpen && root.sections.length > 0
                clip: true; model: visible ? root.sections : []; currentIndex: root.currentSection
                boundsBehavior: Flickable.StopAtBounds
                delegate: PillButton {
                    required property int index
                    required property var modelData
                    width: outline.width; height: 26
                    text: ""
                    accessibleName: modelData.title
                    active: index === root.currentSection
                    Text {
                        anchors.left: parent.left; anchors.right: parent.right
                        anchors.leftMargin: 10 + Math.min(5, parent.modelData.level - 1) * 10
                        anchors.rightMargin: 8; anchors.verticalCenter: parent.verticalCenter
                        text: parent.modelData.title; elide: Text.ElideRight
                        color: parent.foreground; font.family: Theme.fontFamily; font.pixelSize: Theme.fontSizeSmall
                    }
                    onClicked: root.jumpSection(index)
                }
            }
            RowLayout {
                Layout.fillWidth: true; Layout.fillHeight: true; spacing: 2
                Flickable {
                    id: view
                    objectName: "readerViewport"
                    Layout.fillWidth: true; Layout.fillHeight: true; clip: true
                    contentWidth: width; contentHeight: Math.max(height, editor.contentHeight + root.inset)
                    boundsBehavior: Flickable.StopAtBounds; flickableDirection: Flickable.VerticalFlick
                    onContentYChanged: root.captureAnchor()
                    TextEdit {
                        id: editor
                        objectName: "readerText"
                        width: view.width; height: Math.max(view.height, contentHeight)
                        readOnly: true; selectByMouse: true; persistentSelection: true
                        textFormat: root.markdown ? TextEdit.MarkdownText : TextEdit.PlainText
                        wrapMode: TextEdit.Wrap; color: Theme.text; selectionColor: Theme.accent; selectedTextColor: Theme.accentText
                        font.family: root.fontFamily
                        font.pixelSize: root.effectiveFontSize
                        onWidthChanged: root.preserveLayout()
                        Accessible.name: Tr.t("Read-only document")
                        activeFocusOnTab: true
                        Keys.priority: Keys.BeforeItem
                        Keys.onPressed: event => {
                            if (event.modifiers === Qt.ControlModifier && (event.key === Qt.Key_N || event.key === Qt.Key_P)) {
                                event.accepted = true; root.scrollTo(view.contentY + root.effectiveFontSize * 2 * (event.key === Qt.Key_N ? 1 : -1)); return
                            }
                            if ((event.key === Qt.Key_V && event.modifiers === Qt.ControlModifier) || (event.key === Qt.Key_V && event.modifiers === Qt.AltModifier)) {
                                event.accepted = true; root.scrollTo(view.contentY + view.height * .85 * (event.modifiers === Qt.ControlModifier ? 1 : -1)); return
                            }
                            if (event.key === Qt.Key_Escape && root.searchOpen) { event.accepted = true; root.dismissFind(); return }
                            if (event.modifiers === Qt.ControlModifier && (event.key === Qt.Key_Home || event.key === Qt.Key_End)) {
                                event.accepted = true; root.scrollTo(event.key === Qt.Key_Home ? 0 : view.contentHeight); return
                            }
                            if (event.modifiers === Qt.NoModifier && (event.key === Qt.Key_PageDown || event.key === Qt.Key_PageUp)) {
                                event.accepted = true; root.scrollTo(view.contentY + view.height * .85 * (event.key === Qt.Key_PageDown ? 1 : -1))
                            }
                        }
                    }
                }
                LauncherScrollBar { Layout.fillHeight: true; Layout.preferredWidth: implicitWidth; flickable: view; rowStep: root.effectiveFontSize * 3 }
            }
            RowLayout {
                Layout.fillWidth: true; spacing: 8
                Rectangle {
                    Layout.fillWidth: true; Layout.preferredHeight: 3
                    radius: 2; color: Theme.surfaceHover
                    Rectangle { width: parent.width * root.readingProgress; height: parent.height; radius: 2; color: Theme.accent }
                }
                Text {
                    text: Math.round(root.readingProgress * 100) + "%"
                    color: Theme.textMuted; font.family: Theme.fontMono; font.pixelSize: Theme.fontSizeSmall
                    Accessible.name: Tr.t("Reading progress") + " " + text
                }
            }
        }
    }
}
