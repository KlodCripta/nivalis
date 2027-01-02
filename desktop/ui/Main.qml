// SPDX-License-Identifier: GPL-3.0-only
// Alpha 2.1: opt-in room presence for manually selected points.
import QtQuick
import "Language.js" as Lang
import "Themes.js" as Themes
import QtQuick.Controls.Basic as Basic
import QtLocation
import QtPositioning

Window {
    id: win
    readonly property bool english: prefs.english === true
    readonly property string theme: prefs.theme || "Midnight"
    readonly property color incomingColor: tone("incoming")
    readonly property color outgoingColor: tone("outgoing")
    readonly property color messageColor: tone("body")
    function trLabel(s) { return english ? (Lang.translations[s] || s) : s }
    function tone(role) { return Themes.value(theme, role) }
    required property var store
    required property var people
    property bool testMode: false
    property var network: null
    property var placeSearch: null
    property string pickSuggestion: ""
    property var activeProfile: ({key: "", name: ""})
    property bool profileReady: false
    function applyProfile() {
        if (!network || network.profile.key === undefined) return
        const next = network.profile
        const unchanged = profileReady && activeProfile.key === next.key
        const first = !profileReady
        profileReady = true
        activeProfile = next
        if (unchanged) return
        picking = false
        pickSuggestion = ""
        mapMenu.close()
        positionDialog.close()
        pcPoint = null
        pointInfo = ""
        const saved = store.place(next.key)
        if (saved.latitude !== undefined) {
            pcPoint = QtPositioning.coordinate(saved.latitude, saved.longitude)
            pointInfo = saved.label + " · Wi-Fi"
        } else if (first || next.key.length) {
            positionDialog.present(null)
        }
        resetMap()
    }
    Connections {
        target: win.network
        function onChanged() { win.applyProfile() }
    }
    property var session: null
    readonly property bool live: session !== null
    readonly property bool canSend: !live || (session.online && (chat > 0 || session.inFamily))
    property var desktop: null
    readonly property var prefs: desktop ? desktop.options : ({})
    readonly property var labels: people.map(n => localValue(prefs.aliases, n) || n)
    function localValue(values, key) {
        return values && typeof values[key] === "string" ? values[key] : ""
    }
    function portrait(i) { return localValue(prefs.photos, people[i]) }
    Shortcut { sequence: "Ctrl+Q"; enabled: !!win.desktop; onActivated: win.desktop.quit() }
    function settings() { if (desktop) desktop.settings() }
    function managePoint() { positionDialog.present(null) }
    Shortcut { sequence: "Ctrl+,"; enabled: !win.picking; onActivated: win.settings() }
    Shortcut { sequence: "Ctrl+Tab"; onActivated: win.openChat((win.chat + 1) % win.people.length) }
    Shortcut { sequence: "Ctrl+Shift+Tab"; onActivated: win.openChat((win.chat + win.people.length - 1) % win.people.length) }
    property var unread: []
    property bool loaded: false
    function readActive() {
        if (loaded && live && active && visible && visibility !== Window.Minimized && unread[chat]
                && !positionDialog.visible && !shareDialog.visible
                && store.markRead(chat)) countUnread(chat, 0)
    }
    function countUnread(i, n) {
        const updated = unread.slice()
        updated[i] = n
        unread = updated
    }
    Connections {
        target: win.session
        function onChanged() {
            if (positionDialog.visible) return
            if (win.session.online) input.forceActiveFocus()
            else if (!win.session.busy) secret.forceActiveFocus()
        }
        function onFamilyChanged() {
            if (!win.session.inFamily) shareDialog.close()
        }
        function onAppended(thread, record) {
            win.appendLocal(thread, record)
            if (thread === win.chat) Qt.callLater(win.last)
            if (record.sender > 0) {
                win.countUnread(thread, win.store.unread(thread))
                win.readActive()
                if (win.desktop && win.unread[thread] && Date.now() - Number(record.time) < 120000)
                    win.desktop.notify(thread, win.labels[record.sender])
            }
        }
        function onProgress(thread, mid, status) {
            const rows = win.threads[thread]
            for (let j = rows.count - 1; j >= 0; --j) {
                const row = rows.get(j)
                if (row.mid === mid && row.sender === 0) {
                    rows.setProperty(j, "delivery", status)
                    break
                }
            }
        }
    }
    onPointCountChanged: {
        if (pointCount > 0 && !pcPoint && chat === 0 && !picking) Qt.callLater(win.resetMap)
    }
    property bool writeError: false
    visible: true
    width: Math.min(960, Screen.desktopAvailableWidth - 60)
    height: Math.min(live ? 836 : 786, Screen.desktopAvailableHeight - 80)
    minimumWidth: 510
    minimumHeight: live ? 522 : 470
    title: "Nivalis  ·  Alpha 2.1  ·  " + (live ? session.address : win.trLabel("Demo locale"))
    color: win.tone("canvas")
    readonly property var origin: QtPositioning.coordinate(45.4654, 9.1885)
    readonly property var names: [win.trLabel("Famiglia")].concat(labels.slice(1))
    function ordinal(i) {
        if (!live) return i
        const n = people[i]
        if (/^test[1-4]$/.test(n)) return Number(n.slice(-1)) - 1
        return people.slice().sort().indexOf(n) % markerPalette.length
    }
    readonly property var markerPalette: [win.tone("accent"), win.tone("violet"), win.tone("orange"), win.tone("green"), win.tone("rose"), win.tone("indigo")]
    readonly property var fills: ["#1265c1", "#8436bc", "#b65806", "#08735b", "#af3157", "#444abc"]
    readonly property var colors: people.map((n,i) => markerPalette[ordinal(i)])
    readonly property var inks: people.map((n,i) => fills[ordinal(i)])
    property int chat: 0
    property real portion: 0.51
    readonly property int usable: height - 202 - accountBar.height
    Component { id: threadFactory; ListModel {} }
    property var threads: live ? [] : [family,directOne,directTwo,directThree]
    function loadHistory() {
        if (live) threads = people.map(() => threadFactory.createObject(win))
        unread = people.map((n,i) => live ? store.unread(i) : 0)
        for (let i = 0; i < threads.length; ++i) {
            const saved = store.messages(i)
            for (const record of saved)
                appendLocal(i, record)
        }
        input.text = store.draft(chat)
        if (live) secret.forceActiveFocus()
        else input.forceActiveFocus()
        Qt.callLater(win.last)
    }
    function dayKey(date) {
        return Qt.formatDate(date, "yyyy-MM-dd")
    }
    property string today: dayKey(new Date())
    onActiveChanged: if (active) { today = dayKey(new Date()); readActive() }
    onVisibilityChanged: if (desktop && win.visibility === Window.Minimized) desktop.hideToTray()
    Timer {
        interval: 30000
        running: win.visible
        repeat: true
        onTriggered: win.today = win.dayKey(new Date())
    }
    function dayLabel(key, current) {
        if (!key || key === "demo") return win.trLabel("Esempio")
        if (key === current) return win.trLabel("Oggi")
        const parts = key.split("-").map(Number)
        const day = new Date(parts[0], parts[1] - 1, parts[2], 12)
        const next = new Date(parts[0], parts[1] - 1, parts[2] + 1, 12)
        if (dayKey(next) === current) return win.trLabel("Ieri")
        return day.toLocaleDateString(Qt.locale(english ? "en_GB" : "it_IT"), "d MMMM yyyy")
    }
    function deliveryMark(state) {
        switch (state) {
        case "In corso": return "◷"
        case "Rifiutato": case "Invio incerto": return "!"
        case "Consegnato": return "✓✓"
        case "Inviato": case "Ricevuto dal server": case "Confermato dal gruppo": return "✓"
        default: return ""
        }
    }
    function appendLocal(i, record) {
        const rows = threads[i]
        const ms = Number(record.time)
        let at = rows.count
        // Delayed messages can arrive after newer messages on reconnect.
        while (at > 0 && rows.get(at - 1).epoch > ms) --at
        rows.insert(at, {sender: record.sender, body: record.body,
                         stamp: store.formatStamp(ms), delivery: record.status || "",
                         day: dayKey(new Date(ms)), mid: record.mid, epoch: ms})
    }
    function flushDraft() {
        writeError = !store.saveDraft(chat, input.text)
        return !writeError
    }
    Component.onCompleted: { loadHistory(); loaded = true; readActive(); applyProfile() }
    function prepareExit(): bool {
        return flushDraft() || input.text.length === 0
    }
    onClosing: event => {
        event.accepted = prepareExit() && (!desktop || desktop.closeRequested())
    }

    readonly property bool compact: width < 670
    function last() { history.positionViewAtEnd() }
    function revealTab() {
        const left = chat * tabs.tabWidth
        const maxX = Math.max(0, tabScroll.contentWidth - tabs.width)
        tabScroll.contentX = Math.max(0, Math.min(maxX, left, Math.max(tabScroll.contentX, left + tabs.tabWidth - tabs.width)))
    }
    function openChat(i) {
        if (i < 0 || i >= threads.length) return
        if (!flushDraft()) return
        chat = i
        if (live && i > 0) focusPoint(i)
        else if (live && pointCount && !picking) resetMap()
        readActive()
        revealTab()
        input.text = store.draft(i)
        input.cursorPosition = input.text.length
        input.forceActiveFocus()
        Qt.callLater(win.last)
    }
    function send() {
        const message = input.text.trim()
        if (!message || !canSend) return
        if (live) {
            writeError = !session.submit(chat, message)
            if (writeError) return
        } else {
            const result = store.send(chat, message)
            writeError = !result.body
            if (writeError) return
            appendLocal(chat, result)
        }
        input.clear()
        input.forceActiveFocus()
        Qt.callLater(win.last)
    }
    readonly property string pcCaption: store.deviceName || store.automaticName
    property var pcPoint: null
    readonly property var points: live ? session.points : ({})
    readonly property int pointCount: Object.keys(points).length
    readonly property bool sharing: live && session.sharing
    onPcPointChanged: {
        if (sharing) session.stopSharing()
        if (shareDialog.visible) shareDialog.close()
    }
    function focusPoint(i) {
        const point = points[people[i]]
        if (!point || picking) return
        map.center = QtPositioning.coordinate(point.lat, point.lon)
        map.zoomLevel = 15
    }
    property string pointInfo: ""
    property bool picking: false
    property var beforePick
    property real beforeZoom
    function cancelPick() {
        picking = false
        pickSuggestion = ""
        map.zoomLevel = beforeZoom
        map.center = beforePick
    }
    function resetMap() {
        if (live && pointCount && !picking) {
            if (chat > 0 && points[people[chat]]) { focusPoint(chat); return }
            const list = pcPoint ? [pcPoint] : []
            for (const p of Object.values(points))
                list.push(QtPositioning.coordinate(p.lat, p.lon))
            // Fit only live points, with space for the label below each marker.
            // Use normalized Web Mercator coordinates, including across 180°.
            const xs = list.map(p => (p.longitude + 180) / 360).sort((a,b) => a - b)
            const ys = list.map(p => Math.asinh(Math.tan(p.latitude * Math.PI / 180)) / (2 * Math.PI))
            const low = Math.min(...ys)
            const high = Math.max(...ys)
            let gap = xs[0] + 1 - xs[xs.length - 1]
            let start = xs[0]
            for (let i = 1; i < xs.length; ++i) {
                if (xs[i] - xs[i - 1] > gap) {
                    gap = xs[i] - xs[i - 1]
                    start = xs[i]
                }
            }
            const midX = (start + (1 - gap) / 2) % 1
            const widthScale = (map.width - 270) / Math.max(1e-8, 1 - gap)
            const heightScale = (map.height - 82) / Math.max(1e-8, high - low)
            const fit = Math.log2(Math.min(widthScale, heightScale) / 256)
            map.zoomLevel = Math.max(map.minimumZoomLevel, Math.min(15, fit))
            const midY = (low + high) / 2 - 13 / (256 * Math.pow(2, map.zoomLevel))
            const midLat = Math.atan(Math.sinh(midY * 2 * Math.PI)) * 180 / Math.PI
            map.center = QtPositioning.coordinate(midLat, midX * 360 - 180)
            return
        }
        map.center = pcPoint || origin
        map.zoomLevel = map.height < 246 ? 13 : 14
    }
    ListModel {
        id: family
        ListElement { day: "demo"; delivery: ""; sender: 1; body: "Ci troviamo al parco?"; stamp: "16:20" }
        ListElement { day: "demo"; delivery: ""; sender: 3; body: "Sto uscendo, vi raggiungo."; stamp: "16:21" }
        ListElement { day: "demo"; delivery: ""; sender: 0; body: "Va bene, a tra poco!"; stamp: "16:22" }
    }
    ListModel {
        id: directOne
        ListElement { day: "demo"; delivery: ""; sender: 1; body: "Passi a prendere il pane?"; stamp: "16:12" }
        ListElement { day: "demo"; delivery: ""; sender: 0; body: "Certo!"; stamp: "16:14" }
    }
    ListModel {
        id: directTwo
        ListElement { day: "demo"; delivery: ""; sender: 2; body: "Porti il pallone?"; stamp: "16:17" }
    }
    ListModel {
        id: directThree
        ListElement { day: "demo"; delivery: ""; sender: 3; body: "Sabato vado in centro."; stamp: "15:45" }
        ListElement { day: "demo"; delivery: ""; sender: 0; body: "A che ora parti?"; stamp: "15:51" }
    }

    // Keep popups in the window, including on Wayland.
    component ContextPopup: Basic.Menu {
        parent: win.contentItem
        width: 215
        padding: 5
        margins: 6
        focus: true
        background: Rectangle {
            radius: 10
            color: win.tone("menu")
            border.color: win.tone("border")
        }
        function showAt(item, x, y) {
            const p = item.mapToItem(win.contentItem, x, y)
            popup(p.x, p.y)
        }
    }
    component Choice: Basic.MenuItem {
        id: option
        height: 36
        hoverEnabled: true
        leftPadding: 12
        rightPadding: 12
        contentItem: Text {
            text: option.text
            textFormat: Text.PlainText
            color: option.enabled ? win.tone("text") : win.tone("disabledText")
            font.pixelSize: 14
            verticalAlignment: Text.AlignVCenter
        }
        background: Rectangle {
            color: option.highlighted || option.hovered ? win.tone("menuHover") : "transparent"
            radius: 6
        }
    }
    component EditArea: MouseArea {
        required property TextInput field
        required property ContextPopup menu
        anchors.fill: parent
        acceptedButtons: Qt.RightButton
        onClicked: event => {
            field.forceActiveFocus()
            if (field.selectionStart === field.selectionEnd) {
                const p = mapToItem(field, event.x, event.y)
                field.cursorPosition = field.positionAt(p.x, p.y)
            }
            menu.showAt(this, event.x, event.y)
        }
    }
    ContextPopup {
        id: draftMenu
        objectName: "draftMenu"
        Choice { text: win.trLabel("Taglia"); enabled: input.selectionStart !== input.selectionEnd; onTriggered: input.cut() }
        Choice { text: win.trLabel("Copia"); enabled: input.selectionStart !== input.selectionEnd; onTriggered: input.copy() }
        Choice { text: win.trLabel("Incolla"); enabled: input.canPaste; onTriggered: input.paste() }
        Choice { text: win.trLabel("Seleziona tutto"); enabled: input.length > 0; onTriggered: input.selectAll() }
    }
    ContextPopup {
        id: passwordMenu
        objectName: "passwordMenu"
        Choice { text: win.trLabel("Incolla"); enabled: secret.canPaste; onTriggered: secret.paste() }
        Choice { text: win.trLabel("Seleziona tutto"); enabled: secret.length > 0; onTriggered: secret.selectAll() }
        Choice { text: win.trLabel("Svuota campo"); enabled: secret.length > 0; onTriggered: secret.clear() }
    }
    // A clipboard helper for plain text only. It never receives password data.
    TextEdit {
        id: clipWriter
        visible: false
        readOnly: true
        textFormat: TextEdit.PlainText
        function put(value) {
            text = value
            selectAll()
            copy()
            text = ""
        }
    }
    ContextPopup {
        id: messageMenu
        objectName: "messageMenu"
        property string body
        property string excerpt
        Choice { text: win.trLabel("Copia messaggio"); onTriggered: clipWriter.put(messageMenu.body) }
        Choice {
            text: win.trLabel("Copia selezione")
            enabled: messageMenu.excerpt.length > 0
            onTriggered: clipWriter.put(messageMenu.excerpt)
        }
        onClosed: { body = ""; excerpt = "" }
    }
    ContextPopup {
        id: mapMenu
        objectName: "mapMenu"
        property var location
        width: 246
        Choice {
            objectName: "setHere"
            text: win.trLabel("Imposta qui la posizione del PC")
            enabled: !!mapMenu.location && mapMenu.location.isValid
            onTriggered: positionDialog.present(mapMenu.location)
        }
        Choice {
            text: win.trLabel("Copia coordinate")
            enabled: !!mapMenu.location && mapMenu.location.isValid
            onTriggered: {
                const p = mapMenu.location
                clipWriter.put(p.latitude.toFixed(6) + ", " + p.longitude.toFixed(6))
            }
        }
        Choice {
            text: win.trLabel("Centra qui")
            enabled: !!mapMenu.location && mapMenu.location.isValid
            onTriggered: map.center = mapMenu.location
        }
        Choice { text: win.trLabel("Ricentra mappa"); onTriggered: win.resetMap() }
    }

    component Action: Rectangle {
        id: act
        required property string label
        property bool highlight: false
        property string hint: ""
        Basic.ToolTip.visible: hint.length > 0 && mouse.containsMouse
        Basic.ToolTip.text: hint
        Basic.ToolTip.delay: 450
        signal run()
        activeFocusOnTab: true
        height: 36
        width: Math.max(36, caption.implicitWidth + 22)
        radius: 9
        color: !enabled ? win.tone("disabled") :
               highlight ? (mouse.containsMouse ? win.tone("primaryHover") : win.tone("primary")) :
               mouse.pressed ? win.tone("pressed") :
               mouse.containsMouse ? win.tone("hover") : win.tone("button")
        border.color: activeFocus ? win.tone("focus") : win.theme === "Snow" ? win.tone("border") : "transparent"
        Text {
            id: caption
            anchors.centerIn: parent
            text: act.label
            font.pixelSize: text.length === 1 ? 21 : 14
            font.weight: Font.DemiBold
            color: !act.enabled ? win.tone("disabledText") : act.highlight ? win.tone("primaryText") : win.tone("buttonText")
        }
        Accessible.role: Accessible.Button
        Accessible.name: label
        Accessible.onPressAction: run()
        Keys.onSpacePressed: run()
        Keys.onReturnPressed: run()
        MouseArea {
            id: mouse
            anchors.fill: parent
            cursorShape: Qt.PointingHandCursor
            hoverEnabled: true
            onClicked: act.run()
        }
    }
    Basic.Popup {
        id: shareDialog
        onVisibleChanged: if (!visible) win.readActive()
        objectName: "shareDialog"
        parent: win.contentItem
        anchors.centerIn: parent
        width: Math.min(446, win.width - 32)
        modal: true
        focus: true
        padding: 21
        background: Rectangle { radius: 16; color: win.tone("panel"); border.color: win.tone("border") }
        contentItem: Column {
            spacing: 15
            Text { text: win.trLabel("Condividere con Famiglia?"); font.pixelSize: 20; font.bold: true; color: win.tone("text") }
            Text {
                width: parent.width; wrapMode: Text.Wrap
                color: win.tone("text"); font.pixelSize: 15
                text: win.trLabel("Tutti i presenti nella stanza, anche chi entra dopo, possono vedere questo punto finché lo condividi. Il server riceve coordinate e orario ogni minuto.")
            }
            Text {
                width: parent.width; wrapMode: Text.Wrap
                font.pixelSize: 14; color: win.tone("accent")
                text: win.trLabel("Punto manuale  ·  ") + (win.pcPoint ? win.pcPoint.latitude.toFixed(5) + ", " + win.pcPoint.longitude.toFixed(5) : "")
            }
            Text {
                width: parent.width; wrapMode: Text.Wrap
                font.pixelSize: 14; color: win.tone("muted")
                text: win.trLabel("Se cambi punto, profilo Wi-Fi o ti disconnetti, la condivisione si ferma. Usa solo luoghi di prova.")
            }
            Row {
                anchors.right: parent.right; spacing: 10
                Action { label: win.trLabel("Annulla"); onRun: shareDialog.close() }
                Action {
                    objectName: "confirmShare"
                    label: win.trLabel("Condividi punto"); highlight: true
                    enabled: win.live && win.session.inFamily && !!win.pcPoint
                    onRun: {
                        if (enabled && shareDialog.opened)
                            win.session.sharePoint(win.pcPoint.latitude, win.pcPoint.longitude)
                        shareDialog.close()
                    }
                }
            }
        }
    }
    PositionDialog {
        id: positionDialog
        onVisibleChanged: if (!visible) win.readActive()
        english: win.english
        theme: win.theme
        parent: win.contentItem
        store: win.store
        placeSearch: win.placeSearch
        profileKey: win.activeProfile.key
        profileName: win.activeProfile.name
        hasPoint: !!win.pcPoint
        onPick: result => {
            win.beforePick = map.center
            win.beforeZoom = map.zoomLevel
            win.picking = true
            win.pickSuggestion = result ? result.title : ""
            if (result) {
                map.zoomLevel = result.zoom
                map.center = QtPositioning.coordinate(result.lat, result.lon)
            }
        }
        onUsePoint: (point, label) => {
            win.pointInfo = label + " · " + Qt.formatTime(new Date(), "HH:mm")
            win.pcPoint = point
            map.center = point
        }
        onClearPoint: {
            win.pcPoint = null
            win.pointInfo = ""
            win.resetMap()
        }
    }
    Shortcut { sequence: "Escape"; enabled: win.picking; onActivated: win.cancelPick() }
    Rectangle {
        id: header
        visible: !win.picking
        color: win.tone("panel")
        width: parent.width; height: 60
        Image {
            x: 15; y: 9; width: 42; height: 42
            fillMode: Image.PreserveAspectFit
            mipmap: true
            source: "qrc:/assets/nivalis.png"
        }
        Text {
            x: 67; anchors.verticalCenter: parent.verticalCenter
            visible: win.width >= 670
            text: "Nivalis"; font.pixelSize: 24; font.bold: true; color: win.tone("brand")
        }
        Row {
            anchors.right: tools.left; anchors.rightMargin: 10
            anchors.verticalCenter: parent.verticalCenter
            spacing: 7
            Rectangle { width: 8; height: 8; radius: 4; color: win.live && win.session.online ? win.tone("green") : win.tone("offline"); anchors.verticalCenter: parent.verticalCenter }
            Image { width: 22; height: 22; visible: source.toString().length > 0 && win.width > 700; source: win.portrait(0) }
            Text { text: win.live ? win.labels[0] : win.compact ? "Demo" : win.trLabel("Demo locale");
                textFormat: Text.PlainText; width: Math.min(implicitWidth, Math.max(0, tools.x - (win.compact ? 100 : 230))); elide: Text.ElideRight; font.pixelSize: 14; color: win.tone("text") }
        }
        Row {
            id: tools
            anchors.right: parent.right; anchors.rightMargin: 14
            anchors.verticalCenter: parent.verticalCenter; spacing: 6
            Action {
                objectName: "settingsButton"
                label: "⚙"
                hint: win.trLabel("Impostazioni") + "  (Ctrl+,)"
                Accessible.name: win.trLabel("Impostazioni")
                visible: !!win.desktop
                onRun: win.settings()
            }
            Action {
                objectName: "positionButton"
                label: win.trLabel("Posizione PC")
                onRun: positionDialog.present(null)
            }
            Action { label: "−"; onRun: map.zoomLevel = Math.max(2, Math.round(map.zoomLevel)-1) }
            Action { label: "+"; onRun: map.zoomLevel = Math.min(19, Math.round(map.zoomLevel)+1) }
            Action { label: win.trLabel("Ricentra"); onRun: win.resetMap() }
        }
    }
    Rectangle {
        visible: win.picking
        width: win.width; height: header.height; color: win.tone("panel")
        Text {
            x: 14; anchors.verticalCenter: parent.verticalCenter
            width: pickingTools.x - 24; wrapMode: Text.Wrap
            text: win.pickSuggestion ? win.trLabel("Verifica il punto sotto il mirino") : win.trLabel("Sposta la mappa sotto il mirino")
            color: win.tone("text"); font.pixelSize: 15; font.bold: true
        }
        Row {
            id: pickingTools
            anchors.right: parent.right; anchors.rightMargin: 14
            anchors.verticalCenter: parent.verticalCenter; spacing: 6
            Action { label: "−"; onRun: map.zoomLevel = Math.max(2, Math.round(map.zoomLevel)-1) }
            Action { label: "+"; onRun: map.zoomLevel = Math.min(19, Math.round(map.zoomLevel)+1) }
            Action { label: win.trLabel("Annulla"); onRun: win.cancelPick() }
            Action {
                objectName: "pickCenter"
                label: win.trLabel("Avanti"); highlight: true; enabled: map.mapReady && map.center.isValid
                onRun: {
                    win.picking = false
                    positionDialog.present(map.center, win.pickSuggestion)
                    win.pickSuggestion = ""
                }
            }
        }
    }
    Rectangle {
        id: accountBar
        width: win.width
        height: win.live ? 52 : 0
        y: header.height
        color: win.tone("bar")
        visible: win.live
        Text {
            x: 16
            anchors.verticalCenter: parent.verticalCenter
            width: secretBox.visible ? secretBox.x - 26 : shareButton.visible ? shareButton.x - 26 : loginButton.x - 30
            font.pixelSize: 14
            textFormat: Text.PlainText
            elide: Text.ElideRight
            text: !win.live ? "" : win.session.online
                  ? (win.trLabel(win.session.shareError) || (win.sharing ? win.trLabel("Posizione condivisa · Famiglia") :
                    (win.width < 754 ? win.trLabel("Connesso") : win.session.address + win.trLabel("   ·   Connesso con TLS"))))
                  : win.trLabel(win.session.status)
            color: win.live && win.session.online ? win.tone("green") : win.tone("warningText")
        }
        Rectangle {
            id: secretBox
            anchors.right: loginButton.left; anchors.rightMargin: 10
            anchors.verticalCenter: parent.verticalCenter
            width: Math.min(280, win.width * 0.38)
            height: 36; radius: 8
            color: win.tone("password"); border.color: secret.activeFocus ? win.tone("accent") : win.tone("border")
            visible: win.live && !win.session.online && !win.session.busy
            Text {
                anchors.verticalCenter: parent.verticalCenter; x: 12
                text: win.prefs.waiting ? win.trLabel("Portachiavi…") : win.prefs.saved ? win.trLabel("Password salvata") : win.trLabel("Password XMPP"); color: win.tone("muted"); font.pixelSize: 14
                visible: !secret.text.length
            }
            TextInput {
                id: secret
                objectName: "passwordInput"
                anchors.fill: parent; anchors.leftMargin: 12; anchors.rightMargin: 12
                verticalAlignment: TextInput.AlignVCenter
                activeFocusOnTab: true; color: win.tone("text"); clip: true
                echoMode: TextInput.Password
                inputMethodHints: Qt.ImhHiddenText | Qt.ImhNoPredictiveText | Qt.ImhSensitiveData
                Accessible.name: win.trLabel("Password XMPP")
                persistentSelection: passwordMenu.visible
                Keys.onPressed: event => {
                    if (event.key === Qt.Key_Menu ||
                            (event.key === Qt.Key_F10 && (event.modifiers & Qt.ShiftModifier))) {
                        passwordMenu.showAt(secret, cursorRectangle.x, cursorRectangle.y + cursorRectangle.height)
                        event.accepted = true
                    }
                }
                onAccepted: if (loginButton.enabled) loginButton.run()
            }
            EditArea { field: secret; menu: passwordMenu }
        }
        Action {
            id: shareButton
            objectName: "shareButton"
            anchors.right: loginButton.left; anchors.rightMargin: 8
            anchors.verticalCenter: parent.verticalCenter
            visible: win.live && win.session.inFamily
            enabled: visible && (win.sharing || !win.picking)
            label: win.sharing ? win.trLabel("Interrompi") : win.pcPoint ? win.trLabel("Condividi punto") : win.trLabel("Scegli un punto")
            hint: win.sharing ? win.trLabel("Interrompi condivisione") : win.trLabel("Condividere con Famiglia?")
            highlight: win.sharing
            onRun: {
                if (win.sharing) win.session.stopSharing()
                else if (!win.pcPoint) positionDialog.present(null)
                else if (enabled) shareDialog.open()
            }
        }
        Action {
            id: loginButton
            anchors.right: parent.right; anchors.rightMargin: 14
            anchors.verticalCenter: parent.verticalCenter
            highlight: win.live && !win.session.online
            width: 116
            enabled: win.live && (win.session.online || win.session.busy || (!win.prefs.waiting && (secret.text.length > 0 || !!win.prefs.saved)))
            label: !win.live ? "" : win.session.online ? win.trLabel("Disconnetti") : win.session.busy ? win.trLabel("Annulla") : win.trLabel("Accedi")
            onRun: {
                if (win.session.online || win.session.busy) win.session.logout()
                else if (win.desktop) win.desktop.login(secret.text)
                else win.session.login(secret.text)
                secret.clear()
            }
        }
    }
    Component { id: markerFactory; Marker {} }
    // Work in screen pixels. Changing the zoom can separate nearby points.
    // Only the callout moves, never the coordinate used for sharing or centering.
    function arrangePins(pins) {
        const gap = 8, h = 68
        const groups = []
        const layout = {}
        for (const pin of pins) {
            if (!pin.visible || !pin.coordinate.isValid) continue
            const p = map.fromCoordinate(pin.coordinate, false)
            if (!isFinite(p.x) || !isFinite(p.y) || p.x < 0 || p.y < 0 ||
                    p.x > map.width || p.y > map.height) continue
            const w = pin.naturalWidth
            groups.push({items: [{id: pin.person, x: p.x, y: p.y, w: w}],
                         x: p.x - w / 2, y: p.y - 21, w: w})
        }
        // Merging two rows can create another collision.
        for (let i = 0; i < groups.length; ++i) {
            const a = groups[i]
            for (let j = i + 1; j < groups.length; ++j) {
                const b = groups[j]
                if (Math.abs(a.y - b.y) >= h + gap || a.x + a.w + gap <= b.x ||
                        b.x + b.w + gap <= a.x) continue
                const row = a.items.concat(b.items).sort((l,r) => l.x - r.x || l.id - r.id)
                // Cap only the widest labels, reusing spare room from short ones.
                let free = Math.max(48 * row.length, map.width - gap * (row.length + 1))
                let limit = free
                const widths = row.map(p => p.w).sort((l,r) => l-r)
                for (let k = 0; k < widths.length; ++k) {
                    limit = Math.floor(free / (widths.length - k))
                    if (widths[k] >= limit) break
                    free -= widths[k]
                }
                const w = row.reduce((sum,p) => sum + Math.min(limit,p.w) + gap, -gap)
                const cx = (row[0].x + row[row.length-1].x) / 2
                const x = Math.max(gap, Math.min(map.width - gap - w, cx - w/2))
                const top = Math.min(...row.map(p => p.y))
                const bottom = Math.max(...row.map(p => p.y))
                const y = bottom + 26 + h <= map.height || top < map.height - bottom
                        ? Math.min(map.height - h - 4, bottom + 22)
                        : Math.max(4, top - h - 22)
                groups[i] = {items: row, x: x, y: y, w: w, limit: limit}
                groups.splice(j, 1)
                i = -1
                break
            }
        }
        for (const group of groups) {
            if (group.items.length === 1) continue
            const columns = Math.max(1, Math.floor((map.width - gap) / (80 + gap)))
            if (group.items.length > columns) {
                const rows = Math.ceil(group.items.length / columns)
                const cell = Math.floor((map.width - gap) / columns)
                const y = Math.max(2, Math.min(group.y, map.height - rows * (h + 3)))
                group.items.forEach((p,k) => {
                    const x = gap + (k % columns) * cell
                    const top = y + Math.floor(k / columns) * (h + 3)
                    layout[p.id] = {anchor: Qt.point(p.x - x, p.y - top), width: cell - gap}
                })
                continue
            }
            let x = group.x
            for (const p of group.items) {
                const w = Math.min(group.limit, p.w)
                layout[p.id] = {anchor: Qt.point(p.x - x, p.y - group.y), width: w}
                x += w + gap
            }
        }
        return layout
    }
    component Marker: MapQuickItem {
        id: pin
        required property int person
        objectName: "pin-" + nickname
        required property var sample
        readonly property var point: win.live && person > 0 ? win.points[nickname] : null
        coordinate: person === 0 ? (win.pcPoint || win.origin) : !win.live ? sample :
                    point ? QtPositioning.coordinate(point.lat, point.lon) : QtPositioning.coordinate()
        visible: !win.picking && (person === 0 ? !!win.pcPoint : (!win.live || !!point))
        readonly property string nickname: win.people[person]
        readonly property bool chosen: person > 0 && win.chat === person
        z: chosen ? 2 : 1
        readonly property real naturalWidth: Math.max(80, Math.min(who.implicitWidth, person === 0 ? 240 : 128) + 14)
        readonly property var slot: map.pinLayout[person]
        anchorPoint: slot ? slot.anchor : Qt.point(naturalWidth / 2, 21)
        sourceItem: Item {
            width: pin.slot ? pin.slot.width : pin.naturalWidth
            height: 68
            readonly property bool above: !!pin.slot && pin.anchorPoint.y > height / 2
            Rectangle {
                visible: !!pin.slot
                x: pin.anchorPoint.x
                y: pin.anchorPoint.y - height / 2
                readonly property real dx: parent.width / 2 - x
                readonly property real dy: (parent.above ? 65 : 3) - pin.anchorPoint.y
                width: Math.hypot(dx, dy)
                height: 2
                color: win.inks[pin.person]
                transformOrigin: Item.Left
                rotation: Math.atan2(dy, dx) * 180 / Math.PI
            }
            Rectangle {
                visible: !!pin.slot
                x: pin.anchorPoint.x - 5; y: pin.anchorPoint.y - 5
                width: 10; height: 10; radius: 5
                color: win.inks[pin.person]; border.width: 2; border.color: "white"
            }
            Rectangle {
                anchors.horizontalCenter: parent.horizontalCenter
                y: parent.above ? 26 : 0
                width: 42; height: 42; radius: 21
                color: win.inks[pin.person]
                border.color: pin.chosen ? "#80edff" : "#ffffff"
                border.width: pin.chosen ? 5 : 3
                Image { id: avatar; anchors.centerIn: parent; width: 32; height: 32; source: win.portrait(pin.person) }
                Text { visible: avatar.status !== Image.Ready; text: /^test[1-4]$/.test(pin.nickname) ? pin.nickname.slice(-1) : win.labels[pin.person][0].toUpperCase(); anchors.centerIn: parent; color: "white"; font.pixelSize: 19; font.bold: true }
            }
            Rectangle {
                y: parent.above ? 2 : 43; anchors.horizontalCenter: parent.horizontalCenter
                radius: 6; height: 23; width: who.width + 14
                color: pin.chosen ? "#88e8ff" : "#f0112034"
                Text {
                    id: who; anchors.centerIn: parent
                    text: pin.person === 0 ? win.pcCaption : win.labels[pin.person] +
                          (pin.point ? " · " + Qt.formatTime(new Date(Number(pin.point.time)), "HH:mm") : "")
                    textFormat: Text.PlainText
                    width: Math.min(implicitWidth, pin.sourceItem.width - 14)
                    elide: Text.ElideRight
                    font.pixelSize: 13; font.weight: Font.DemiBold
                    color: pin.chosen ? "#102136" : "#ffffff"
                }
            }
            HoverHandler { cursorShape: Qt.PointingHandCursor }
            TapHandler { onTapped: pin.person === 0 ? positionDialog.present(null) : win.openChat(pin.person) }
        }
    }
    Map {
        id: map
        objectName: "map"
        x: 0; y: accountBar.y + accountBar.height; width: parent.width
        height: Math.max(156, Math.min(win.usable-108, Math.round(win.usable*win.portion)))
        clip: true
        color: "#e5ecf2"
        copyrightsVisible: false
        plugin: Plugin {
            name: win.testMode ? "itemsoverlay" : "osm"
            PluginParameter { name: "osm.useragent"; value: "Nivalis/0.1.0-alpha.2.1 (+https://github.com/KlodCripta/nivalis)" }
            PluginParameter { name: "osm.mapping.providersrepository.disabled"; value: true }
            PluginParameter { name: "osm.mapping.prefetching_style"; value: "NoPrefetching" }
            PluginParameter { name: "osm.mapping.custom.host"; value: "https://tile.openstreetmap.org/" }
            PluginParameter { name: "osm.mapping.custom.datacopyright"; value: "© OpenStreetMap contributors" }
        }
        function chooseMap() {
            if (win.testMode || supportedMapTypes.length === 0) return
            const tileMap = supportedMapTypes[supportedMapTypes.length-1]
            if (tileMap.style === MapType.CustomMap) activeMapType = tileMap
            else console.warn("Nivalis: tipo di mappa personalizzato assente")
        }
        property var pins: []
        Component.onCompleted: {
            const samples = [[45.4713,9.1747],[45.4709,9.2018],[45.4616,9.1990],[45.4619,9.1785]]
            pins = win.people.map((n,i) => {
                const xy = samples[i % samples.length]
                const pin = markerFactory.createObject(map, {person:i, sample:QtPositioning.coordinate(xy[0], xy[1])})
                map.addMapItem(pin)
                return pin
            })
            chooseMap()
            win.resetMap()
        }
        onSupportedMapTypesChanged: chooseMap()
        center: win.origin
        zoomLevel: 14
        onMapReadyChanged: if (mapReady) console.log("Nivalis: Qt Location pronto. Piattaforma:", Qt.platform.pluginName)
        onErrorChanged: if (error !== Map.NoError) console.warn("Nivalis:", errorString)
        DragHandler { target: null; onTranslationChanged: delta => map.pan(-delta.x, -delta.y) }
        readonly property var pinLayout: {
            // fromCoordinate() depends on the viewport, including pan and zoom.
            if (!mapReady || !center.isValid || zoomLevel < 0 || width < 1 || height < 1) return {}
            return win.arrangePins(pins)
        }
    }
    Rectangle {
        visible: win.picking
        anchors.centerIn: map
        width: 32; height: 32; radius: 16
        color: "#bb142238"; border.color: "white"; border.width: 2
        Rectangle { anchors.centerIn: parent; width: 20; height: 2; color: win.tone("accent") }
        Rectangle { anchors.centerIn: parent; height: 20; width: 2; color: win.tone("accent") }
    }
    MouseArea {
        anchors.fill: map
        acceptedButtons: Qt.RightButton
        onClicked: event => {
            if (win.picking) return
            mapMenu.location = map.toCoordinate(Qt.point(event.x, event.y), false)
            mapMenu.showAt(this, event.x, event.y)
        }
        scrollGestureEnabled: true
        onWheel: event => {
            const angle = event.angleDelta.y
            const pixels = event.pixelDelta.y
            const step = angle !== 0 ? angle / 120 : pixels / 120
            if (!map.mapReady || step === 0) { event.accepted = false; return }
            const cursor = Qt.point(event.x, event.y)
            const focus = map.toCoordinate(cursor, false)
            const before = map.zoomLevel
            const next = Math.max(2, Math.min(19, before + step))
            if (next !== before) {
                map.zoomLevel = next
                if (focus.isValid) map.alignCoordinateToPoint(focus, cursor)
            }
            // Leave pixel-only streams unconsumed so Qt Quick forwards later updates.
            event.accepted = angle !== 0
        }
    }
    Rectangle {
        id: strip
        anchors.top: map.bottom; width: win.width; height: 26
        color: win.tone("bar")
        Text {
            x: 12; anchors.verticalCenter: parent.verticalCenter
            textFormat: Text.PlainText
            color: win.writeError ? win.tone("error") : win.tone("muted"); font.pixelSize: 12
            text: win.writeError ? win.trLabel("Errore di salvataggio") : map.error !== Map.NoError ? map.errorString
                  : win.picking ? win.trLabel("Scegli un punto")
                  : (win.pcPoint ? win.pointInfo : win.trLabel("Posizione PC assente")) +
                    (win.live ? "" : (win.compact ? " · demo" : win.trLabel(" · altri simulati"))) +
                    (win.width < 840 ? "" : "   ·   Zoom " + Number(map.zoomLevel.toFixed(2)))
            width: parent.width/2 - 48; elide: Text.ElideRight
        }
        Rectangle { anchors.centerIn: parent; width: 48; height: 4; radius: 2; color: split.containsMouse || split.pressed ? win.tone("accent") : "#7995ac" }
        MouseArea {
            id: split
            width: 78; height: parent.height; anchors.centerIn: parent
            cursorShape: Qt.SplitVCursor; hoverEnabled: true
            property real offset
            onPressed: ev => offset = ev.y
            onPositionChanged: ev => {
                if (pressed) {
                    const target = map.height + ev.y - offset
                    win.portion = Math.max(156, Math.min(win.usable-108, target))/win.usable
                }
            }
            onDoubleClicked: win.portion = 0.51
        }
        Attribution {
            objectName: "mapAttribution"
            anchors.right: parent.right; anchors.rightMargin: 12; anchors.verticalCenter: parent.verticalCenter
            theme: win.theme
        }
    }
    Rectangle {
        id: tabs
        anchors.top: strip.bottom; width: win.width; height: 48
        color: win.tone("panel")
        readonly property real tabWidth: Math.max(120, width / win.names.length)
        onWidthChanged: if (win.loaded) Qt.callLater(win.revealTab)
        Flickable {
            id: tabScroll
            anchors.fill: parent
            clip: true
            contentWidth: tabs.tabWidth * win.names.length
            contentHeight: height
            boundsBehavior: Flickable.StopAtBounds
            Basic.ScrollBar.horizontal: Basic.ScrollBar {
                policy: tabScroll.contentWidth > tabs.width + 0.1 ? Basic.ScrollBar.AlwaysOn : Basic.ScrollBar.AlwaysOff
                contentItem: Rectangle { implicitHeight: 5; radius: 2; color: "#7995ac" }
            }
            WheelHandler {
                onWheel: event => tabScroll.contentX = Math.max(0, Math.min(tabScroll.contentWidth - tabScroll.width,
                    tabScroll.contentX - (event.angleDelta.y || event.angleDelta.x)))
            }
            Row {
                Repeater {
                    model: win.names
                    delegate: Rectangle {
                        id: tab
                        required property int index
                        required property string modelData
                        property bool current: win.chat === index
                        height: tabs.height; width: tabs.tabWidth
                        activeFocusOnTab: true
                        color: hit.containsMouse || activeFocus ? win.tone("tabHover") : current ? win.tone("tabActive") : "transparent"
                        Accessible.name: modelData
                        Accessible.role: Accessible.PageTab
                        Accessible.onPressAction: win.openChat(index)
                        Keys.onReturnPressed: win.openChat(index)
                        Keys.onSpacePressed: win.openChat(index)
                        readonly property bool present: index > 0 && win.live && win.session.present.indexOf(win.people[index]) >= 0
                        Basic.ToolTip.visible: hit.containsMouse
                        Basic.ToolTip.delay: 450
                        Basic.ToolTip.text: !index || !win.live ? modelData : win.people[index] +
                            (present ? win.trLabel(" · Nel gruppo") : win.trLabel(" · Assente dal gruppo"))
                        Row {
                            anchors.centerIn: parent; spacing: 5
                            Image { id: thumb; source: tab.index ? win.portrait(tab.index) : ""; visible: status === Image.Ready && (tab.width >= 150 || !badge.visible); width: 26; height: 26 }
                            Rectangle {
                                width: 10; height: 10; radius: 5; anchors.verticalCenter: parent.verticalCenter
                                color: tab.present || !win.live || !tab.index ? win.colors[tab.index] : "transparent"
                                border.color: win.colors[tab.index]; border.width: 2
                            }
                            Text {
                                text: tab.modelData; textFormat: Text.PlainText
                                width: Math.min(implicitWidth, Math.max(24, tab.width - 28 - (thumb.visible ? 31 : 0) - badge.width - (marker.visible ? marker.width + 5 : 0)))
                                elide: Text.ElideRight; color: tab.current ? win.tone("text") : win.tone("muted")
                                font.pixelSize: 15; font.bold: tab.current; anchors.verticalCenter: parent.verticalCenter
                            }
                            Text {
                                id: marker
                                anchors.verticalCenter: parent.verticalCenter
                                visible: tab.index > 0 && !!win.points[win.people[tab.index]]
                                text: "⌖"; color: win.tone("text"); font.pixelSize: 15
                            }
                            Rectangle {
                                id: badge
                                objectName: "unread-" + tab.index
                                visible: (win.unread[tab.index] || 0) > 0
                                anchors.verticalCenter: parent.verticalCenter
                                width: visible ? Math.max(20, counter.implicitWidth + 10) : 0
                                height: 20; radius: 10
                                color: win.colors[tab.index]
                                Text {
                                    id: counter
                                    anchors.centerIn: parent
                                    text: win.unread[tab.index] > 99 ? "99+" : String(win.unread[tab.index] || 0)
                                    color: win.theme === "Snow" ? "white" : "#08182b"
                                    font.pixelSize: 12; font.bold: true
                                }
                            }
                        }
                        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 3; color: win.colors[tab.index]; visible: tab.current }
                        MouseArea { id: hit; anchors.fill: parent; cursorShape: Qt.PointingHandCursor; hoverEnabled: true; onClicked: win.openChat(tab.index) }
                    }
                }
            }
        }
    }
    Rectangle {
        id: familyBar
        objectName: "familyBar"
        width: win.width
        anchors.top: tabs.bottom
        visible: win.live && win.chat === 0 && win.session.online
        height: visible ? 28 : 0
        color: win.live && win.session.inFamily ? win.tone("status") : win.tone("warning")
        Text {
            anchors.centerIn: parent
            font.pixelSize: 13
            color: win.live && win.session.inFamily ? win.tone("statusText") : win.tone("warningText")
            text: win.live ? win.trLabel(win.session.familyStatus) + (win.pointCount ? win.trLabel("   ·   Punti ricevuti: ") + win.pointCount : "") : ""
        }
    }
    ListView {
        id: history
        objectName: "history"
        anchors.top: familyBar.bottom; anchors.bottom: composer.top
        width: win.width
        clip: true
        spacing: 8
        header: Item { width: 1; height: 12 }
        footer: Item { width: 1; height: 12 }
        boundsBehavior: Flickable.StopAtBounds
        model: win.threads[win.chat] || null
        section.property: "day"
        section.criteria: ViewSection.FullString
        section.delegate: Item {
            required property string section
            width: history.width
            height: 34
            Rectangle {
                height: 1; color: win.tone("divider")
                anchors.verticalCenter: parent.verticalCenter
                anchors.left: parent.left; anchors.leftMargin: 20
                anchors.right: dayText.left; anchors.rightMargin: 14
            }
            Text {
                id: dayText
                objectName: "dateSeparator"
                anchors.centerIn: parent
                text: win.dayLabel(parent.section, win.today)
                font.pixelSize: 13; font.weight: Font.DemiBold
                color: win.tone("muted")
            }
            Rectangle {
                height: 1; color: win.tone("divider")
                anchors.verticalCenter: parent.verticalCenter
                anchors.left: dayText.right; anchors.leftMargin: 14
                anchors.right: parent.right; anchors.rightMargin: 20
            }
        }
        delegate: Item {
            id: line
            required property int sender
            required property string body
            required property string stamp
            required property string delivery
            readonly property bool mine: sender === 0
            width: history.width; height: bubble.height
            Rectangle {
                id: bubble
                width: Math.min(line.width * 0.77, 28 + Math.max(msg.implicitWidth,
                                author.visible ? author.implicitWidth : 0, info.implicitWidth))
                height: msg.y + msg.height + 3 + info.implicitHeight + 7
                x: line.mine ? line.width-width-18 : 18
                color: line.mine ? win.outgoingColor : win.incomingColor
                radius: win.theme === "Midnight" ? 13 : 10
                border.width: win.theme === "Midnight" ? 0 : 1
                border.color: win.tone(line.mine ? "outgoingBorder" : "incomingBorder")
                Text {
                    id: author
                    visible: !line.mine
                    x: 14; y: 8
                    width: parent.width - 28
                    elide: Text.ElideRight
                    text: line.sender < 0 ? win.trLabel("Contatto rimosso") : win.names[line.sender]; textFormat: Text.PlainText
                    font.pixelSize: 13; font.weight: Font.DemiBold
                    color: line.sender < 0 ? win.tone("muted") : win.colors[line.sender]
                }
                Row {
                    id: info
                    anchors.right: parent.right; anchors.rightMargin: 12
                    anchors.bottom: parent.bottom; anchors.bottomMargin: 7
                    spacing: 5
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: line.stamp; font.pixelSize: 12
                        color: line.mine ? win.tone("outgoingTime") : win.tone("timestamp")
                    }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        objectName: "deliveryMark"
                        text: win.deliveryMark(line.delivery)
                        visible: line.mine && text.length > 0
                        color: text === "!" ? "#ffddad" : text === "✓✓" ? "#8ff9d1" : "#e2f2ff"
                        font.pixelSize: 14
                        font.bold: true
                        font.letterSpacing: text === "✓✓" ? -2 : 0
                        Accessible.name: win.trLabel(line.delivery)
                        HoverHandler { id: markHover }
                        Basic.ToolTip.visible: markHover.hovered
                        Basic.ToolTip.delay: 250
                        Basic.ToolTip.text: line.delivery === "Consegnato"
                            ? win.trLabel("Consegna confermata dal dispositivo del destinatario")
                            : line.delivery === "Confermato dal gruppo"
                            ? win.trLabel("Confermato dalla stanza Famiglia") : win.trLabel(line.delivery)
                    }
                }
                TextEdit {
                    readOnly: true
                    selectByMouse: true
                    persistentSelection: messageMenu.visible
                    selectByKeyboard: true
                    selectionColor: win.tone("accent")
                    selectedTextColor: win.theme === "Snow" ? "white" : "#102136"
                    id: msg
                    x: 14; y: author.visible ? author.y + author.height + 4 : 9
                    width: parent.width - 28
                    text: line.body; textFormat: TextEdit.PlainText
                    color: line.mine ? "white" : win.messageColor; font.pixelSize: 16
                    wrapMode: TextEdit.Wrap
                }
                MouseArea {
                    anchors.fill: parent
                    acceptedButtons: Qt.RightButton
                    onClicked: event => {
                        messageMenu.body = line.body
                        messageMenu.excerpt = msg.selectedText || ""
                        messageMenu.showAt(this, event.x, event.y)
                    }
                }
            }
        }
        Component.onCompleted: Qt.callLater(win.last)
        onHeightChanged: Qt.callLater(win.last)
    }
    Text {
        anchors.centerIn: history
        width: history.width - 36; elide: Text.ElideRight
        textFormat: Text.PlainText; horizontalAlignment: Text.AlignHCenter
        visible: win.live && history.count === 0 && (!win.session.online || win.canSend)
        color: win.tone("muted"); font.pixelSize: 15
        text: !win.canSend ? win.trLabel("Accedi per scambiare messaggi")
              : win.chat === 0 ? win.trLabel("Scrivi il primo messaggio alla famiglia")
              : win.trLabel("Inizia la conversazione con ") + win.names[win.chat]
    }
    Rectangle {
        id: composer
        anchors.bottom: parent.bottom; width: win.width; height: 68
        color: win.tone("panel")
        Rectangle {
            x: 14; y: 12; height: 44
            width: sendBtn.x - 24
            radius: 11; color: win.tone("field")
            border.color: input.activeFocus ? win.tone("focus") : win.tone("border")
            Text {
                x: 14; anchors.verticalCenter: parent.verticalCenter
                textFormat: Text.PlainText
                width: parent.width - 28; elide: Text.ElideRight
                text: win.chat ? win.trLabel("Scrivi a ") + win.names[win.chat] + "…"
                      : win.live && !win.canSend ? win.trLabel("Bozza per la famiglia…") : win.trLabel("Scrivi alla famiglia…")
                visible: !input.text.length; color: win.tone("muted"); font.pixelSize: 15
            }
            TextInput {
                id: input
                objectName: "input"
                anchors.fill: parent; anchors.leftMargin: 14; anchors.rightMargin: 14
                verticalAlignment: TextInput.AlignVCenter
                font.pixelSize: 16; color: win.tone("text")
                selectionColor: "#2269a7"; selectedTextColor: "white"
                maximumLength: 3000
                clip: true; selectByMouse: true; activeFocusOnTab: true
                Accessible.name: win.trLabel("Messaggio per ") + win.names[win.chat]
                persistentSelection: draftMenu.visible
                Keys.onPressed: event => {
                    if (event.key === Qt.Key_Menu ||
                            (event.key === Qt.Key_F10 && (event.modifiers & Qt.ShiftModifier))) {
                        draftMenu.showAt(input, cursorRectangle.x, cursorRectangle.y + cursorRectangle.height)
                        event.accepted = true
                    }
                }
                onAccepted: win.send()
            }
            EditArea { field: input; menu: draftMenu }
        }
        Action {
            id: sendBtn
            label: win.trLabel("Invia"); highlight: true; enabled: win.canSend && input.text.trim().length > 0
            width: 86; height: 44; y: 12
            anchors.right: parent.right; anchors.rightMargin: 14
            onRun: win.send()
        }
    }
}
