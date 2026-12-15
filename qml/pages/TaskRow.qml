/*!
    \qmltype TaskRow
    \brief One task in a list: its list colour, done toggle, title and due line.

    Press and hold offers Edit, Complete repeating task, and Delete, the last
    two behind a remorse timer. \c subtreeSize is called only when Delete is
    chosen, so a long list does not count descendants for every row. The row
    carries no backend reference.

    A \l done row is struck through. A \l cancelled one is struck through and
    muted, and drops the toggle from both the row and the menu. A \l recurring
    row carries a small repeat mark beside its due line, and a \l hasReminder
    row an alarm mark after it. Completing one occurrence of a series flashes
    the switch, since the row stays open at the next occurrence. A \l
    parentSummary names the task a subtask sits under, for the flat search and
    smart-list results.

    \qml
    TaskRow {
        summary: "Buy milk"
        dueDate: "2026-11-08"
        dueTime: "09:30"
        recurring: true
        hasReminder: true
        done: false
        showListColor: true
        listColor: "#e08a1e"
        childCount: 2
        childDoneCount: 1
        subtreeSize: function() { return 1 }
        onToggled: Askare.toggleDone(href)
        onClicked: app.pushTask(href)
        onCompleteSeriesRequested: Askare.completeSeries(href)
    }
    \endqml
*/
import QtQuick 2.0
import Sailfish.Silica 1.0

ListItem {
    id: root

    property string summary
    property string dueDate
    property string dueTime
    property string parentSummary
    property bool recurring: false
    property bool seriesOpen: false
    property bool hasReminder: false
    property bool done: false
    // A completed occurrence moves the series on, so the switch cannot stay
    // checked. It flashes instead, then settles on the next occurrence.
    property bool completionFlash: false
    property bool cancelled: false
    property bool showListColor: false
    property string listColor
    property int childCount: 0
    property int childDoneCount: 0
    // Read when Delete is chosen. Defaults to this task alone.
    property var subtreeSize: function() {
        return 1;
    }

    signal toggled()
    signal editRequested()
    signal completeSeriesRequested()
    signal deleteConfirmed()

    function dueLine() {
        if (root.dueDate === "")
            return "";

        if (root.dueTime === "")
            return root.dueDate;

        return root.dueDate + " " + root.dueTime;
    }

    // A subtask in a flat result names the task it belongs to, so it does not
    // read as a top-level row.
    function contextLine() {
        var due = root.dueLine();
        if (root.parentSummary === "")
            return due;

        var parent = qsTr("under %1").arg(root.parentSummary);
        return due === "" ? parent : due + " · " + parent;
    }

    function confirmDelete() {
        var total = root.subtreeSize();
        var label = total > 1 ? qsTr("Deleting %n tasks", "", total) : qsTr("Deleting");
        root.remorseAction(label, function() {
            root.deleteConfirmed();
        });
    }

    function confirmCompleteSeries() {
        root.remorseAction(qsTr("Completing repeating task"), function() {
            root.completeSeriesRequested();
        });
    }

    function toggle() {
        if (!root.done && root.recurring) {
            root.completionFlash = true;
            completionFlashTimer.restart();
        }
        root.toggled();
    }

    contentHeight: Math.max(Theme.itemSizeMedium, rowColumn.height + 2 * Theme.paddingMedium)

    Timer {
        id: completionFlashTimer

        interval: 900
        onTriggered: root.completionFlash = false
    }

    Rectangle {
        id: listColorMark

        width: Math.round(6 * Theme.pixelRatio)
        height: parent.height - 2 * Theme.paddingMedium
        radius: width / 2
        // Every row in a mixed view keeps the bar so the rows stay aligned,
        // even where the list was left without a colour.
        visible: root.showListColor
        color: root.listColor !== "" ? root.listColor : Theme.secondaryColor

        anchors {
            left: parent.left
            verticalCenter: parent.verticalCenter
        }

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
            leftMargin: listColorMark.visible ? listColorMark.width + Theme.paddingSmall : 0
            verticalCenter: parent.verticalCenter
        }

    }

    Column {
        id: rowColumn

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
            // The title holds to one line: a summary carrying a line break
            // would otherwise spill over the lines below it.
            maximumLineCount: 1
            truncationMode: TruncationMode.Fade
            color: root.highlighted ? Theme.highlightColor : (root.cancelled ? Theme.secondaryColor : Theme.primaryColor)
            font.strikeout: root.done || root.cancelled
            text: root.summary
        }

        Row {
            id: dueRow

            readonly property real markWidth: (recurrenceSlot.visible ? recurrenceSlot.width + spacing : 0) + (reminderSlot.visible ? reminderSlot.width + spacing : 0)

            width: parent.width
            visible: root.contextLine() !== "" || root.recurring || root.hasReminder
            spacing: Theme.paddingSmall

            Label {
                id: dueLabel

                width: Math.min(implicitWidth, parent.width - dueRow.markWidth)
                visible: root.contextLine() !== ""
                maximumLineCount: 1
                truncationMode: TruncationMode.Fade
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeExtraSmall
                text: root.contextLine()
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

        Label {
            width: parent.width
            visible: root.childCount > 0
            truncationMode: TruncationMode.Fade
            color: Theme.secondaryColor
            font.pixelSize: Theme.fontSizeExtraSmall
            text: qsTr("Subtasks %1/%2").arg(root.childDoneCount).arg(root.childCount)
        }

    }

    menu: ContextMenu {
        MenuItem {
            text: qsTr("Edit")
            onClicked: root.editRequested()
        }

        MenuItem {
            visible: root.seriesOpen
            text: qsTr("Complete repeating task")
            onClicked: root.confirmCompleteSeries()
        }

        MenuItem {
            text: qsTr("Delete")
            onClicked: root.confirmDelete()
        }

    }

}
