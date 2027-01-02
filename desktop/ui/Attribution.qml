// SPDX-License-Identifier: GPL-3.0-only
import QtQuick
import "Themes.js" as Themes

Text {
    id: link
    required property string theme
    text: "© OpenStreetMap contributors"
    textFormat: Text.PlainText
    font.pixelSize: 12
    font.underline: true
    color: Themes.value(theme, mouse.pressed || feedback.running ? "linkPressed" :
                        mouse.containsMouse || activeFocus ? "linkHover" : "link")
    activeFocusOnTab: true
    Accessible.role: Accessible.Link
    Accessible.name: text
    Accessible.onPressAction: follow()
    Keys.onReturnPressed: follow()
    Keys.onEnterPressed: follow()
    Keys.onSpacePressed: follow()
    function follow() {
        feedback.restart()
        Qt.openUrlExternally("https://www.openstreetmap.org/copyright")
    }
    Timer { id: feedback; interval: 300 }
    Rectangle {
        anchors.fill: parent; anchors.margins: -3
        radius: 3
        color: "transparent"
        border.color: link.color
        visible: link.activeFocus
    }
    MouseArea {
        id: mouse
        anchors.fill: parent
        anchors.margins: -3
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: link.follow()
    }
}
