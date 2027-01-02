// SPDX-License-Identifier: GPL-3.0-only
import QtQuick
import "Language.js" as Lang
import "Themes.js" as Themes
import QtQuick.Controls.Basic as Basic
import QtPositioning

Basic.Popup {
    id: dialog
    property bool english: false
    property string theme: "Midnight"
    function trLabel(s) { return english ? (Lang.translations[s] || s) : s }
    function tone(role) { return Themes.value(theme, role) }
    objectName: "positionDialog"
    required property var store
    required property bool hasPoint
    required property var placeSearch
    signal pick(var result)
    property bool searching: false
    property bool busy: false
    property var results: []
    function stopSearch() {
        busy = false
        if (placeSearch) placeSearch.cancel()
        results = []
        query.clear()
        searching = false
        error = ""
    }
    function submitSearch() {
        if (!searching || busy || !placeSearch) return
        busy = true
        results = []
        error = ""
        placeSearch.search(query.text)
    }
    function preview(result) {
        if (!searching || busy || editingKey !== profileKey) return
        pick(result)
        close()
    }
    Connections {
        target: dialog.placeSearch
        function onFinished(places, message) {
            if (!dialog.searching || !dialog.busy || !dialog.visible) return
            dialog.busy = false
            dialog.results = places
            dialog.error = message
            matches.positionViewAtBeginning()
        }
    }
    signal usePoint(var point, string label)
    signal clearPoint()
    property var candidate: null
    required property string profileKey
    required property string profileName
    property string editingKey: ""
    property string error: ""
    property bool deleting: false
    property bool renaming: false
    readonly property bool overview: !searching && !renaming && !deleting && !candidate
    property bool firstPlace: false
    property var saved: ({})
    readonly property bool known: saved.latitude !== undefined

    function present(point, suggestion) {
        stopSearch()
        editingKey = profileKey
        saved = store.place(editingKey)
        firstPlace = editingKey.length > 0 && !store.hasPlaces()
        placeName.text = suggestion || saved.label || (firstPlace ? dialog.trLabel("Casa") : "")
        street.text = suggestion ? "" : (saved.address || "")
        showPoint(point)
    }
    function showPoint(point) {
        candidate = point
        error = ""
        deleting = false
        renaming = false
        open()
    }
    function choose(remember) {
        if (editingKey !== profileKey || !candidate || !candidate.isValid) return
        const title = placeName.text.trim() || dialog.trLabel("Manuale")
        if (remember && !store.savePlace(editingKey, placeName.text, street.text,
                                         candidate.latitude, candidate.longitude)) {
            error = "Impossibile salvare il luogo."
            return
        }
        usePoint(candidate, title)
        close()
    }
    function saveName() {
        if (store.saveDeviceName(deviceNameField.text)) close()
        else error = "Impossibile salvare il nome del PC."
    }
    onAboutToHide: if (searching) stopSearch()
    onClosed: {
        deviceNameField.clear()
        placeName.clear()
        street.clear()
        saved = ({})
        candidate = null
    }

    anchors.centerIn: parent
    width: 454
    height: panel.implicitHeight + 40
    padding: 20
    modal: true
    focus: true
    closePolicy: Basic.Popup.CloseOnEscape | Basic.Popup.CloseOnPressOutside
    background: Rectangle { radius: 16; color: dialog.tone("panel"); border.color: dialog.tone("border") }
    component Option: Basic.Button {
        id: option
        property bool primary: false
        property bool danger: false
        height: 39
        width: panel.width
        hoverEnabled: true
        contentItem: Text {
            text: option.text
            color: !option.enabled ? dialog.tone("disabledText") : option.primary ? dialog.tone("primaryText") :
                   option.danger ? dialog.tone("error") : dialog.tone("buttonText")
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            font.pixelSize: 14
            font.weight: Font.DemiBold
        }
        background: Rectangle {
            radius: 8
            color: !option.enabled ? dialog.tone("disabled") : option.primary ? (option.hovered ? dialog.tone("primaryHover") : dialog.tone("primary")) :
                   (option.hovered && option.enabled ? dialog.tone("hover") : dialog.tone("button"))
            border.color: option.visualFocus ? "white" : "transparent"
        }
    }
    component Field: Basic.TextField {
        width: panel.width; height: 38
        leftPadding: 11; rightPadding: 11
        font.pixelSize: 14
        color: dialog.tone("text"); placeholderTextColor: dialog.tone("muted")
        selectByMouse: true
        background: Rectangle {
            radius: 7; color: dialog.tone("canvas")
            border.color: parent.activeFocus ? dialog.tone("accent") : dialog.tone("border")
        }
    }
    contentItem: Column {
        id: panel
        spacing: 9
        Text {
            text: dialog.searching ? dialog.trLabel("Cerca indirizzo") :
                  dialog.renaming ? dialog.trLabel("Rinomina PC") :
                  dialog.deleting ? dialog.trLabel("Dimenticare questa rete?") :
                  dialog.candidate ? dialog.trLabel("Conferma la posizione del PC") :
                  dialog.known ? dialog.trLabel("Posizione del PC") :
                  dialog.firstPlace ? dialog.trLabel("Questa è la rete di casa?") : dialog.trLabel("Dove si trova il PC?")
            color: dialog.tone("text"); font.pixelSize: 21; font.bold: true
        }
        Text {
            visible: !dialog.renaming && !dialog.searching
            width: parent.width; elide: Text.ElideRight; textFormat: Text.PlainText
            text: dialog.profileKey ? dialog.trLabel("Profilo Wi-Fi  ·  ") + dialog.profileName : dialog.trLabel("Modalità manuale")
            color: dialog.tone("accent"); font.pixelSize: 14; font.bold: true
        }
        Column {
            width: panel.width
            visible: dialog.searching
            spacing: 9
            Text {
                width: parent.width; wrapMode: Text.Wrap
                text: dialog.trLabel("Con «Cerca» o Invio mandi il testo a Photon (Komoot). Per un indirizzo privato puoi usare la mappa.")
                color: dialog.tone("muted"); font.pixelSize: 14; lineHeight: 1.15
            }
            Row {
                width: parent.width; spacing: 8
                Field {
                    id: query
                    objectName: "addressQuery"
                    width: parent.width - searchButton.width - parent.spacing
                    placeholderText: dialog.trLabel("Via e civico, comune o località")
                    Accessible.name: dialog.trLabel("Cerca un indirizzo o una località")
                    maximumLength: 160
                    readOnly: dialog.busy
                    onTextChanged: { dialog.results = []; dialog.error = "" }
                    onAccepted: if (searchButton.enabled) dialog.submitSearch()
                }
                Option {
                    id: searchButton
                    objectName: "submitSearch"
                    width: 90; primary: true
                    text: dialog.busy ? dialog.trLabel("Attendi…") : dialog.trLabel("Cerca")
                    enabled: !dialog.busy && query.text.trim().length >= 3
                    onClicked: dialog.submitSearch()
                }
            }
            ListView {
                id: matches
                objectName: "addressResults"
                visible: count > 0
                width: parent.width
                height: Math.min(174, count * 58)
                clip: true
                model: dialog.results
                boundsBehavior: Flickable.StopAtBounds
                Basic.ScrollBar.vertical: Basic.ScrollBar {}
                delegate: Basic.Button {
                    id: hit
                    required property var modelData
                    width: matches.width; height: 58
                    hoverEnabled: true
                    Accessible.name: modelData.label
                    contentItem: Text {
                        text: hit.modelData.label
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap; maximumLineCount: 2; elide: Text.ElideRight
                        leftPadding: 8; rightPadding: 12
                        verticalAlignment: Text.AlignVCenter
                        font.pixelSize: 14; color: dialog.tone("text")
                    }
                    background: Rectangle {
                        radius: 7; color: hit.hovered || hit.visualFocus ? dialog.tone("hover") : dialog.tone("button")
                        border.color: dialog.tone("panel")
                    }
                    onClicked: dialog.preview(modelData)
                }
            }
            Row {
                spacing: 5
                Text { text: "Photon ·"; font.pixelSize: 12; color: dialog.tone("muted") }
                Attribution { objectName: "searchAttribution"; theme: dialog.theme }
            }
        }
        Text {
            visible: !dialog.searching
            width: parent.width; wrapMode: Text.Wrap
            text: dialog.renaming ? dialog.trLabel("Il nome vale per tutti i profili di Nivalis di questo utente. Lascia il campo vuoto per usare il nome del sistema.") :
                  dialog.deleting ? dialog.trLabel("Il luogo salvato per questa rete sarà eliminato e il punto verrà tolto dalla mappa.") :
                  dialog.candidate ? dialog.trLabel("Per un hotspot usa «Solo per ora». Potrai condividere il punto separatamente.") :
                  dialog.known ? dialog.trLabel("Il punto è salvato sul PC per questo profilo Wi-Fi.") :
                  dialog.profileKey ? dialog.trLabel("Cerca una località o scegli un punto sulla mappa. Puoi associarlo a questa rete Wi-Fi.") :
                  dialog.trLabel("Nessun profilo Wi-Fi riconosciuto. Puoi scegliere un punto per questa sessione.")
            color: dialog.tone("muted"); font.pixelSize: 14; lineHeight: 1.15
        }
        Text {
            visible: !dialog.deleting && !!dialog.candidate
            text: dialog.candidate ? dialog.candidate.latitude.toFixed(5) + "   ·   " +
                                     dialog.candidate.longitude.toFixed(5) : ""
            color: dialog.tone("muted"); font.pixelSize: 13
        }
        Field {
            id: placeName
            objectName: "placeName"
            visible: !dialog.deleting && !!dialog.candidate
            placeholderText: dialog.trLabel("Nome del luogo, ad esempio Vacanze")
            Accessible.name: dialog.trLabel("Nome del luogo")
            maximumLength: 36
        }
        Field {
            id: street
            objectName: "placeAddress"
            visible: placeName.visible && dialog.profileKey.length > 0
            placeholderText: dialog.trLabel("Nota locale facoltativa")
            Accessible.name: dialog.trLabel("Nota locale facoltativa")
            maximumLength: 160
        }
        Text {
            visible: street.visible
            text: dialog.trLabel("Se associ la rete, il luogo sarà salvato in chiaro sul PC.")
            color: dialog.tone("muted"); font.pixelSize: 13
        }
        Row {
            visible: dialog.overview
            width: panel.width
            spacing: 10
            Text {
                width: parent.width - renameButton.width - parent.spacing
                anchors.verticalCenter: parent.verticalCenter
                text: dialog.store.deviceName || dialog.store.automaticName
                textFormat: Text.PlainText
                elide: Text.ElideRight
                font.pixelSize: 15; font.bold: true; color: dialog.tone("text")
            }
            Option {
                id: renameButton
                objectName: "renameDevice"
                width: 132
                text: dialog.trLabel("Rinomina PC")
                onClicked: {
                    dialog.error = ""
                    dialog.renaming = true
                    deviceNameField.text = dialog.store.deviceName
                    deviceNameField.forceActiveFocus()
                    deviceNameField.selectAll()
                }
            }
        }
        Field {
            id: deviceNameField
            objectName: "deviceNameField"
            visible: dialog.renaming
            placeholderText: dialog.store.automaticName
            Accessible.name: dialog.trLabel("Nome del PC")
            maximumLength: 32
            onAccepted: dialog.saveName()
        }
        Option {
            objectName: "saveDevice"
            visible: dialog.renaming
            primary: true
            text: deviceNameField.text.trim().length ? dialog.trLabel("Salva nome") : dialog.trLabel("Usa nome del sistema")
            onClicked: dialog.saveName()
        }
        Row {
            visible: dialog.overview
            width: panel.width; spacing: 8
            Option {
                objectName: "startSearch"
                width: (panel.width - 8) / 2
                primary: true
                text: dialog.trLabel("Cerca indirizzo")
                enabled: !!dialog.placeSearch
                onClicked: {
                    dialog.error = ""
                    dialog.searching = true
                    query.forceActiveFocus()
                }
            }
            Option {
                objectName: "pickPoint"
                width: (panel.width - 8) / 2
                text: dialog.trLabel("Scegli sulla mappa")
                onClicked: { dialog.close(); dialog.pick(null) }
            }
        }
        Option {
            objectName: "editPlace"
            visible: dialog.overview && dialog.known
            text: dialog.trLabel("Modifica nome o nota del luogo")
            onClicked: dialog.showPoint(QtPositioning.coordinate(dialog.saved.latitude, dialog.saved.longitude))
        }
        Option {
            objectName: "savePoint"
            visible: !dialog.deleting && !!dialog.candidate && dialog.profileKey.length > 0
            enabled: placeName.text.trim().length > 0
            text: dialog.known ? dialog.trLabel("Aggiorna il luogo per questa rete") : dialog.trLabel("Associa a questa rete")
            onClicked: dialog.choose(true)
        }
        Option {
            objectName: "useOnce"
            visible: !dialog.deleting && !!dialog.candidate
            primary: true
            text: dialog.trLabel("Solo per ora")
            onClicked: dialog.choose(false)
        }
        Option {
            objectName: "clearPosition"
            visible: dialog.overview && dialog.hasPoint
            text: dialog.trLabel("Togli il punto per ora")
            onClicked: { dialog.close(); dialog.clearPoint() }
        }
        Option {
            objectName: "forgetNetwork"
            visible: !dialog.searching && !dialog.renaming && !dialog.candidate && dialog.known
            text: dialog.deleting ? dialog.trLabel("Conferma eliminazione") : dialog.trLabel("Dimentica questa rete")
            danger: true
            onClicked: {
                if (!dialog.deleting) { dialog.deleting = true; return }
                if (dialog.editingKey !== dialog.profileKey || !dialog.store.forgetPlace(dialog.editingKey)) {
                    dialog.error = "Impossibile eliminare il luogo."
                    return
                }
                dialog.close()
                dialog.clearPoint()
            }
        }
        Text { visible: text.length > 0; text: dialog.trLabel(dialog.error); font.pixelSize: 14; color: dialog.tone("error") }
        Option {
            objectName: "closePosition"
            text: dialog.searching ? dialog.trLabel("Indietro") : dialog.overview ? dialog.trLabel("Chiudi") : dialog.trLabel("Annulla")
            onClicked: dialog.searching ? dialog.stopSearch() : dialog.close()
        }
    }
}
