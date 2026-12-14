/*!
    \qmltype StatusOptions
    \brief The iCalendar task states Askare can store, with their labels.

    A task's STATUS is held as its iCalendar token. This object is not visual:
    instantiate it wherever the list of states or a label for one is needed.

    \qml
    StatusOptions { id: states }
    // states.labelFor("IN-PROCESS") -> "In process"
    \endqml
*/
import QtQuick 2.0

QtObject {
    id: root

    // "" is a task with no STATUS at all, the state a new task starts in on
    // Nextcloud; it leads the list so clearing the state reads as the default.
    readonly property var values: ["", "NEEDS-ACTION", "IN-PROCESS", "COMPLETED", "CANCELLED"]

    function indexOf(status) {
        var index = root.values.indexOf(status);
        return index < 0 ? 0 : index;
    }

    function labelFor(status) {
        if (status === "NEEDS-ACTION")
            return qsTr("Needs action");

        if (status === "IN-PROCESS")
            return qsTr("In process");

        if (status === "COMPLETED")
            return qsTr("Completed");

        if (status === "CANCELLED")
            return qsTr("Cancelled");

        return qsTr("No status");
    }

    // A wireframe icon that stands for each state, so a row reads at a glance.
    function iconFor(status) {
        if (status === "IN-PROCESS")
            return Qt.resolvedUrl("../icons/icon-m-status-in-process.svg");

        if (status === "COMPLETED")
            return Qt.resolvedUrl("../icons/icon-m-status-completed.svg");

        if (status === "CANCELLED")
            return Qt.resolvedUrl("../icons/icon-m-status-cancelled.svg");

        if (status === "NEEDS-ACTION")
            return Qt.resolvedUrl("../icons/icon-m-status-needs-action.svg");

        return Qt.resolvedUrl("../icons/icon-m-status-none.svg");
    }

}
