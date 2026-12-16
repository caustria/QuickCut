import QtQuick
import QtQuick.Controls

// A question over the dimmed window, answered from the keyboard or the mouse.
// Focus starts on initialFocus; the arrows and Tab move it between the
// buttons, wrapping around; Return, Enter or Space presses the focused one;
// a button's underlined letter, with or without Alt, presses that one; a
// click outside dismisses it, as does Escape, which the owner handles. The
// owner shows it, and hides it on chosen or dismissed.
FocusScope {
    id: dialog
    anchors.fill: parent
    Rectangle { anchors.fill: parent; color: "#cc000000" }
    // Right-to-left languages read the buttons, and the arrows, the other way.
    LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
    LayoutMirroring.childrenInherit: true
    readonly property int forward: LayoutMirroring.enabled ? -1 : 1

    property bool shown: false
    visible: shown
    property string title: ""
    property string message: ""
    // Each {text, mnemonic, primary}.
    property var buttons: []
    property int initialFocus: 0
    signal chosen(int index)
    signal dismissed()

    // Wraps around: index runs from -1 to the button count.
    function focusButton(index) {
        var count = buttonRepeater.count
        if (count > 0)
            buttonRepeater.itemAt((index + count) % count).forceActiveFocus()
    }
    onVisibleChanged: if (visible) focusButton(initialFocus)
    // A busy-state change can rebuild the buttons while the dialog is open.
    onButtonsChanged: if (shown) Qt.callLater(function() {
        if (!shown)
            return;
        for (var i = 0; i < buttonRepeater.count; ++i)
            if (buttonRepeater.itemAt(i).activeFocus)
                return;
        focusButton(initialFocus)
    })

    // Mnemonics belong to the focused dialog, not to application-wide
    // shortcuts on delegates that may still be pending deletion.
    Keys.onPressed: (event) => {
        if (!shown || event.isAutoRepeat || (event.modifiers & ~Qt.AltModifier))
            return;
        for (var i = 0; i < buttons.length; ++i) {
            var mnemonic = buttons[i].mnemonic;
            if (mnemonic && event.key === mnemonic.toUpperCase().charCodeAt(0)) {
                event.accepted = true;
                chosen(i);
                return;
            }
        }
    }

    MouseArea {
        anchors.fill: parent
        onClicked: dialog.dismissed()
    }

    DialogPanel {
        anchors.centerIn: parent
        width: column.width + 64
        height: column.height + 48

        // Clicks on the panel stay on it.
        MouseArea { anchors.fill: parent }

        Column {
            id: column
            anchors.centerIn: parent
            spacing: 8

            Label {
                text: dialog.title
                color: "white"
                font.pixelSize: 16
                font.weight: Font.DemiBold
            }
            Label {
                width: Math.min(implicitWidth, dialog.width - 160)
                text: dialog.message
                color: "#d6d6da"
                font.pixelSize: 13
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                bottomPadding: 12
            }
            Row {
                anchors.right: parent.right
                spacing: 10
                Repeater {
                    id: buttonRepeater
                    model: dialog.buttons
                    DialogButton {
                        required property var modelData
                        required property int index
                        text: modelData.text
                        mnemonic: modelData.mnemonic || ""
                        primary: modelData.primary === true
                        onClicked: dialog.chosen(index)
                        Keys.onLeftPressed: dialog.focusButton(index - dialog.forward)
                        Keys.onRightPressed: dialog.focusButton(index + dialog.forward)
                        Keys.onBacktabPressed: dialog.focusButton(index - 1)
                        Keys.onTabPressed: dialog.focusButton(index + 1)
                    }
                }
            }
        }
    }
}
