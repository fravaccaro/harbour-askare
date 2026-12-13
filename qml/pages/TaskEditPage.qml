import QtQuick 2.0
import Sailfish.Silica 1.0

Dialog {
    id: page

    property string href
    property string calendarHref
    property string uid
    // What the text on show was read from, taken as the editor opens rather
    // than when it saves. A sync can replace the task while the dialog is
    // held: the save is composed over this file and offered against this
    // version, so a task that moved under the dialog is refused rather than
    // the older text landing over a change nobody here has read. Both are
    // empty for a task the server has never seen.
    readonly property string version: Askare.versionOfTask(page.href)
    readonly property string file: Askare.taskFile(page.href)
    property string parentUid
    property string summary
    property string description
    property string startDate
    property string startTime
    property string dueDate
    property string dueTime
    property int priority: 0
    property int percent: 0
    property int reminder: -1
    property string status: "NEEDS-ACTION"
    property bool recurring: false
    property bool hasRecurrence: false
    property bool recurrenceSupported: false
    property bool seriesClosed: false
    property bool seriesOpen: false
    property string recurrence
    property var repeat: ({
    })
    property string repeatValue: qsTr("None")
    property string location
    property string url
    property var tags: []
    property bool listIndexReady: false
    // A task that names a parent. Moving an existing one to another list
    // detaches it, since RELATED-TO resolves by UID only within one calendar.
    readonly property bool isSubtask: page.parentUid !== ""
    // A subtask still being created stays under its parent; only an existing
    // one can be carried off and turned into a task of its own.
    readonly property bool newSubtask: page.isSubtask && page.href === ""
    // A rule Askare cannot walk is shown, not silently replaced by an empty
    // repeat when the task is saved.
    readonly property bool customRecurrence: page.hasRecurrence && !page.recurrenceSupported

    function pad(value) {
        return value < 10 ? "0" + value : "" + value;
    }

    function todayIso() {
        var now = new Date();
        return now.getFullYear() + "-" + page.pad(now.getMonth() + 1) + "-" + page.pad(now.getDate());
    }

    function nowTime() {
        var now = new Date();
        return page.pad(now.getHours()) + ":" + page.pad(now.getMinutes());
    }

    function asDate(iso) {
        if (iso === "")
            return new Date();

        var parts = iso.split("-");
        return new Date(Number(parts[0]), Number(parts[1]) - 1, Number(parts[2]));
    }

    // The pickers are the same for a start and a due moment, so both kinds of
    // field hand in what they hold and a function that takes the answer.
    function pickDate(iso, apply) {
        var dialog = pageStack.push("Sailfish.Silica.DatePickerDialog", {
            "date": page.asDate(iso)
        });
        dialog.accepted.connect(function() {
            apply(dialog.year + "-" + page.pad(dialog.month) + "-" + page.pad(dialog.day));
        });
    }

    function pickTime(clock, apply) {
        var parts = clock === "" ? ["9", "0"] : clock.split(":");
        var dialog = pageStack.push("Sailfish.Silica.TimePickerDialog", {
            "hour": Number(parts[0]),
            "minute": Number(parts[1])
        });
        dialog.accepted.connect(function() {
            apply(page.pad(dialog.hour) + ":" + page.pad(dialog.minute));
        });
    }

    function pickDue() {
        page.pickDate(page.dueDate, function(iso) {
            page.dueDate = iso;
            if (page.dueTime === "")
                page.dueTime = "09:00";

        });
    }

    function pickDueTime() {
        page.pickTime(page.dueTime, function(clock) {
            page.dueTime = clock;
        });
    }

    function pickStart() {
        page.pickDate(page.startDate, function(iso) {
            page.startDate = iso;
            if (page.startTime === "")
                page.startTime = "09:00";

        });
    }

    function pickStartTime() {
        page.pickTime(page.startTime, function(clock) {
            page.startTime = clock;
        });
    }

    function clearDue() {
        page.dueDate = "";
        page.dueTime = "";
        page.reminder = -1;
        if (page.startDate === "")
            page.repeat = {
        };

        page.refreshRepeatValue();
    }

    function clearStart() {
        page.startDate = "";
        page.startTime = "";
        if (page.dueDate === "")
            page.repeat = {
        };

        page.refreshRepeatValue();
    }

    function refreshRepeatValue() {
        var text = Askare.repeatText(page.repeat);
        page.repeatValue = text === "" ? qsTr("None") : text;
    }

    function openRepeat() {
        var startDate = page.todayIso();
        var startTime = page.nowTime();
        var anchor = page.startDate !== "" ? page.startDate : (page.dueDate !== "" ? page.dueDate : startDate);
        var dialog = pageStack.push(Qt.resolvedUrl("RepeatDialog.qml"), {
            "repeat": page.repeat,
            "anchorDate": anchor
        });
        dialog.accepted.connect(function() {
            page.repeat = dialog.result();
            // A new task with no dates gets a start when it is given a rule,
            // so the repeat has a day to stand on.
            if (page.href === "" && page.startDate === "" && page.dueDate === "" && page.repeat.freq !== undefined && page.repeat.freq !== "") {
                page.startDate = startDate;
                page.startTime = startTime;
            }
            page.refreshRepeatValue();
        });
    }

    // Work cannot be due before it may begin. Both parts compare as text in
    // yyyy-MM-dd and HH:mm, and an all-day due accepts any time that day.
    function startAfterDue() {
        if (page.startDate === "" || page.dueDate === "")
            return false;

        if (page.startDate !== page.dueDate)
            return page.startDate > page.dueDate;

        if (page.dueTime === "")
            return false;

        return (page.startTime === "" ? "00:00" : page.startTime) > page.dueTime;
    }

    // A dated moment must name a time: a date on its own would store an all-day
    // value, which a server rejects beside a dated partner, so each date here
    // carries a time of day. A task first set all-day elsewhere asks for one.
    function missingTime() {
        return (page.startDate !== "" && page.startTime === "") || (page.dueDate !== "" && page.dueTime === "");
    }

    // A subtask being created stays where its parent is; anything else follows
    // the picker, which only has lists to offer once they have been read. A
    // task in a list the device does not know stays there too, since the picker
    // cannot show that list and would otherwise read as the first one.
    function chosenCalendar() {
        if (page.newSubtask || Calendars.count === 0)
            return page.calendarHref;

        if (page.href !== "" && Calendars.nameOfHref(page.calendarHref) === "")
            return page.calendarHref;

        var index = listBox.currentIndex < 0 ? 0 : listBox.currentIndex;
        return Calendars.hrefAt(index);
    }

    function applyListIndex() {
        if (page.listIndexReady || Calendars.count === 0)
            return ;

        listBox.currentIndex = Calendars.indexOfHref(page.calendarHref);
        page.listIndexReady = true;
    }

    // The tags in use name themselves; the counts beside them belong to the
    // lists page, so only the names are offered here.
    function tagNames() {
        var out = [];
        var all = Askare.tags;
        for (var i = 0; i < all.length; ++i) out.push(all[i].name)
        return out;
    }

    // Status and completion stay in step: reaching 100% marks the task done,
    // and dropping below it leaves a task that was done back in progress.
    function syncStatusToPercent() {
        if (!statusBox.ready)
            return ;

        if (page.percent >= 100)
            statusBox.currentIndex = statusOptions.indexOf("COMPLETED");
        else if (page.status === "COMPLETED")
            statusBox.currentIndex = statusOptions.indexOf(page.percent > 0 ? "IN-PROCESS" : "NEEDS-ACTION");
    }

    // What the editor has to say about the task, keyed as saveTask() takes it.
    // A custom rule is not the editor's to rewrite, so it is left out and the
    // stored rule survives the save.
    function editorFields() {
        var fields = {
            "href": page.href,
            "calendarHref": page.chosenCalendar(),
            // The identity of the task on show: the uid is what finds it when
            // another client has carried it to another list, and the version
            // and the file are what its text was read from, so a task that
            // moved under the dialog is followed and asked about rather than
            // written over.
            "uid": page.uid,
            "version": page.version,
            "file": page.file,
            "parentUid": page.parentUid,
            "summary": page.summary,
            "description": page.description,
            "location": page.location,
            "url": page.url,
            "tags": page.tags,
            "startDate": page.startDate,
            "startTime": page.startTime,
            "dueDate": page.dueDate,
            "dueTime": page.dueTime,
            "priority": page.priority,
            "percent": page.percent,
            "status": page.status,
            "reminder": page.reminder
        };
        if (!page.customRecurrence)
            fields.repeat = page.repeat;

        return fields;
    }

    function save() {
        page.summary = summaryField.text;
        page.description = notesField.text;
        page.location = locationField.text;
        page.url = urlField.text;
        page.tags = tagEditor.tags;
        var fields = page.editorFields();
        // False is a task this device would not keep: the dialog has already
        // been accepted, so the text cannot be kept by refusing the close. The
        // window takes it back and opens an editor with it again.
        if (!Askare.saveTask(fields))
            page.keepDraft(fields);
    }

    // What the editor was holding, as the properties another editor takes. The
    // version and the file are not among them: they are read from the task as
    // the editor opens, and a write the device refused left that task as it
    // was, so the retry is offered against the same version.
    function keepDraft(fields) {
        var draft = {
        };
        for (var key in fields) {
            if (key !== "version" && key !== "file")
                draft[key] = fields[key];

        }
        app.keepUnsavedTask(draft);
    }

    // The window looks for this page by name, so a request to add a task from
    // the cover raises it instead of opening a second copy of it.
    objectName: "taskEditPage"
    allowedOrientations: Orientation.All
    Component.onCompleted: page.refreshRepeatValue()
    canAccept: page.chosenCalendar() !== "" && summaryField.text.length > 0 && !page.startAfterDue() && !page.missingTime()
    onAccepted: page.save()

    ReminderOptions {
        id: reminderOptions
    }

    StatusOptions {
        id: statusOptions
    }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column

            width: page.width

            DialogHeader {
                acceptText: page.href === "" ? qsTr("Add task") : qsTr("Save")
                title: page.newSubtask ? qsTr("New subtask") : (page.href === "" ? qsTr("New task") : qsTr("Edit task"))
            }

            TextField {
                id: summaryField

                width: parent.width
                text: page.summary
                label: qsTr("Name")
                placeholderText: qsTr("Name")
                EnterKey.iconSource: "image://theme/icon-m-enter-next"
                EnterKey.onClicked: notesField.focus = true

                leftItem: Icon {
                    source: Qt.resolvedUrl("../icons/icon-m-name.svg")
                    color: Theme.primaryColor
                }

            }

            IconComboBox {
                id: listBox

                width: parent.width
                visible: !page.newSubtask
                label: qsTr("List")
                icon.source: Qt.resolvedUrl("../icons/icon-m-list.svg")
                icon.color: Theme.primaryColor
                // Shown only once another list is picked, so an untouched
                // subtask does not warn about a move that is not happening.
                description: page.isSubtask && page.chosenCalendar() !== page.calendarHref ? qsTr("This subtask becomes a task of its own, and its own subtasks follow it.") : ""
                Component.onCompleted: page.applyListIndex()

                Connections {
                    target: Calendars
                    onCountChanged: page.applyListIndex()
                }

                menu: ContextMenu {
                    Repeater {
                        model: Calendars

                        MenuItem {
                            text: displayName
                            horizontalAlignment: Text.AlignLeft
                            leftPadding: Theme.iconSizeMedium + Theme.paddingMedium
                        }

                    }

                }

            }

            IconComboBox {
                id: statusBox

                property bool ready: false

                width: parent.width
                label: qsTr("Status")
                icon.color: Theme.primaryColor
                Component.onCompleted: {
                    currentIndex = statusOptions.indexOf(page.status);
                    ready = true;
                }
                onCurrentIndexChanged: {
                    if (!ready || currentIndex < 0)
                        return ;

                    page.status = statusOptions.values[currentIndex];
                    if (page.status === "COMPLETED")
                        completionSlider.value = 100;

                }

                menu: ContextMenu {
                    Repeater {
                        model: statusOptions.values

                        IconMenuItem {
                            text: statusOptions.labelFor(modelData)
                            icon.source: statusOptions.iconFor(modelData)
                            icon.color: Theme.primaryColor
                        }

                    }

                }

            }

            PriorityTag {
                id: priorityBands

                visible: false
            }

            IconField {
                id: priorityField

                width: parent.width
                description: qsTr("Priority")
                icon.source: priorityBands.iconFor(page.priority)
                icon.color: Theme.primaryColor
                lineCenterY: prioritySlider.height - Theme.itemSizeSmall / 2
                lineBottomY: lineCenterY

                Slider {
                    id: prioritySlider

                    width: parent.width
                    leftMargin: priorityField.grooveLeftMargin
                    rightMargin: priorityField.grooveRightMargin
                    minimumValue: 0
                    maximumValue: 9
                    stepSize: 1
                    valueText: priorityBands.labelFor(value)
                    Component.onCompleted: value = page.priority
                    onValueChanged: page.priority = value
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
                    valueText: value + "%"
                    Component.onCompleted: value = page.percent
                    onValueChanged: {
                        page.percent = value;
                        page.syncStatusToPercent();
                    }
                }

            }

            TagEditor {
                id: tagEditor

                width: parent.width
                tags: page.tags
                suggestions: page.tagNames()
            }

            SectionHeader {
                text: qsTr("Schedule")
            }

            ValueButton {
                width: parent.width
                label: qsTr("Start date")
                value: page.startDate === "" ? qsTr("None") : page.startDate
                labelMargin: leftMargin + Theme.iconSizeMedium + Theme.paddingMedium
                minimumContentHeight: Theme.itemSizeMedium + Theme.paddingSmall
                onClicked: page.pickStart()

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

            ValueButton {
                width: parent.width
                enabled: page.startDate !== ""
                label: qsTr("Start time")
                value: page.startTime === "" ? qsTr("Set a time") : page.startTime
                labelMargin: leftMargin + Theme.iconSizeMedium + Theme.paddingMedium
                minimumContentHeight: Theme.itemSizeMedium + Theme.paddingSmall
                onClicked: page.pickStartTime()

                Icon {
                    source: Qt.resolvedUrl("../icons/icon-m-start-time.svg")
                    color: Theme.primaryColor

                    anchors {
                        left: parent.left
                        leftMargin: Theme.horizontalPageMargin
                        verticalCenter: parent.verticalCenter
                    }

                }

            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                visible: page.startDate !== ""
                text: qsTr("Clear start date")
                onClicked: page.clearStart()
            }

            ValueButton {
                width: parent.width
                label: qsTr("Due date")
                value: page.dueDate === "" ? qsTr("None") : page.dueDate
                labelMargin: leftMargin + Theme.iconSizeMedium + Theme.paddingMedium
                minimumContentHeight: Theme.itemSizeMedium + Theme.paddingSmall
                onClicked: page.pickDue()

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

            ValueButton {
                width: parent.width
                enabled: page.dueDate !== ""
                label: qsTr("Due time")
                value: page.dueTime === "" ? qsTr("Set a time") : page.dueTime
                labelMargin: leftMargin + Theme.iconSizeMedium + Theme.paddingMedium
                minimumContentHeight: Theme.itemSizeMedium + Theme.paddingSmall
                onClicked: page.pickDueTime()

                Icon {
                    source: Qt.resolvedUrl("../icons/icon-m-due-time.svg")
                    color: Theme.primaryColor

                    anchors {
                        left: parent.left
                        leftMargin: Theme.horizontalPageMargin
                        verticalCenter: parent.verticalCenter
                    }

                }

            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                visible: page.dueDate !== ""
                text: qsTr("Clear due date")
                onClicked: page.clearDue()
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                wrapMode: Text.WordWrap
                visible: page.startAfterDue()
                color: Theme.errorColor
                font.pixelSize: Theme.fontSizeExtraSmall
                text: qsTr("The start must not be after the due date.")
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                wrapMode: Text.WordWrap
                visible: page.missingTime()
                color: Theme.errorColor
                font.pixelSize: Theme.fontSizeExtraSmall
                text: qsTr("Please set a time for the start and due dates.")
            }

            ValueButton {
                width: parent.width
                enabled: !page.customRecurrence && (page.href === "" || page.startDate !== "" || page.dueDate !== "")
                label: qsTr("Repeat")
                value: page.customRecurrence ? qsTr("Custom repeat rule") : page.repeatValue
                labelMargin: leftMargin + Theme.iconSizeMedium + Theme.paddingMedium
                minimumContentHeight: Theme.itemSizeMedium + Theme.paddingSmall
                onClicked: page.openRepeat()

                Icon {
                    source: Qt.resolvedUrl("../icons/icon-m-repeat.svg")
                    color: Theme.primaryColor

                    anchors {
                        left: parent.left
                        leftMargin: Theme.horizontalPageMargin
                        verticalCenter: parent.verticalCenter
                    }

                }

            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                wrapMode: Text.WordWrap
                visible: page.customRecurrence
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeExtraSmall
                text: qsTr("Askare cannot edit this rule. Change it in Nextcloud.")
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                wrapMode: Text.WordWrap
                visible: !page.customRecurrence && page.href !== "" && page.startDate === "" && page.dueDate === ""
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeExtraSmall
                text: qsTr("Set a start or due date first.")
            }

            IconComboBox {
                // Guards the task's reminder while the menu is still building.
                property bool ready: false

                width: parent.width
                enabled: page.dueDate !== ""
                label: qsTr("Reminder")
                description: enabled ? qsTr("Send a notification while Askare is running.") : qsTr("Set a due date first.")
                icon.color: Theme.primaryColor
                Component.onCompleted: {
                    currentIndex = reminderOptions.indexOf(page.reminder);
                    ready = true;
                }
                onCurrentIndexChanged: {
                    if (ready && currentIndex >= 0)
                        page.reminder = reminderOptions.values[currentIndex];

                }

                menu: ContextMenu {
                    Repeater {
                        model: reminderOptions.values

                        IconMenuItem {
                            text: reminderOptions.labelFor(modelData)
                            icon.source: reminderOptions.iconFor(modelData)
                            icon.color: Theme.primaryColor
                        }

                    }

                }

            }

            SectionHeader {
                text: qsTr("Details")
            }

            TextField {
                id: locationField

                width: parent.width
                text: page.location
                label: qsTr("Location")
                placeholderText: qsTr("Location")
                EnterKey.iconSource: "image://theme/icon-m-enter-next"
                EnterKey.onClicked: urlField.focus = true

                leftItem: Icon {
                    source: Qt.resolvedUrl("../icons/icon-m-location.svg")
                    color: Theme.primaryColor
                }

            }

            TextField {
                id: urlField

                width: parent.width
                text: page.url
                label: qsTr("Website")
                placeholderText: qsTr("Website")
                inputMethodHints: Qt.ImhUrlCharactersOnly | Qt.ImhNoAutoUppercase
                EnterKey.iconSource: "image://theme/icon-m-enter-next"
                EnterKey.onClicked: notesField.focus = true

                leftItem: Icon {
                    source: Qt.resolvedUrl("../icons/icon-m-website.svg")
                    color: Theme.primaryColor
                }

            }

            TextArea {
                id: notesField

                width: parent.width
                text: page.description
                label: qsTr("Notes")
                placeholderText: qsTr("Write a note...")

                leftItem: Icon {
                    source: Qt.resolvedUrl("../icons/icon-m-note.svg")
                    color: Theme.primaryColor
                }

            }

        }

        VerticalScrollDecorator {
        }

    }

}
