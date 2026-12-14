/*!
    \qmltype SubtaskRow
    \brief A compact row for one subtask on its parent's detail page.

    Shows a done toggle, the title, and a due hint, and leaves navigation to
    the caller. Press and hold offers Edit, the done toggle, and Delete, the
    last behind a remorse timer counting \l subtreeCount tasks. It carries no
    backend reference, so it can be previewed on its own and reused wherever a
    task needs a one-line summary.

    A \l done row is struck through. A \l cancelled one is struck through and
    muted, and drops the toggle from both the row and the menu, since it is not
    work waiting to be finished. A \l recurring row carries a repeat mark beside
    its due hint, and a \l hasReminder row an alarm mark after it. Completing one
    occurrence of a series flashes the switch.

    \qml
    SubtaskRow {
        summary: "Buy milk"
        dueText: "20 Nov 09:30"
        recurring: true
        hasReminder: true
        done: false
        cancelled: false
        subtreeCount: Askare.subtreeSize(href)
        onToggled: Askare.toggleDone(href)
        onEditRequested: app.editTask(href)
        onDeleteConfirmed: Askare.deleteTask(href)
        onClicked: app.pushTask(href)
    }
    \endqml
*/
import QtQuick 2.0
import Sailfish.Silica 1.0

ListItem {
    id: root

    property string summary
    property string dueText
    property bool recurring: false
    property bool hasReminder: false
    property bool done: false
    // A completed occurrence moves the series on, so the switch flashes once
    // and then settles on the next occurrence.
    property bool completionFlash: false
    // A cancelled subtask reads as struck through and muted, and carries no
    // done toggle: it is not work waiting to be finished.
    property bool cancelled: false
    // How many tasks a delete would take with it, this one included.
    property int subtreeCount: 1

    signal toggled()
    signal editRequested()
    signal deleteConfirmed()

    function toggle() {
        if (!root.done && root.recurring) {
            root.completionFlash = true;
            completionFlashTimer.restart();
        }
        root.toggled();
    }

    contentHeight: Theme.itemSizeSmall

    Timer {
        id: completionFlashTimer

        interval: 900
        onTriggered: root.completionFlash = false
    }

    TextSwitch {
        id: doneSwitch

        width: root.cancelled ? 0 : Theme.itemSizeSmall
        visible: !root.cancelled
        checked: root.done || root.completionFlash
        automaticCheck: false
        onClicked: root.toggle()

        anchors {
            left: parent.left
            verticalCenter: parent.verticalCenter
        }

    }

    Column {
        anchors {
            left: doneSwitch.right
            // With no toggle to indent it, a cancelled row takes the page
            // margin instead of sitting against the edge.
            leftMargin: root.cancelled ? Theme.horizontalPageMargin : 0
            right: parent.right
            rightMargin: Theme.horizontalPageMargin
            verticalCenter: parent.verticalCenter
        }

        Label {
            width: parent.width
            // The row is a fixed height, so the title holds to one line: a
            // summary carrying a line break would otherwise spill over.
            maximumLineCount: 1
            truncationMode: TruncationMode.Fade
            color: root.highlighted ? Theme.highlightColor : (root.cancelled ? Theme.secondaryColor : Theme.primaryColor)
            font.pixelSize: Theme.fontSizeSmall
            font.strikeout: root.done || root.cancelled
            text: root.summary
        }

        Row {
            id: dueRow

            readonly property real markWidth: (recurrenceSlot.visible ? recurrenceSlot.width + spacing : 0) + (reminderSlot.visible ? reminderSlot.width + spacing : 0)

            width: parent.width
            visible: root.dueText !== "" || root.recurring || root.hasReminder
            spacing: Theme.paddingSmall

            Label {
                id: dueLabel

                width: Math.min(implicitWidth, parent.width - dueRow.markWidth)
                visible: root.dueText !== ""
                maximumLineCount: 1
                truncationMode: TruncationMode.Fade
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeExtraSmall
                text: root.dueText
            }

            Item {
                id: recurrenceSlot

                width: Theme.fontSizeExtraSmall
                height: Math.max(dueLabel.implicitHeight, Theme.fontSizeExtraSmall)
                visible: root.recurring

                Icon {
                    id: recurrenceMark

                    width: Theme.fontSizeExtraSmall
                    height: Theme.fontSizeExtraSmall
                    anchors.verticalCenter: parent.verticalCenter
                    source: Qt.resolvedUrl("../icons/icon-m-repeat.svg")
                    color: Theme.secondaryColor
                    sourceSize.width: Theme.fontSizeExtraSmall
                    sourceSize.height: Theme.fontSizeExtraSmall
                }

            }

            Item {
                id: reminderSlot

                width: Theme.fontSizeExtraSmall
                height: Math.max(dueLabel.implicitHeight, Theme.fontSizeExtraSmall)
                visible: root.hasReminder

                Icon {
                    id: reminderMark

                    width: Theme.fontSizeExtraSmall
                    height: Theme.fontSizeExtraSmall
                    anchors.verticalCenter: parent.verticalCenter
                    source: Qt.resolvedUrl("../icons/icon-m-reminder.svg")
                    color: Theme.secondaryColor
                    sourceSize.width: Theme.fontSizeExtraSmall
                    sourceSize.height: Theme.fontSizeExtraSmall
                }

            }

        }

    }

    menu: ContextMenu {
        MenuItem {
            text: qsTr("Edit")
            onClicked: root.editRequested()
        }

        MenuItem {
            text: qsTr("Delete")
            onClicked: {
                var label = root.subtreeCount > 1 ? qsTr("Deleting %n tasks", "", root.subtreeCount) : qsTr("Deleting");
                root.remorseAction(label, function() {
                    root.deleteConfirmed();
                });
            }
        }

    }

}
