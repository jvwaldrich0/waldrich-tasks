// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// One property of a task: a click changes it, the x takes it out.
Rectangle {
    id: chip
    property string glyph
    property string text
    property color tint: Theme.dim
    property bool set: false
    property bool removable: false
    signal clicked
    signal removed
    implicitWidth: row.width + (removable ? 18 + Theme.px(20) : 22)
    implicitHeight: Theme.px(28)
    radius: height / 2
    color: area.containsMouse ? Theme.hover : set ? Qt.alpha(tint, 0.14) : Theme.action
    Behavior on color { ColorAnimation { duration: Theme.quick } }
    scale: area.pressed ? 0.96 : 1
    Behavior on scale { NumberAnimation { duration: Theme.quick; easing.type: Easing.OutCubic } }
    border.width: activeFocus ? 2 : 0
    border.color: Theme.accent
    activeFocusOnTab: true
    Accessible.role: Accessible.Button
    Accessible.name: text
    Accessible.onPressAction: clicked()
    Keys.onSpacePressed: clicked()
    Keys.onReturnPressed: clicked()
    Row {
        id: row
        x: 11
        anchors.verticalCenter: parent.verticalCenter
        spacing: 6
        Glyph { visible: chip.glyph !== ""; anchors.verticalCenter: parent.verticalCenter; name: chip.glyph; size: Theme.px(15); color: chip.set ? chip.tint : Theme.dim }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            width: Math.min(implicitWidth, Theme.px(200))
            elide: Text.ElideRight
            text: chip.text
            textFormat: Text.PlainText
            color: chip.set ? Theme.text : Theme.dim
            font.pixelSize: Theme.px(12)
        }
    }
    MouseArea { id: area; anchors.fill: parent; hoverEnabled: true; onClicked: chip.clicked() }
    GlyphButton {
        visible: chip.removable
        anchors { right: parent.right; rightMargin: 4; verticalCenter: parent.verticalCenter }
        width: Theme.px(20)
        height: Theme.px(20)
        size: Theme.px(13)
        glyph: "close"
        label: qsTr("Remove")
        activeFocusOnTab: false
        onClicked: chip.removed()
    }
}
