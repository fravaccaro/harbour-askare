import "../components"
/*!
    \qmltype SearchFilters
    \brief The search page's filter form, shown in a drawer.

    Each control writes the whole filter set to \c Tasks.filters as soon as it
    changes, so the results update while the drawer is open. \l reset() clears
    every control and the model together; \l load() fills them from a saved set
    and writes what the form then reads. Icons and the completion field follow
    the same IconComboBox / IconField / ValueButton pattern as the edit page.
*/
import QtQuick 2.0
import Sailfish.Silica 1.0

SilicaFlickable {
    id: form

    // While a reset runs, each control's change is ignored, so the model is
    // written once at the end instead of once per control.
    property bool resetting: false
    property string startDate
    property string startMode: "on"
    property string dueDate
    property string dueMode: "on"
    property string completionMode: "atLeast"
    readonly property var dateModes: ["on", "before", "after"]
    readonly property var completionModes: ["atLeast", "atMost"]
    readonly property var reminderModes: ["any", "yes", "no"]
    readonly property var reminderLabels: [qsTr("Any"), qsTr("Yes"), qsTr("No")]
    readonly property var reminderIcons: [Qt.resolvedUrl("../icons/icon-m-reminder.svg"), Qt.resolvedUrl("../icons/icon-m-reminder.svg"), Qt.resolvedUrl("../icons/icon-m-reminder-off.svg")]
    readonly property var recurrenceModes: ["", "yes", "no"]
    readonly property var recurrenceLabels: [qsTr("Any"), qsTr("Yes"), qsTr("No")]
    readonly property var recurrenceIcons: [Qt.resolvedUrl("../icons/icon-m-repeat.svg"), Qt.resolvedUrl("../icons/icon-m-repeat.svg"), Qt.resolvedUrl("../icons/icon-m-repeat-off.svg")]
    readonly property var sortModes: ["", "due", "start", "priority", "name", "manual"]
    readonly property var sortLabels: [qsTr("App default"), qsTr("Due date"), qsTr("Start date"), qsTr("Priority"), qsTr("Name"), qsTr("Nextcloud order")]
    readonly property var sortIcons: [Qt.resolvedUrl("../icons/icon-m-sort.svg"), Qt.resolvedUrl("../icons/icon-m-due-date.svg"), Qt.resolvedUrl("../icons/icon-m-start-date.svg"), Qt.resolvedUrl("../icons/icon-m-priority-high.svg"), Qt.resolvedUrl("../icons/icon-m-name.svg"), Qt.resolvedUrl("../icons/icon-m-sort.svg")]
    readonly property var orderModes: ["asc", "desc"]
    readonly property var orderIcons: orderIconsFor(sortModes[sortBox.currentIndex] || Askare.sortKey)
    readonly property var orderLabels: orderLabelsFor(sortModes[sortBox.currentIndex] || Askare.sortKey)
    readonly property var subtaskModes: ["", "top", "only"]
    readonly property var subtaskLabels: [qsTr("All tasks"), qsTr("Top-level only"), qsTr("Subtasks only")]
    readonly property var subtaskIcons: [Qt.resolvedUrl("../icons/icon-m-subtasks.svg"), Qt.resolvedUrl("../icons/icon-m-subtasks-top.svg"), Qt.resolvedUrl("../icons/icon-m-subtasks-only.svg")]
    // The empty first span is Any, which leaves the filter off. The labels run
    // beside the spans, so the menu and what it writes stay in step.
    readonly property var withinModes: ["", "today", "week", "month"]
    readonly property var withinLabels: [qsTr("Any"), qsTr("Today"), qsTr("This week"), qsTr("This month")]
    readonly property var priorityOptions: [{
        "value": "none",
        "text": priorityHelper.labelFor(0),
        "icon": priorityHelper.iconFor(0)
    }, {
        "value": "high",
        "text": priorityHelper.labelFor(1),
        "icon": priorityHelper.iconFor(1)
    }, {
        "value": "medium",
        "text": priorityHelper.labelFor(5),
        "icon": priorityHelper.iconFor(5)
    }, {
        "value": "low",
        "text": priorityHelper.labelFor(6),
        "icon": priorityHelper.iconFor(6)
    }]
    property var statusOptions: statusOptionsOf(statusHelper.values)
    property var listOptions: listOptionsOf(Calendars.count)
    property var tagOptions: tagOptionsOf(Askare.tags)

    function statusOptionsOf(values) {
        var out = [];
        for (var i = 0; i < values.length; i++) {
            out.push({
                "value": values[i],
                "text": statusHelper.labelFor(values[i]),
                "icon": statusHelper.iconFor(values[i])
            });
        }
        return out;
    }

    function listOptionsOf(count) {
        var out = [];
        for (var i = 0; i < count; i++) {
            var href = Calendars.hrefAt(i);
            out.push({
                "value": href,
                "text": Calendars.nameOfHref(href)
            });
        }
        return out;
    }

    function tagOptionsOf(tags) {
        var out = [];
        for (var i = 0; i < tags.length; i++) out.push({
            "value": tags[i].name,
            "text": tags[i].name
        })
        return out;
    }

    function pad(value) {
        return value < 10 ? "0" + value : "" + value;
    }

    function asDate(iso) {
        if (iso === "")
            return new Date();

        var parts = iso.split("-");
        return new Date(Number(parts[0]), Number(parts[1]) - 1, Number(parts[2]));
    }

    function pickDate(iso, apply) {
        var dialog = pageStack.push("Sailfish.Silica.DatePickerDialog", {
            "date": form.asDate(iso)
        });
        dialog.accepted.connect(function() {
            apply(dialog.year + "-" + form.pad(dialog.month) + "-" + form.pad(dialog.day));
        });
    }

    function apply() {
        Tasks.filters = {
            "status": statusBox.selected,
            "lists": listBox.selected,
            "subtasks": form.subtaskModes[subtaskBox.currentIndex],
            "priority": priorityBox.selected,
            "tags": tagChips.selected,
            "completion": completionSlider.value,
            "completionMode": form.completionMode,
            "startWithin": form.withinModes[startWithinBox.currentIndex],
            "dueWithin": form.withinModes[dueWithinBox.currentIndex],
            "startDate": form.startDate,
            "startMode": form.startMode,
            "dueDate": form.dueDate,
            "dueMode": form.dueMode,
            "recurrence": form.recurrenceModes[recurrenceBox.currentIndex],
            "reminder": form.reminderModes[reminderBox.currentIndex],
            "sort": form.sortModes[sortBox.currentIndex],
            "sortOrder": form.orderModes[orderBox.currentIndex]
        };
    }

    function reset() {
        form.resetting = true;
        statusBox.clear();
        listBox.clear();
        subtaskBox.currentIndex = 0;
        priorityBox.clear();
        tagChips.clear();
        completionSlider.value = 0;
        form.completionMode = "atLeast";
        startWithinBox.currentIndex = 0;
        dueWithinBox.currentIndex = 0;
        form.startDate = "";
        form.startMode = "on";
        form.dueDate = "";
        form.dueMode = "on";
        recurrenceBox.currentIndex = 0;
        reminderBox.currentIndex = 0;
        sortBox.currentIndex = 0;
        orderBox.currentIndex = 0;
        form.resetting = false;
        Tasks.filters = {
        };
    }

    // Brings the form to a saved set, and writes back what it then reads. The
    // change handlers are held off while it fills, so a set is not written
    // once per control - nor read as it goes, one half of it at a time.
    function load(filters) {
        form.resetting = true;
        form.fill(filters);
        form.resetting = false;
        form.apply();
    }

    function fill(filters) {
        statusBox.selected = filters.status || [];
        listBox.selected = filters.lists || [];
        var subtasks = form.subtaskModes.indexOf(filters.subtasks || "");
        subtaskBox.currentIndex = subtasks >= 0 ? subtasks : 0;
        priorityBox.selected = filters.priority || [];
        tagChips.selected = filters.tags || [];
        completionSlider.value = filters.completion || 0;
        form.completionMode = filters.completionMode === "atMost" ? "atMost" : "atLeast";
        startWithinBox.currentIndex = form.withinModes.indexOf(filters.startWithin || "");
        if (startWithinBox.currentIndex < 0)
            startWithinBox.currentIndex = 0;

        dueWithinBox.currentIndex = form.withinModes.indexOf(form.dueWithinOf(filters));
        form.fillDates(filters);
        recurrenceBox.currentIndex = form.recurrenceModes.indexOf(filters.recurrence);
        if (recurrenceBox.currentIndex < 0)
            recurrenceBox.currentIndex = 0;

        var reminder = form.reminderModes.indexOf(filters.reminder);
        reminderBox.currentIndex = reminder >= 0 ? reminder : 0;
        var sort = form.sortModes.indexOf(filters.sort || "");
        sortBox.currentIndex = sort >= 0 ? sort : 0;
        var order = form.orderModes.indexOf(filters.sortOrder || "asc");
        orderBox.currentIndex = sortBox.currentIndex > 0 && order >= 0 ? order : 0;
    }

    function fillDates(filters) {
        form.startDate = filters.startDate || "";
        form.startMode = form.dateModeOf(filters.startMode);
        form.dueDate = filters.dueDate || "";
        form.dueMode = form.dateModeOf(filters.dueMode);
    }

    // The span a saved set holds. A set saved before the span existed names
    // today with a boolean of its own, and one naming neither reads as Any.
    function dueWithinOf(filters) {
        if (form.withinModes.indexOf(filters.dueWithin) >= 0)
            return filters.dueWithin;

        return filters.dueToday ? "today" : "";
    }

    function dateModeOf(value) {
        return form.dateModes.indexOf(value) >= 0 ? value : "on";
    }

    function orderLabelsFor(key) {
        if (key === "manual")
            return [qsTr("Normal order"), qsTr("Reverse order")];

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

    contentHeight: column.height + Theme.paddingLarge

    StatusOptions {
        id: statusHelper
    }

    PriorityTag {
        id: priorityHelper

        visible: false
    }

    Column {
        id: column

        width: form.width

        PageHeader {
            title: qsTr("Filters")
        }

        MultiSelectBox {
            id: listBox

            title: qsTr("List")
            defaultIcon: Qt.resolvedUrl("../icons/icon-m-list.svg")
            options: form.listOptions
            onSelectionChanged: {
                if (!form.resetting)
                    form.apply();

            }
        }

        IconComboBox {
            id: subtaskBox

            width: parent.width
            label: qsTr("Show")
            icon.color: Theme.primaryColor
            currentIndex: 0
            onCurrentIndexChanged: {
                if (!form.resetting)
                    form.apply();

            }

            menu: ContextMenu {
                Repeater {
                    model: form.subtaskLabels

                    IconMenuItem {
                        text: modelData
                        icon.source: form.subtaskIcons[index]
                        icon.color: Theme.primaryColor
                    }

                }

            }

        }

        MultiSelectBox {
            id: statusBox

            title: qsTr("Status")
            defaultIcon: statusHelper.iconFor("")
            options: form.statusOptions
            onSelectionChanged: {
                if (!form.resetting)
                    form.apply();

            }
        }

        MultiSelectBox {
            id: priorityBox

            title: qsTr("Priority")
            defaultIcon: priorityHelper.iconFor(0)
            options: form.priorityOptions
            onSelectionChanged: {
                if (!form.resetting)
                    form.apply();

            }
        }

        IconField {
            id: completionField

            width: parent.width
            description: qsTr("Completion")
            icon.source: Qt.resolvedUrl("../icons/icon-m-completion.svg")
            icon.color: Theme.primaryColor
            lineCenterY: completionSlider.height - Theme.itemSizeSmall / 2
            lineBottomY: lineCenterY

            Slider {
                id: completionSlider

                width: parent.width
                leftMargin: completionField.grooveLeftMargin
                rightMargin: completionField.grooveRightMargin
                minimumValue: 0
                maximumValue: 100
                stepSize: 5
                valueText: value === 0 ? qsTr("Any") : value + "%"
                onValueChanged: {
                    if (!form.resetting)
                        form.apply();

                }
            }

        }

        ComboBox {
            width: parent.width
            visible: completionSlider.value > 0
            label: qsTr("Completion is")
            currentIndex: form.completionModes.indexOf(form.completionMode)
            onCurrentIndexChanged: {
                if (form.resetting || currentIndex < 0)
                    return ;

                form.completionMode = form.completionModes[currentIndex];
                form.apply();
            }

            menu: ContextMenu {
                MenuItem {
                    text: qsTr("At least")
                }

                MenuItem {
                    text: qsTr("At most")
                }

            }

        }

        // The tags on offer are the ones already in use, so they read as the
        // chips the task editor offers rather than as a menu of their own.
        IconField {
            id: tagField

            width: parent.width
            topPadding: Theme.paddingMedium
            visible: form.tagOptions.length > 0
            description: qsTr("Tags")
            icon.source: Qt.resolvedUrl("../icons/icon-m-tags.svg")
            icon.color: Theme.primaryColor

            MultiSelectChips {
                id: tagChips

                x: tagField.grooveLeftMargin
                width: parent.width - x - tagField.grooveRightMargin
                options: form.tagOptions
                onSelectionChanged: {
                    if (!form.resetting)
                        form.apply();

                }
            }

        }

        SectionHeader {
            text: qsTr("Schedule")
        }

        // Each span is mutually exclusive, so it reads as one choice rather
        // than as three toggles.
        IconComboBox {
            id: startWithinBox

            width: parent.width
            label: qsTr("Start within")
            icon.source: Qt.resolvedUrl("../icons/icon-m-start-within.svg")
            icon.color: Theme.primaryColor
            currentIndex: 0
            onCurrentIndexChanged: {
                if (!form.resetting)
                    form.apply();

            }

            // A ContextMenu centres its rows. These read down the same left
            // edge as the option menus above them instead.
            menu: ContextMenu {
                Repeater {
                    model: form.withinLabels

                    MenuItem {
                        text: modelData
                        horizontalAlignment: Text.AlignLeft
                        leftPadding: Theme.iconSizeMedium + Theme.paddingMedium
                    }

                }

            }

        }

        IconComboBox {
            id: dueWithinBox

            width: parent.width
            label: qsTr("Due within")
            icon.source: Qt.resolvedUrl("../icons/icon-m-due-within.svg")
            icon.color: Theme.primaryColor
            currentIndex: 0
            onCurrentIndexChanged: {
                if (!form.resetting)
                    form.apply();

            }

            // A ContextMenu centres its rows. These read down the same left
            // edge as the option menus above them instead.
            menu: ContextMenu {
                Repeater {
                    model: form.withinLabels

                    MenuItem {
                        text: modelData
                        horizontalAlignment: Text.AlignLeft
                        leftPadding: Theme.iconSizeMedium + Theme.paddingMedium
                    }

                }

            }

        }

        ValueButton {
            width: parent.width
            label: qsTr("Start date")
            value: form.startDate === "" ? qsTr("Any") : form.startDate
            labelMargin: leftMargin + Theme.iconSizeMedium + Theme.paddingMedium
            minimumContentHeight: Theme.itemSizeMedium + Theme.paddingSmall
            onClicked: form.pickDate(form.startDate, function(iso) {
                form.startDate = iso;
                form.apply();
            })

            Icon {
                source: Qt.resolvedUrl("../icons/icon-m-start-date.svg")
                color: Theme.primaryColor

                anchors {
                    left: parent.left
                    leftMargin: Theme.horizontalPageMargin
                    verticalCenter: parent.verticalCenter
                }

            }

        }

        ComboBox {
            width: parent.width
            visible: form.startDate !== ""
            label: qsTr("Start is")
            currentIndex: form.dateModes.indexOf(form.startMode)
            onCurrentIndexChanged: {
                if (form.resetting || currentIndex < 0)
                    return ;

                form.startMode = form.dateModes[currentIndex];
                form.apply();
            }

            menu: ContextMenu {
                MenuItem {
                    text: qsTr("On")
                }

                MenuItem {
                    text: qsTr("Before")
                }

                MenuItem {
                    text: qsTr("After")
                }

            }

        }

        Button {
            anchors.horizontalCenter: parent.horizontalCenter
            visible: form.startDate !== ""
            text: qsTr("Clear start date")
            onClicked: {
                form.startDate = "";
                form.apply();
            }
        }

        ValueButton {
            width: parent.width
            label: qsTr("Due date")
            value: form.dueDate === "" ? qsTr("Any") : form.dueDate
            labelMargin: leftMargin + Theme.iconSizeMedium + Theme.paddingMedium
            minimumContentHeight: Theme.itemSizeMedium + Theme.paddingSmall
            onClicked: form.pickDate(form.dueDate, function(iso) {
                form.dueDate = iso;
                form.apply();
            })

            Icon {
                source: Qt.resolvedUrl("../icons/icon-m-due-date.svg")
                color: Theme.primaryColor

                anchors {
                    left: parent.left
                    leftMargin: Theme.horizontalPageMargin
                    verticalCenter: parent.verticalCenter
                }

            }

        }

        ComboBox {
            width: parent.width
            visible: form.dueDate !== ""
            label: qsTr("Due is")
            currentIndex: form.dateModes.indexOf(form.dueMode)
            onCurrentIndexChanged: {
                if (form.resetting || currentIndex < 0)
                    return ;

                form.dueMode = form.dateModes[currentIndex];
                form.apply();
            }

            menu: ContextMenu {
                MenuItem {
                    text: qsTr("On")
                }

                MenuItem {
                    text: qsTr("Before")
                }

                MenuItem {
                    text: qsTr("After")
                }

            }

        }

        Button {
            anchors.horizontalCenter: parent.horizontalCenter
            visible: form.dueDate !== ""
            text: qsTr("Clear due date")
            onClicked: {
                form.dueDate = "";
                form.apply();
            }
        }

        IconComboBox {
            id: recurrenceBox

            width: parent.width
            label: qsTr("Repeats")
            icon.color: Theme.primaryColor
            currentIndex: 0
            onCurrentIndexChanged: {
                if (!form.resetting)
                    form.apply();

            }

            menu: ContextMenu {
                Repeater {
                    model: form.recurrenceLabels

                    IconMenuItem {
                        text: modelData
                        icon.source: form.recurrenceIcons[index]
                        icon.color: Theme.primaryColor
                    }

                }

            }

        }

        IconComboBox {
            id: reminderBox

            width: parent.width
            label: qsTr("Reminder set")
            icon.color: Theme.primaryColor
            currentIndex: 0
            onCurrentIndexChanged: {
                if (!form.resetting)
                    form.apply();

            }

            menu: ContextMenu {
                Repeater {
                    model: form.reminderLabels

                    IconMenuItem {
                        text: modelData
                        icon.source: form.reminderIcons[index]
                        icon.color: Theme.primaryColor
                    }

                }

            }

        }

        SectionHeader {
            text: qsTr("Sorting")
        }

        IconComboBox {
            id: sortBox

            width: parent.width
            label: qsTr("Sort by")
            icon.color: Theme.primaryColor
            currentIndex: 0
            onCurrentIndexChanged: {
                if (form.resetting)
                    return ;

                if (currentIndex === 0)
                    orderBox.currentIndex = 0;

                form.apply();
            }

            menu: ContextMenu {
                Repeater {
                    model: form.sortLabels

                    IconMenuItem {
                        text: modelData
                        icon.source: form.sortIcons[index]
                        icon.color: Theme.primaryColor
                    }

                }

            }

        }

        IconComboBox {
            id: orderBox

            width: parent.width
            enabled: sortBox.currentIndex > 0
            label: qsTr("Order")
            icon.color: Theme.primaryColor
            currentIndex: 0
            onCurrentIndexChanged: {
                if (!form.resetting)
                    form.apply();

            }

            menu: ContextMenu {
                IconMenuItem {
                    text: form.orderLabels[0]
                    icon.source: form.orderIcons[0]
                    icon.color: Theme.primaryColor
                }

                IconMenuItem {
                    text: form.orderLabels[1]
                    icon.source: form.orderIcons[1]
                    icon.color: Theme.primaryColor
                }

            }

        }

        Item {
            width: parent.width
            height: Theme.paddingLarge
        }

        Button {
            anchors.horizontalCenter: parent.horizontalCenter
            enabled: Tasks.filtersActive
            text: qsTr("Clear filters")
            onClicked: form.reset()
        }

    }

    VerticalScrollDecorator {
    }

}
