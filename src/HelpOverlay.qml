pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls

// Grouped, scrolling shortcut help inspired by omacom/folio's HelpOverlay.
Rectangle {
    id: root
    required property color accent
    signal dismissed()
    color: "#cc000000"
    focus: true
    Component.onCompleted: forceActiveFocus()

    // Consume pointer events even outside the panel: the editor stays inert.
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.AllButtons
        onClicked: mouse => { if (mouse.button === Qt.LeftButton) root.dismissed() }
        onWheel: wheel => wheel.accepted = true
    }

    function scrollTo(y) {
        view.cancelFlick()
        view.contentY = Math.max(0, Math.min(y, view.contentHeight - view.height))
    }
    Keys.onPressed: event => {
        switch (event.key) {
        case Qt.Key_Tab:
        case Qt.Key_Backtab: break // Keep keyboard focus inside this modal.
        case Qt.Key_Up: root.scrollTo(view.contentY - 40); break
        case Qt.Key_Down: root.scrollTo(view.contentY + 40); break
        case Qt.Key_PageUp: root.scrollTo(view.contentY - view.height); break
        case Qt.Key_PageDown: root.scrollTo(view.contentY + view.height); break
        case Qt.Key_Home: root.scrollTo(0); break
        case Qt.Key_End: root.scrollTo(view.contentHeight); break
        default: return
        }
        event.accepted = true
    }

    DialogPanel {
        id: panel
        objectName: "hotkeyPanel"
        anchors.centerIn: parent
        width: Math.min(parent.width - 24, 900)
        height: Math.min(parent.height - 24, title.height + grid.implicitHeight + 54)
        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.AllButtons
            onWheel: wheel => wheel.accepted = true
        }
        Label {
            id: title
            anchors { top: parent.top; left: parent.left; right: parent.right; margins: 16 }
            text: qsTr("Keyboard shortcuts")
            color: "white"
            font.pixelSize: 16
            font.weight: Font.DemiBold
        }
        Flickable {
            id: view
            objectName: "hotkeyScroll"
            anchors { top: title.bottom; left: parent.left; right: parent.right; bottom: parent.bottom; margins: 16 }
            clip: true
            contentWidth: width
            contentHeight: grid.implicitHeight
            boundsBehavior: Flickable.StopAtBounds
            flickableDirection: Flickable.VerticalFlick
            WheelHandler {
                target: null
                acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
                onWheel: event => {
                    const delta = event.pixelDelta.y || event.angleDelta.y / 120 * 48
                    if (delta !== 0)
                        root.scrollTo(view.contentY - delta)
                    event.accepted = true
                }
            }
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
            Grid {
                id: grid
                objectName: "hotkeyGroups"
                anchors.left: parent.left
                width: view.width - 18
                columns: width >= 740 ? 2 : 1
                columnSpacing: 18
                rowSpacing: 15
                Repeater {
                    model: [
                        { title: qsTr("Playback"), rows: [
                            { keys: "Space", action: qsTr("Play / pause") },
                            { keys: "0–9", action: qsTr("Jump to 0%–90% of the edit") },
                            { keys: "← / →", action: qsTr("Move playhead 1s") },
                            { keys: "Shift ← / →", action: qsTr("Move playhead 5s") },
                            { keys: "Alt ← / →", action: qsTr("One frame; hold to move 0.2s") },
                            { keys: "[ / ]", action: qsTr("Previous / next clip edge") }
                        ] },
                        { title: qsTr("Editing"), rows: [
                            { keys: "S", action: qsTr("Split the clip at the playhead") },
                            { keys: "X", action: qsTr("Cut the clip or selection") },
                            { keys: "D", action: qsTr("Remove the clip") },
                            { keys: "V / Shift V", action: qsTr("Paste after / before") },
                            { keys: "Ctrl / Shift click", action: qsTr("Select clips (Esc clears)") },
                            { keys: "Alt [ / ]", action: qsTr("Move the clip earlier / later") },
                            { keys: "Ctrl Space", action: qsTr("Clip start to playhead") },
                            { keys: "Ctrl Shift Space", action: qsTr("Clip end to playhead") },
                            { keys: "Ctrl Z", action: qsTr("Undo (Ctrl Shift Z redo)") }
                        ] },
                        { title: qsTr("Timeline"), rows: [
                            { keys: "Z", action: qsTr("Zoom to the clip") },
                            { keys: "C", action: qsTr("Compact timeline") },
                            { keys: "Home / End", action: qsTr("Restore all while trimming in compact view") }
                        ] },
                        { title: qsTr("Files and projects"), rows: [
                            { keys: "F", action: qsTr("Save the playhead frame as a PNG") },
                            { keys: "Ctrl O", action: qsTr("Open a video") },
                            { keys: "Ctrl Shift O", action: qsTr("Add a video after this clip") },
                            { keys: "Ctrl S", action: qsTr("Export") },
                            { keys: "Ctrl Alt O", action: qsTr("Open Project…") },
                            { keys: "Ctrl Shift S", action: qsTr("Save Project") },
                            { keys: "Ctrl Alt Shift S", action: qsTr("Save Project As…") },
                            { keys: "Q", action: qsTr("Quit") },
                            { keys: "?", action: qsTr("Show these shortcuts") }
                        ] }
                    ]
                    delegate: Column {
                        id: section
                        required property var modelData
                        width: (grid.width - (grid.columns - 1) * grid.columnSpacing) / grid.columns
                        spacing: 6
                        Label {
                            text: section.modelData.title
                            font.weight: Font.DemiBold
                            color: root.accent
                        }
                        Repeater {
                            model: section.modelData.rows
                            delegate: Row {
                                id: entry
                                required property var modelData
                                width: section.width
                                spacing: 8
                                Flow {
                                    id: caps
                                    width: Math.min(154, parent.width * 0.40)
                                    spacing: 3
                                    // Chords always read in key order, including in RTL layouts.
                                    LayoutMirroring.enabled: false
                                    LayoutMirroring.childrenInherit: true
                                    Repeater {
                                        model: entry.modelData.keys.split(" ")
                                        delegate: Rectangle {
                                            required property string modelData
                                            implicitWidth: cap.implicitWidth + (modelData === "/" ? 2 : 8)
                                            implicitHeight: cap.implicitHeight + 4
                                            color: modelData === "/" ? "transparent" : "#303034"
                                            radius: 3
                                            Label {
                                                id: cap
                                                anchors.centerIn: parent
                                                text: parent.modelData
                                                color: "#eeeeef"
                                                font.pixelSize: 12
                                            }
                                        }
                                    }
                                }
                                Label {
                                    width: parent.width - caps.width - parent.spacing
                                    wrapMode: Text.Wrap
                                    text: entry.modelData.action
                                    color: "#d6d6da"
                                    font.pixelSize: 13
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
