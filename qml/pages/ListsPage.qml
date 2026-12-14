import QtQuick 2.0
import Sailfish.Silica 1.0

Page {
    id: page

    function selectAll() {
        Tasks.showAll();
        pageStack.navigateBack();
    }

    function selectCurrent() {
        Tasks.showCurrent();
        pageStack.navigateBack();
    }

    function selectToday() {
        Tasks.showToday();
        pageStack.navigateBack();
    }

    function selectImportant() {
        Tasks.showImportant();
        pageStack.navigateBack();
    }

    function selectCompleted() {
        Tasks.showCompleted();
        pageStack.navigateBack();
    }

    function selectCalendar(href, name) {
        Tasks.showCalendar(href, name);
        pageStack.navigateBack();
    }

    function selectTag(name) {
        Tasks.showTag(name);
        pageStack.navigateBack();
    }

    function selectSmart(id, name, filters) {
        Tasks.showSmart(id, name, filters);
        pageStack.navigateBack();
    }

    // A saved set opens in the search that made it, drawer out, so what it
    // holds can be read and changed rather than started over.
    function editSmart(id, filters) {
        pageStack.push(Qt.resolvedUrl("SearchPage.qml"), {
            "smartListId": id,
            "initialSearch": filters.search || "",
            "initialFilters": filters,
            "filtersOpen": true
        });
    }

    allowedOrientations: Orientation.All

    SilicaListView {
        id: listView

        anchors.fill: parent
        model: Calendars
        // No row here is picked out, so none is left looking pressed after a
        // sync rebuilds the model.
        currentIndex: -1

        ViewPlaceholder {
            enabled: listView.count === 0 && !Askare.busy
            text: qsTr("No task lists")
            hintText: qsTr("Pull down to refresh")
        }

        PullDownMenu {
            busy: Askare.busy

            MenuItem {
                text: qsTr("About")
                onClicked: pageStack.push(Qt.resolvedUrl("AboutPage.qml"))
            }

            MenuItem {
                text: qsTr("Settings")
                onClicked: pageStack.push(Qt.resolvedUrl("SettingsPage.qml"))
            }

            MenuItem {
                text: qsTr("Refresh")
                onClicked: Askare.sync()
            }

            MenuItem {
                text: qsTr("New smart list")
                onClicked: pageStack.push(Qt.resolvedUrl("SearchPage.qml"), {
                    "filtersOpen": true
                })
            }

        }

        VerticalScrollDecorator {
        }

        header: Column {
            width: listView.width

            PageHeader {
                title: qsTr("Lists")
            }

            FilterItem {
                width: parent.width
                name: qsTr("Important")
                count: Askare.importantCount
                selected: Tasks.filter === "important"
                onClicked: page.selectImportant()
            }

            FilterItem {
                width: parent.width
                name: qsTr("All")
                count: Askare.openCount
                selected: Tasks.filter === "all"
                onClicked: page.selectAll()
            }

            FilterItem {
                width: parent.width
                name: qsTr("Current")
                count: Askare.currentCount
                selected: Tasks.filter === "current"
                onClicked: page.selectCurrent()
            }

            FilterItem {
                width: parent.width
                name: qsTr("Today")
                count: Askare.todayCount
                selected: Tasks.filter === "today"
                onClicked: page.selectToday()
            }

            FilterItem {
                width: parent.width
                name: qsTr("Completed")
                count: Askare.completedCount
                selected: Tasks.filter === "completed"
                onClicked: page.selectCompleted()
            }

            // The searches kept by name, between the built-in views they read
            // like and the lists of the server.
            SectionHeader {
                visible: SmartLists.count > 0
                text: qsTr("Smart lists")
            }

            // The rows are kept by the model rather than rebuilt, so a delete
            // waiting on its remorse is not thrown away when another lands.
            // The roles are read through model, since the row declares name
            // and count of its own.
            Repeater {
                model: SmartLists

                FilterItem {
                    width: parent.width
                    name: model.name
                    count: model.count
                    selected: Tasks.filter === "smart" && Tasks.smartListId === model.id
                    deletable: true
                    editable: true
                    onClicked: page.selectSmart(model.id, model.name, model.filters)
                    onEditClicked: page.editSmart(model.id, model.filters)
                    onDeleteConfirmed: Askare.deleteSmartList(model.id)
                }

            }

            SectionHeader {
                text: qsTr("Task lists")
            }

        }

        delegate: ListItem {
            id: delegate

            readonly property bool selected: Tasks.filter === "calendar" && Tasks.calendarHref === href

            contentHeight: Theme.itemSizeSmall
            onClicked: page.selectCalendar(href, displayName)

            Rectangle {
                id: colorDot

                width: Theme.fontSizeMedium
                height: width
                radius: width / 2
                color: model.color !== "" ? model.color : Theme.secondaryColor

                anchors {
                    left: parent.left
                    leftMargin: Theme.horizontalPageMargin
                    verticalCenter: parent.verticalCenter
                }

            }

            Label {
                truncationMode: TruncationMode.Fade
                color: delegate.selected || delegate.highlighted ? Theme.highlightColor : Theme.primaryColor
                text: displayName

                anchors {
                    left: colorDot.right
                    leftMargin: Theme.paddingMedium
                    right: countLabel.left
                    rightMargin: Theme.paddingMedium
                    verticalCenter: parent.verticalCenter
                }

            }

            Label {
                id: countLabel

                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeSmall
                text: openCount

                anchors {
                    right: parent.right
                    rightMargin: Theme.horizontalPageMargin
                    verticalCenter: parent.verticalCenter
                }

            }

        }

        footer: Column {
            width: listView.width

            SectionHeader {
                visible: Askare.tags.length > 0
                text: qsTr("Tags")
            }

            Repeater {
                model: Askare.tags

                FilterItem {
                    width: parent.width
                    name: modelData.name
                    count: modelData.count
                    selected: Tasks.filter === "tag" && Tasks.tag === modelData.name
                    onClicked: page.selectTag(modelData.name)
                }

            }

        }

    }

    BusyIndicator {
        anchors.centerIn: parent
        size: BusyIndicatorSize.Large
        running: Askare.busy && listView.count === 0
    }

}
