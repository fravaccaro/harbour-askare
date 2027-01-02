import QtQuick 2.0
import Sailfish.Silica 1.0

Page {
    id: page

    readonly property var intervals: [0, 5, 15, 30, 60]
    readonly property var sortKeys: ["due", "start", "priority", "name"]
    readonly property var sortLabels: [qsTr("Due date"), qsTr("Start date"), qsTr("Priority"), qsTr("Name")]
    readonly property var sortIcons: [Qt.resolvedUrl("../icons/icon-m-due-date.svg"), Qt.resolvedUrl("../icons/icon-m-start-date.svg"), Qt.resolvedUrl("../icons/icon-m-priority-high.svg"), Qt.resolvedUrl("../icons/icon-m-name.svg")]
    readonly property var sortOrders: ["asc", "desc"]
    readonly property var sortOrderIcons: orderIconsFor(Askare.sortKey)
    readonly property var sortOrderLabels: orderLabelsFor(Askare.sortKey)
    readonly property var defaultListOptions: buildDefaultListOptions()
    readonly property var newTaskDues: ["", "today", "tomorrow"]
    readonly property var newTaskDueLabels: [qsTr("None"), qsTr("Today"), qsTr("Tomorrow")]
    // The time and the reminder say something about a due date, so without one
    // they are kept as they were chosen but cannot be changed.
    readonly property bool newTaskHasDue: Askare.newTaskDue !== ""

    function orderLabelsFor(key) {
        if (key === "priority")
            return [qsTr("Highest first"), qsTr("Lowest first")];

        if (key === "name")
            return [qsTr("A to Z"), qsTr("Z to A")];

        return [qsTr("Earliest first"), qsTr("Latest first")];
    }

    function orderIconsFor(key) {
        if (key === "priority")
            return [Qt.resolvedUrl("../icons/icon-m-sort-high-first.svg"), Qt.resolvedUrl("../icons/icon-m-sort-low-first.svg")];

        if (key === "name")
            return [Qt.resolvedUrl("../icons/icon-m-sort-az.svg"), Qt.resolvedUrl("../icons/icon-m-sort-za.svg")];

        return [Qt.resolvedUrl("../icons/icon-m-sort-asc.svg"), Qt.resolvedUrl("../icons/icon-m-sort-desc.svg")];
    }

    function intervalIndex(minutes) {
        var index = page.intervals.indexOf(minutes);
        return index < 0 ? 0 : index;
    }

    function sortIndex(key) {
        var index = page.sortKeys.indexOf(key);
        return index < 0 ? 0 : index;
    }

    function orderIndex(order) {
        var index = page.sortOrders.indexOf(order);
        return index < 0 ? 0 : index;
    }

    function intervalLabel(minutes) {
        return minutes === 0 ? qsTr("Off") : qsTr("Every %n minute(s)", "", minutes);
    }

    // The Default list combobox offers All, the four built-in views, the saved
    // searches, then the task lists of the server. The choices carry the value
    // Askare.defaultList keeps: "" for All, a view's own name, "smart:<id>", or
    // a calendar href.
    function viewOptions() {
        return [{
            "value": "",
            "text": qsTr("All")
        }, {
            "value": "important",
            "text": qsTr("Important")
        }, {
            "value": "current",
            "text": qsTr("Current")
        }, {
            "value": "today",
            "text": qsTr("Today")
        }, {
            "value": "completed",
            "text": qsTr("Completed")
        }];
    }

    function buildDefaultListOptions() {
        var out = page.viewOptions();
        for (var i = 0; i < SmartLists.count; ++i) out.push({
            "value": "smart:" + SmartLists.idAt(i),
            "text": SmartLists.nameAt(i)
        })
        for (var j = 0; j < Calendars.count; ++j) {
            var href = Calendars.hrefAt(j);
            out.push({
                "value": href,
                "text": Calendars.nameOfHref(href)
            });
        }
        return out;
    }

    function defaultListIndex(value) {
        var options = page.buildDefaultListOptions();
        for (var i = 0; i < options.length; ++i) {
            if (options[i].value === value)
                return i;

        }
        return -1;
    }

    // The lists are read before this page can be reached, so the stored value
    // resolves here; one naming something gone falls back to All.
    function applyDefaultIndex() {
        defaultListBox.currentIndex = Math.max(0, page.defaultListIndex(Askare.defaultList));
        defaultListBox.ready = true;
    }

    // "Current list" stands first in the menu, ahead of the task lists, and is
    // what a list the device does not know falls back to.
    function newTaskListIndex() {
        if (Calendars.nameOfHref(Askare.newTaskList) === "")
            return 0;

        return Calendars.indexOfHref(Askare.newTaskList) + 1;
    }

    // Left unready until the lists have been read, so that a stored list is not
    // taken for one that is gone.
    function applyNewTaskListIndex() {
        if (Calendars.count === 0)
            return ;

        newTaskListBox.currentIndex = page.newTaskListIndex();
        newTaskListBox.ready = true;
    }

    // Every sync reads the lists afresh and rebuilds the menu, and a list added
    // or gone leaves the index standing at another one. The box looks its items
    // up again a moment after they change, so the stored list is shown once
    // that is over, and nothing in between is taken for the user's choice.
    function resettleNewTaskList() {
        newTaskListBox.ready = false;
        newTaskListSettled.restart();
    }

    function pickNewTaskTime() {
        var parts = Askare.newTaskTime.split(":");
        var dialog = pageStack.push("Sailfish.Silica.TimePickerDialog", {
            "hour": Number(parts[0]),
            "minute": Number(parts[1])
        });
        dialog.accepted.connect(function() {
            Askare.newTaskTime = Qt.formatTime(new Date(2000, 0, 1, dialog.hour, dialog.minute), "HH:mm");
        });
    }

    // Nothing is lost by leaving an account with nothing waiting, so that way
    // out keeps the remorse it always had. Where something is waiting - a
    // change, a delete, or a task whose two versions are still to be chosen
    // between - the warning is a page of its own, with the answers in it.
    function signOut() {
        if (Askare.owedCount > 0 || Askare.conflictCount > 0) {
            pageStack.push(Qt.resolvedUrl("SignOutPage.qml"));
            return ;
        }
        remorse.execute(qsTr("Signing out"), Askare.logout);
    }

    allowedOrientations: Orientation.All

    ReminderOptions {
        id: reminderOptions
    }

    Timer {
        id: newTaskListSettled

        interval: 50
        onTriggered: page.applyNewTaskListIndex()
    }

    Connections {
        target: Calendars
        onCountChanged: page.resettleNewTaskList()
    }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column

            width: page.width

            PageHeader {
                title: qsTr("Settings")
            }

            SectionHeader {
                text: qsTr("Lists")
            }

            ComboBox {
                id: defaultListBox

                property bool ready: false

                width: parent.width
                label: qsTr("Default list")
                description: qsTr("The list shown when Askare opens.")
                Component.onCompleted: page.applyDefaultIndex()
                onCurrentIndexChanged: {
                    if (ready && currentIndex >= 0 && currentIndex < page.defaultListOptions.length)
                        Askare.defaultList = page.defaultListOptions[currentIndex].value;

                }

                menu: ContextMenu {
                    Repeater {
                        model: page.defaultListOptions

                        MenuItem {
                            text: modelData.text
                        }

                    }

                }

            }

            TextSwitch {
                width: parent.width
                text: qsTr("Show completed tasks")
                description: qsTr("Completed tasks will appear under the Completed section.")
                checked: Askare.showCompletedTasks
                onCheckedChanged: Askare.showCompletedTasks = checked
            }

            TextSwitch {
                width: parent.width
                text: qsTr("Show cancelled tasks")
                description: qsTr("Cancelled tasks will appear under the Cancelled section.")
                checked: Askare.showCancelledTasks
                onCheckedChanged: Askare.showCancelledTasks = checked
            }

            SectionHeader {
                text: qsTr("New tasks")
            }

            ComboBox {
                id: newTaskListBox

                property bool ready: false

                width: parent.width
                label: qsTr("List")
                description: qsTr("\"Current list\" uses the list on show, or the first list in the list 'All' and other views.")
                Component.onCompleted: page.applyNewTaskListIndex()
                onCurrentIndexChanged: {
                    if (ready && currentIndex >= 0)
                        Askare.newTaskList = currentIndex === 0 ? "" : Calendars.hrefAt(currentIndex - 1);

                }

                menu: ContextMenu {
                    MenuItem {
                        text: qsTr("Current list")
                    }

                    Repeater {
                        model: Calendars

                        MenuItem {
                            text: displayName
                        }

                    }

                }

            }

            ComboBox {
                property bool ready: false

                width: parent.width
                label: qsTr("Due")
                description: qsTr("If today's time has already passed, the next full hour is used.")
                Component.onCompleted: {
                    currentIndex = page.newTaskDues.indexOf(Askare.newTaskDue);
                    ready = true;
                }
                onCurrentIndexChanged: {
                    if (ready && currentIndex >= 0)
                        Askare.newTaskDue = page.newTaskDues[currentIndex];

                }

                menu: ContextMenu {
                    Repeater {
                        model: page.newTaskDueLabels

                        MenuItem {
                            text: modelData
                        }

                    }

                }

            }

            ValueButton {
                width: parent.width
                enabled: page.newTaskHasDue
                label: qsTr("Time")
                value: Askare.newTaskTime
                onClicked: page.pickNewTaskTime()
            }

            ComboBox {
                property bool ready: false

                width: parent.width
                enabled: page.newTaskHasDue
                label: qsTr("Reminder")
                Component.onCompleted: {
                    currentIndex = reminderOptions.indexOf(Askare.newTaskReminder);
                    ready = true;
                }
                onCurrentIndexChanged: {
                    if (ready && currentIndex >= 0)
                        Askare.newTaskReminder = reminderOptions.values[currentIndex];

                }

                menu: ContextMenu {
                    Repeater {
                        model: reminderOptions.values

                        MenuItem {
                            text: reminderOptions.labelFor(modelData)
                        }

                    }

                }

            }

            SectionHeader {
                text: qsTr("Sorting")
            }

            IconComboBox {
                // Guards the stored value against the index changes that happen
                // while the menu is still being built.
                property bool ready: false

                width: parent.width
                label: qsTr("Sort tasks by")
                description: qsTr("Default order for task lists. Smart lists can save their own.")
                icon.color: Theme.primaryColor
                Component.onCompleted: {
                    currentIndex = page.sortIndex(Askare.sortKey);
                    ready = true;
                }
                onCurrentIndexChanged: {
                    if (ready && currentIndex >= 0)
                        Askare.sortKey = page.sortKeys[currentIndex];

                }

                menu: ContextMenu {
                    Repeater {
                        model: page.sortLabels

                        IconMenuItem {
                            text: modelData
                            icon.source: page.sortIcons[index]
                            icon.color: Theme.primaryColor
                        }

                    }

                }

            }

            IconComboBox {
                property bool ready: false

                width: parent.width
                label: qsTr("Order")
                icon.color: Theme.primaryColor
                Component.onCompleted: {
                    currentIndex = page.orderIndex(Askare.sortOrder);
                    ready = true;
                }
                onCurrentIndexChanged: {
                    if (ready && currentIndex >= 0)
                        Askare.sortOrder = page.sortOrders[currentIndex];

                }

                menu: ContextMenu {
                    IconMenuItem {
                        text: page.sortOrderLabels[0]
                        icon.source: page.sortOrderIcons[0]
                        icon.color: Theme.primaryColor
                    }

                    IconMenuItem {
                        text: page.sortOrderLabels[1]
                        icon.source: page.sortOrderIcons[1]
                        icon.color: Theme.primaryColor
                    }

                }

            }

            SectionHeader {
                text: qsTr("Synchronisation")
            }

            TextSwitch {
                width: parent.width
                text: qsTr("Refresh when the app starts")
                checked: Askare.syncOnStart
                onCheckedChanged: Askare.syncOnStart = checked
            }

            TextSwitch {
                width: parent.width
                text: qsTr("Refresh after saving a task")
                description: qsTr("Fetches server changes once the task has been uploaded.")
                checked: Askare.syncAfterPush
                onCheckedChanged: Askare.syncAfterPush = checked
            }

            ComboBox {
                // Guards the stored value against the index changes that happen
                // while the menu is still being built.
                property bool ready: false

                width: parent.width
                label: qsTr("Automatic refresh")
                description: qsTr("Only while Askare is running.")
                Component.onCompleted: {
                    currentIndex = page.intervalIndex(Askare.syncInterval);
                    ready = true;
                }
                onCurrentIndexChanged: {
                    if (ready && currentIndex >= 0)
                        Askare.syncInterval = page.intervals[currentIndex];

                }

                menu: ContextMenu {
                    Repeater {
                        model: page.intervals

                        MenuItem {
                            text: page.intervalLabel(modelData)
                        }

                    }

                }

            }

            SectionHeader {
                text: qsTr("Connection")
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                wrapMode: Text.WordWrap
                color: Theme.secondaryColor
                text: Askare.serverUrl
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                visible: Askare.username !== ""
                truncationMode: TruncationMode.Fade
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeSmall
                text: qsTr("Signed in as %1").arg(Askare.username)
            }

            TextSwitch {
                width: parent.width
                text: qsTr("Ignore certificate errors")
                description: qsTr("Only for a server with a self-signed certificate on your own network.")
                checked: Askare.ignoreSslErrors
                onCheckedChanged: Askare.ignoreSslErrors = checked
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Sign out")
                onClicked: page.signOut()
            }

        }

        VerticalScrollDecorator {
        }

    }

    RemorsePopup {
        id: remorse
    }

}
