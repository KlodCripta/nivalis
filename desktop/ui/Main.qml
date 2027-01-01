// SPDX-License-Identifier: GPL-3.0-only
// Lab 05: opt-in room presence for manually selected points.
import QtQuick
import QtQuick.Controls.Basic as Basic
import QtLocation
import QtPositioning

Window {
    id: win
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
    property var unread: [0,0,0,0]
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
            else if (record.sender > 0) win.countUnread(thread, win.unread[thread] + 1)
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
    title: "Nivalis  ·  Lab 05  ·  " + (live ? session.address : "Demo locale")
    color: "#0f192a"
    readonly property var origin: QtPositioning.coordinate(45.4654, 9.1885)
    readonly property var names: ["Famiglia", people[1], people[2], people[3]]
    function ordinal(i) { return live ? Number(people[i].slice(-1)) - 1 : i }
    readonly property var markerPalette: ["#71d9ff", "#d9a7ff", "#ffcb78", "#6ae4b7"]
    readonly property var fills: ["#1265c1", "#8436bc", "#b65806", "#08735b"]
    readonly property var colors: [markerPalette[ordinal(0)], markerPalette[ordinal(1)], markerPalette[ordinal(2)], markerPalette[ordinal(3)]]
    readonly property var inks: [fills[ordinal(0)], fills[ordinal(1)], fills[ordinal(2)], fills[ordinal(3)]]
    property int chat: 0
    property real portion: 0.51
    readonly property int usable: height - 202 - accountBar.height
    readonly property var threads: [family,directOne,directTwo,directThree]
    function loadHistory() {
        for (let i = 0; i < threads.length; ++i) {
            if (live) threads[i].clear()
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
    onActiveChanged: if (active) today = dayKey(new Date())
    Timer {
        interval: 30000
        running: win.visible
        repeat: true
        onTriggered: win.today = win.dayKey(new Date())
    }
    function dayLabel(key, current) {
        if (!key || key === "demo") return "Esempio"
        if (key === current) return "Oggi"
        const parts = key.split("-").map(Number)
        const day = new Date(parts[0], parts[1] - 1, parts[2], 12)
        const next = new Date(parts[0], parts[1] - 1, parts[2] + 1, 12)
        if (dayKey(next) === current) return "Ieri"
        return day.toLocaleDateString(Qt.locale("it_IT"), "d MMMM yyyy")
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
    Component.onCompleted: { loadHistory(); applyProfile() }
    onClosing: event => { event.accepted = flushDraft() || input.text.length === 0 }

    readonly property bool compact: width < 670
    function last() { history.positionViewAtEnd() }
    function openChat(i) {
        if (i < 0 || i >= threads.length) return
        if (!flushDraft()) return
        chat = i
        if (live && i > 0) focusPoint(i)
        else if (live && pointCount && !picking) resetMap()
        countUnread(i, 0)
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
            color: "#16283e"
            border.color: "#47617f"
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
            color: option.enabled ? "#f4f8ff" : "#899db4"
            font.pixelSize: 14
            verticalAlignment: Text.AlignVCenter
        }
        background: Rectangle {
            color: option.highlighted || option.hovered ? "#2d4d70" : "transparent"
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
        Choice { text: "Taglia"; enabled: input.selectionStart !== input.selectionEnd; onTriggered: input.cut() }
        Choice { text: "Copia"; enabled: input.selectionStart !== input.selectionEnd; onTriggered: input.copy() }
        Choice { text: "Incolla"; enabled: input.canPaste; onTriggered: input.paste() }
        Choice { text: "Seleziona tutto"; enabled: input.length > 0; onTriggered: input.selectAll() }
    }
    ContextPopup {
        id: passwordMenu
        objectName: "passwordMenu"
        Choice { text: "Incolla"; enabled: secret.canPaste; onTriggered: secret.paste() }
        Choice { text: "Seleziona tutto"; enabled: secret.length > 0; onTriggered: secret.selectAll() }
        Choice { text: "Svuota campo"; enabled: secret.length > 0; onTriggered: secret.clear() }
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
        Choice { text: "Copia messaggio"; onTriggered: clipWriter.put(messageMenu.body) }
        Choice {
            text: "Copia selezione"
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
            text: "Imposta qui la posizione del PC"
            enabled: !!mapMenu.location && mapMenu.location.isValid
            onTriggered: positionDialog.present(mapMenu.location)
        }
        Choice {
            text: "Copia coordinate"
            enabled: !!mapMenu.location && mapMenu.location.isValid
            onTriggered: {
                const p = mapMenu.location
                clipWriter.put(p.latitude.toFixed(6) + ", " + p.longitude.toFixed(6))
            }
        }
        Choice {
            text: "Centra qui"
            enabled: !!mapMenu.location && mapMenu.location.isValid
            onTriggered: map.center = mapMenu.location
        }
        Choice { text: "Ricentra mappa"; onTriggered: win.resetMap() }
    }

    component Action: Rectangle {
        id: act
        required property string label
        property bool highlight: false
        signal run()
        activeFocusOnTab: true
        height: 36
        width: Math.max(36, caption.implicitWidth + 22)
        radius: 9
        color: !enabled ? "#21344d" : mouse.pressed ? "#37658b" :
               highlight ? (mouse.containsMouse ? "#a3e6ff" : "#71d9ff") :
               mouse.containsMouse ? "#304c69" : "#20354d"
        border.color: activeFocus ? "white" : "transparent"
        Text {
            id: caption
            anchors.centerIn: parent
            text: act.label
            font.pixelSize: text.length === 1 ? 21 : 14
            font.weight: Font.DemiBold
            color: !act.enabled ? "#8ea6be" : act.highlight ? "#0e263d" : "#e4f3ff"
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
        objectName: "shareDialog"
        parent: win.contentItem
        anchors.centerIn: parent
        width: Math.min(446, win.width - 32)
        modal: true
        focus: true
        padding: 21
        background: Rectangle { radius: 16; color: "#142238"; border.color: "#395773" }
        contentItem: Column {
            spacing: 15
            Text { text: "Condividere con Famiglia?"; font.pixelSize: 20; font.bold: true; color: "#ffffff" }
            Text {
                width: parent.width; wrapMode: Text.Wrap
                color: "#d8e7f8"; font.pixelSize: 15
                text: "Tutti i presenti nella stanza, anche chi entra dopo, possono vedere questo punto finché lo condividi. Il server riceve coordinate e orario ogni minuto."
            }
            Text {
                width: parent.width; wrapMode: Text.Wrap
                font.pixelSize: 14; color: "#91e5ff"
                text: "Punto manuale  ·  " + (win.pcPoint ? win.pcPoint.latitude.toFixed(5) + ", " + win.pcPoint.longitude.toFixed(5) : "")
            }
            Text {
                width: parent.width; wrapMode: Text.Wrap
                font.pixelSize: 14; color: "#b9cde0"
                text: "Se cambi punto, profilo Wi-Fi o ti disconnetti, la condivisione si ferma. Usa solo luoghi di prova."
            }
            Row {
                anchors.right: parent.right; spacing: 10
                Action { label: "Annulla"; onRun: shareDialog.close() }
                Action {
                    objectName: "confirmShare"
                    label: "Condividi punto"; highlight: true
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
        color: "#142238"
        width: parent.width; height: 60
        Image {
            x: 15; y: 9; width: 42; height: 42
            fillMode: Image.PreserveAspectFit
            mipmap: true
            source: "qrc:/assets/nivalis.png"
        }
        Text {
            x: 67; anchors.verticalCenter: parent.verticalCenter
            visible: win.width >= 600
            text: "Nivalis"; font.pixelSize: 24; font.bold: true; color: "#f7fbff"
        }
        Row {
            anchors.right: tools.left; anchors.rightMargin: 20
            anchors.verticalCenter: parent.verticalCenter
            spacing: 7
            Rectangle { width: 8; height: 8; radius: 4; color: win.live && win.session.online ? "#6ae4b7" : "#f1be74"; anchors.verticalCenter: parent.verticalCenter }
            Text { text: win.live ? win.people[0] : win.compact ? "Demo" : "Demo locale"; font.pixelSize: 14; color: "#dce9f7" }
        }
        Row {
            id: tools
            anchors.right: parent.right; anchors.rightMargin: 14
            anchors.verticalCenter: parent.verticalCenter; spacing: 6
            Action {
                objectName: "positionButton"
                label: "Posizione PC"
                onRun: positionDialog.present(null)
            }
            Action { label: "−"; onRun: map.zoomLevel = Math.max(2, Math.round(map.zoomLevel)-1) }
            Action { label: "+"; onRun: map.zoomLevel = Math.min(19, Math.round(map.zoomLevel)+1) }
            Action { label: "Ricentra"; onRun: win.resetMap() }
        }
    }
    Rectangle {
        visible: win.picking
        width: win.width; height: header.height; color: "#142238"
        Text {
            x: 14; anchors.verticalCenter: parent.verticalCenter
            width: pickingTools.x - 24; wrapMode: Text.Wrap
            text: win.pickSuggestion ? "Verifica il punto sotto il mirino" : "Sposta la mappa sotto il mirino"
            color: "#e5f7ff"; font.pixelSize: 15; font.bold: true
        }
        Row {
            id: pickingTools
            anchors.right: parent.right; anchors.rightMargin: 14
            anchors.verticalCenter: parent.verticalCenter; spacing: 6
            Action { label: "−"; onRun: map.zoomLevel = Math.max(2, Math.round(map.zoomLevel)-1) }
            Action { label: "+"; onRun: map.zoomLevel = Math.min(19, Math.round(map.zoomLevel)+1) }
            Action { label: "Annulla"; onRun: win.cancelPick() }
            Action {
                objectName: "pickCenter"
                label: "Avanti"; highlight: true; enabled: map.mapReady && map.center.isValid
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
        color: "#1d3148"
        visible: win.live
        Text {
            x: 16
            anchors.verticalCenter: parent.verticalCenter
            width: secretBox.visible ? secretBox.x - 26 : shareButton.visible ? shareButton.x - 26 : loginButton.x - 30
            font.pixelSize: 14
            textFormat: Text.PlainText
            elide: Text.ElideRight
            text: !win.live ? "" : win.session.online
                  ? (win.session.shareError || (win.sharing ? "Posizione condivisa · Famiglia" :
                    (win.width < 754 ? "Connesso" : win.session.address + "   ·   Connesso con TLS")))
                  : win.session.status
            color: win.live && win.session.online ? "#6ae4b7" : "#ffe1aa"
        }
        Rectangle {
            id: secretBox
            anchors.right: loginButton.left; anchors.rightMargin: 10
            anchors.verticalCenter: parent.verticalCenter
            width: Math.min(280, win.width * 0.38)
            height: 36; radius: 8
            color: "#101e31"; border.color: secret.activeFocus ? "#71d9ff" : "#485f79"
            visible: win.live && !win.session.online && !win.session.busy
            Text {
                anchors.verticalCenter: parent.verticalCenter; x: 12
                text: "Password XMPP"; color: "#adc2d7"; font.pixelSize: 14
                visible: !secret.text.length
            }
            TextInput {
                id: secret
                objectName: "passwordInput"
                anchors.fill: parent; anchors.leftMargin: 12; anchors.rightMargin: 12
                verticalAlignment: TextInput.AlignVCenter
                activeFocusOnTab: true; color: "white"; clip: true
                echoMode: TextInput.Password
                inputMethodHints: Qt.ImhHiddenText | Qt.ImhNoPredictiveText | Qt.ImhSensitiveData
                Accessible.name: "Password XMPP"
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
            enabled: visible && (win.sharing || (!!win.pcPoint && !win.picking))
            label: win.sharing ? "Interrompi" : "Condividi punto"
            highlight: win.sharing
            onRun: {
                if (win.sharing) win.session.stopSharing()
                else if (enabled) shareDialog.open()
            }
        }
        Action {
            id: loginButton
            anchors.right: parent.right; anchors.rightMargin: 14
            anchors.verticalCenter: parent.verticalCenter
            highlight: win.live && !win.session.online
            width: 116
            enabled: win.live && (win.session.online || win.session.busy || secret.text.length > 0)
            label: !win.live ? "" : win.session.online ? "Disconnetti" : win.session.busy ? "Annulla" : "Accedi"
            onRun: {
                if (win.session.online || win.session.busy) win.session.logout()
                else win.session.login(secret.text)
                secret.clear()
            }
        }
    }
    function markerOwner(i) { return live ? people.indexOf("test" + (i + 1)) : i }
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
        // Merging two rows can create another collision. At most three merges.
        for (let i = 0; i < groups.length; ++i) {
            const a = groups[i]
            for (let j = i + 1; j < groups.length; ++j) {
                const b = groups[j]
                if (Math.abs(a.y - b.y) >= h + gap || a.x + a.w + gap <= b.x ||
                        b.x + b.w + gap <= a.x) continue
                const row = a.items.concat(b.items).sort((l,r) => l.x - r.x || l.id - r.id)
                // Cap only the widest labels, reusing spare room from short ones.
                let free = map.width - gap * (row.length + 1)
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
                Text { text: win.live ? pin.nickname.slice(-1) : pin.nickname[0]; anchors.centerIn: parent; color: "white"; font.pixelSize: 19; font.bold: true }
            }
            Rectangle {
                y: parent.above ? 2 : 43; anchors.horizontalCenter: parent.horizontalCenter
                radius: 6; height: 23; width: who.width + 14
                color: pin.chosen ? "#88e8ff" : "#f0112034"
                Text {
                    id: who; anchors.centerIn: parent
                    text: pin.person === 0 ? win.pcCaption : pin.nickname +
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
            PluginParameter { name: "osm.useragent"; value: "Nivalis/0.0.1-dev (+https://github.com/KlodCripta/nivalis)" }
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
        Component.onCompleted: { chooseMap(); win.resetMap() }
        onSupportedMapTypesChanged: chooseMap()
        center: win.origin
        zoomLevel: 14
        onMapReadyChanged: if (mapReady) console.log("Nivalis: Qt Location pronto. Piattaforma:", Qt.platform.pluginName)
        onErrorChanged: if (error !== Map.NoError) console.warn("Nivalis:", errorString)
        DragHandler { target: null; onTranslationChanged: delta => map.pan(-delta.x, -delta.y) }
        readonly property var pinLayout: {
            // fromCoordinate() depends on the viewport, including pan and zoom.
            if (!mapReady || !center.isValid || zoomLevel < 0 || width < 1 || height < 1) return {}
            return win.arrangePins([pinA, pinB, pinC, pinD])
        }
        Marker { id: pinA; person: win.markerOwner(0); sample: QtPositioning.coordinate(45.4713,9.1747) }
        Marker { id: pinB; person: win.markerOwner(1); sample: QtPositioning.coordinate(45.4709,9.2018) }
        Marker { id: pinC; person: win.markerOwner(2); sample: QtPositioning.coordinate(45.4616,9.1990) }
        Marker { id: pinD; person: win.markerOwner(3); sample: QtPositioning.coordinate(45.4619,9.1785) }
    }
    Rectangle {
        visible: win.picking
        anchors.centerIn: map
        width: 32; height: 32; radius: 16
        color: "#bb142238"; border.color: "white"; border.width: 2
        Rectangle { anchors.centerIn: parent; width: 20; height: 2; color: "#71d9ff" }
        Rectangle { anchors.centerIn: parent; height: 20; width: 2; color: "#71d9ff" }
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
        color: "#1d3148"
        Text {
            x: 12; anchors.verticalCenter: parent.verticalCenter
            textFormat: Text.PlainText
            color: win.writeError ? "#ffb9af" : "#c5daec"; font.pixelSize: 12
            text: win.writeError ? "Errore di salvataggio" : map.error !== Map.NoError ? map.errorString
                  : win.picking ? "Scegli un punto"
                  : (win.pcPoint ? win.pointInfo : "Posizione PC assente") +
                    (win.live ? "" : (win.compact ? " · demo" : " · altri simulati")) +
                    (win.width < 840 ? "" : "   ·   Zoom " + Number(map.zoomLevel.toFixed(2)))
            width: parent.width/2 - 48; elide: Text.ElideRight
        }
        Rectangle { anchors.centerIn: parent; width: 48; height: 4; radius: 2; color: split.containsMouse || split.pressed ? "#72dafa" : "#7995ac" }
        MouseArea {
            id: split
            width: 100; height: parent.height; anchors.centerIn: parent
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
        Text {
            anchors.right: parent.right; anchors.rightMargin: 12; anchors.verticalCenter: parent.verticalCenter
            text: '<a href="https://www.openstreetmap.org/copyright">© OpenStreetMap contributors</a>'
            linkColor: "#c9e6ff"; font.pixelSize: 12
            onLinkActivated: link => Qt.openUrlExternally(link)
        }
    }
    Rectangle {
        id: tabs
        anchors.top: strip.bottom; width: win.width; height: 48
        color: "#142238"
        Row {
            anchors.fill: parent
            Repeater {
                model: win.names
                delegate: Rectangle {
                    id: tab
                    required property int index
                    required property string modelData
                    property bool current: win.chat === index
                    height: tabs.height; width: tabs.width / 4
                    activeFocusOnTab: true
                    color: hit.containsMouse || activeFocus ? "#263d55" : current ? "#1c324b" : "transparent"
                    Accessible.name: modelData
                    Accessible.role: Accessible.PageTab
                    Accessible.onPressAction: win.openChat(index)
                    Keys.onReturnPressed: win.openChat(index)
                    Keys.onSpacePressed: win.openChat(index)
                    Row {
                        anchors.centerIn: parent; spacing: 8
                        Rectangle { width: 8; height: 8; radius: 4; anchors.verticalCenter: parent.verticalCenter; color: win.colors[tab.index] }
                        Text { text: tab.modelData + (tab.index > 0 && win.points[tab.modelData] ? "  ⌖" : "") + (win.unread[tab.index] ? "  (" + win.unread[tab.index] + ")" : ""); textFormat: Text.PlainText; width: Math.min(implicitWidth, tab.width - 30); elide: Text.ElideRight; color: tab.current ? "#ffffff" : "#c3cee0"; font.pixelSize: 15; font.bold: tab.current }
                    }
                    Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 3; color: win.colors[tab.index]; visible: tab.current }
                    MouseArea { id: hit; anchors.fill: parent; cursorShape: Qt.PointingHandCursor; hoverEnabled: true; onClicked: win.openChat(tab.index) }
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
        color: win.live && win.session.inFamily ? "#122e36" : "#332b25"
        Text {
            anchors.centerIn: parent
            font.pixelSize: 13
            color: win.live && win.session.inFamily ? "#83e9c6" : "#ffe1aa"
            text: win.live ? win.session.familyStatus + (win.pointCount ? "   ·   Punti ricevuti: " + win.pointCount : "") : ""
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
        model: win.threads[win.chat]
        section.property: "day"
        section.criteria: ViewSection.FullString
        section.delegate: Item {
            required property string section
            width: history.width
            height: 34
            Rectangle {
                height: 1; color: "#2b425b"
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
                color: "#a9c5df"
            }
            Rectangle {
                height: 1; color: "#2b425b"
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
                color: line.mine ? "#19599e" : "#25364e"; radius: 13
                Text {
                    id: author
                    visible: !line.mine
                    x: 14; y: 8
                    width: parent.width - 28
                    elide: Text.ElideRight
                    text: win.names[line.sender]; textFormat: Text.PlainText
                    font.pixelSize: 13; font.weight: Font.DemiBold
                    color: win.colors[line.sender]
                }
                Row {
                    id: info
                    anchors.right: parent.right; anchors.rightMargin: 12
                    anchors.bottom: parent.bottom; anchors.bottomMargin: 7
                    spacing: 5
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: line.stamp; font.pixelSize: 12
                        color: line.mine ? "#d9efff" : "#acbed7"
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
                        Accessible.name: line.delivery
                        HoverHandler { id: markHover }
                        Basic.ToolTip.visible: markHover.hovered
                        Basic.ToolTip.delay: 250
                        Basic.ToolTip.text: line.delivery === "Consegnato"
                            ? "Consegna confermata dal dispositivo del destinatario"
                            : line.delivery === "Confermato dal gruppo"
                            ? "Confermato dalla stanza Famiglia" : line.delivery
                    }
                }
                TextEdit {
                    readOnly: true
                    selectByMouse: true
                    persistentSelection: messageMenu.visible
                    selectByKeyboard: true
                    selectionColor: "#71d9ff"
                    selectedTextColor: "#102136"
                    id: msg
                    x: 14; y: author.visible ? author.y + author.height + 4 : 9
                    width: parent.width - 28
                    text: line.body; textFormat: TextEdit.PlainText
                    color: "#f5f8ff"; font.pixelSize: 16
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
        visible: win.live && history.count === 0 && (!win.session.online || win.canSend)
        color: "#abbed3"; font.pixelSize: 15
        text: !win.canSend ? "Accedi per scambiare messaggi"
              : win.chat === 0 ? "Scrivi il primo messaggio alla famiglia"
              : "Inizia la conversazione con " + win.names[win.chat]
    }
    Rectangle {
        id: composer
        anchors.bottom: parent.bottom; width: win.width; height: 68
        color: "#142238"
        Rectangle {
            x: 14; y: 12; height: 44
            width: sendBtn.x - 24
            radius: 11; color: "#1d2e45"
            border.color: input.activeFocus ? "#6095bc" : "#344961"
            Text {
                x: 14; anchors.verticalCenter: parent.verticalCenter
                textFormat: Text.PlainText
                text: win.chat ? "Scrivi a " + win.names[win.chat] + "…"
                      : win.live && !win.canSend ? "Bozza per la famiglia…" : "Scrivi alla famiglia…"
                visible: !input.text.length; color: "#a6bad2"; font.pixelSize: 15
            }
            TextInput {
                id: input
                objectName: "input"
                anchors.fill: parent; anchors.leftMargin: 14; anchors.rightMargin: 14
                verticalAlignment: TextInput.AlignVCenter
                font.pixelSize: 16; color: "white"
                selectionColor: "#2269a7"; selectedTextColor: "white"
                maximumLength: 3000
                clip: true; selectByMouse: true; activeFocusOnTab: true
                Accessible.name: "Messaggio per " + win.names[win.chat]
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
            label: "Invia"; highlight: true; enabled: win.canSend && input.text.trim().length > 0
            width: 86; height: 44; y: 12
            anchors.right: parent.right; anchors.rightMargin: 14
            onRun: win.send()
        }
    }
}
