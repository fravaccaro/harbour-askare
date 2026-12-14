import "../components"
import QtQuick 2.0
import Sailfish.Silica 1.0

Page {
    id: page

    function openSearch() {
        pageStack.push(Qt.resolvedUrl("SearchPage.qml"));
    }

    // The smart view carries its saved set, so the page can open the editor
    // without asking the lists page for it.
    function editSmartList() {
        var filters = Tasks.smartListFilters();
        pageStack.push(Qt.resolvedUrl("SearchPage.qml"), {
            "smartListId": Tasks.smartListId,
            "initialSearch": filters.search || "",
            "initialFilters": filters,
            "filtersOpen": true
        });
    }

    allowedOrientations: Orientation.All
    onStatusChanged: {
        if (status === PageStatus.Active && pageStack.nextPage() === null)
            pageStack.pushAttached(Qt.resolvedUrl("ListsPage.qml"));

    }

    SilicaListView {
        id: listView

        // QQuickListView hangs the header above the content origin, and lifts
        // the origin by as much as the header has grown; contentY is left
        // behind. The conflict row therefore used to appear by cutting the
        // PageHeader off at the top, by its own height. A view resting at the
        // origin follows it, so the title keeps its place and the tasks make
        // room below; one scrolled into the tasks is left alone, since the rows
        // themselves do not move.
        property real lastOriginY: 0

        function followOrigin() {
            if (contentY <= lastOriginY)
                contentY = originY;

            lastOriginY = originY;
        }

        onOriginYChanged: listView.followOrigin()
        model: Tasks
        // No row here is picked out, so none is left looking pressed after a
        // sync rebuilds the model.
        currentIndex: -1
        section.property: "group"

        anchors {
            top: parent.top
            left: parent.left
            right: parent.right
            bottom: parent.bottom
        }

        ViewPlaceholder {
            enabled: listView.count === 0 && !Askare.busy
            text: qsTr("No tasks")
            hintText: qsTr("Pull down to add a task")
        }

        PullDownMenu {
            busy: Askare.busy

            MenuItem {
                text: qsTr("Refresh")
                onClicked: Askare.sync()
            }

            MenuItem {
                text: qsTr("Search")
                onClicked: page.openSearch()
            }

            MenuItem {
                visible: Tasks.filter === "smart" && Tasks.smartListId >= 0
                text: qsTr("Edit smart list")
                onClicked: page.editSmartList()
            }

            MenuItem {
                enabled: Askare.configured && Calendars.count > 0
                text: qsTr("New task")
                onClicked: pageStack.push(Qt.resolvedUrl("TaskEditPage.qml"), {
                    "calendarHref": Tasks.calendarHref
                })
            }

        }

        VerticalScrollDecorator {
        }

        section.delegate: SectionHeader {
            text: section === "cancelled" ? qsTr("Cancelled") : (section === "completed" ? qsTr("Completed") : qsTr("To do"))
        }

        header: TaskListHeader {
            width: listView.width
            title: Tasks.title
            conflictCount: Askare.conflictCount
            onConflictClicked: pageStack.push(Qt.resolvedUrl("ConflictPage.qml"))
        }

        delegate: TaskListDelegate {
        }

    }

}
