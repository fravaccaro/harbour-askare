/*!
    \qmltype RepeatDialog
    \brief Edits how a task repeats, as one plain object the editor can save.

    The dialog reads \c repeat, the object \c Askare.taskFields() hands out for
    a supported rule, and \c anchorDate, the day a new weekly or monthly choice
    starts from. It answers \l result(), a fresh object: \c{freq} is empty for
    a task that does not repeat, and otherwise names one of DAILY, WEEKLY,
    MONTHLY or YEARLY with the parts that go with it.

    The dialog carries no model reference. \c Askare is used only to word the
    summary, so the same description reads on the task page and here.

    \qml
    var dialog = pageStack.push(Qt.resolvedUrl("RepeatDialog.qml"), {
        "repeat": page.repeat,
        "anchorDate": page.startDate
    })
    dialog.accepted.connect(function() {
        page.repeat = dialog.result()
    })
    \endqml
*/
import "../components"
import QtQuick 2.0
import Sailfish.Silica 1.0

Dialog {
    id: dialog

    property var repeat: ({
    })
    property string anchorDate
    property string frequency: ""
    property int interval: 1
    property string weekStart: "MO"
    property var byDay: []
    property var byMonthDay: []
    property var byMonth: []
    property string endMode: "never"
    property int count: 0
    property string until: ""
    property string summaryText: ""
    property string intervalText: ""
    property string anchorText: ""
    readonly property var frequencies: [{
        "value": "",
        "text": qsTr("Never")
    }, {
        "value": "DAILY",
        "text": qsTr("Daily")
    }, {
        "value": "WEEKLY",
        "text": qsTr("Weekly")
    }, {
        "value": "MONTHLY",
        "text": qsTr("Monthly")
    }, {
        "value": "YEARLY",
        "text": qsTr("Yearly")
    }]
    readonly property var endModes: [{
        "value": "never",
        "text": qsTr("Never")
    }, {
        "value": "until",
        "text": qsTr("On date")
    }, {
        "value": "count",
        "text": qsTr("After a set number of times")
    }]
    readonly property var dayOptions: [{
        "value": "MO",
        "text": Qt.locale().dayName(1, Locale.ShortFormat)
    }, {
        "value": "TU",
        "text": Qt.locale().dayName(2, Locale.ShortFormat)
    }, {
        "value": "WE",
        "text": Qt.locale().dayName(3, Locale.ShortFormat)
    }, {
        "value": "TH",
        "text": Qt.locale().dayName(4, Locale.ShortFormat)
    }, {
        "value": "FR",
        "text": Qt.locale().dayName(5, Locale.ShortFormat)
    }, {
        "value": "SA",
        "text": Qt.locale().dayName(6, Locale.ShortFormat)
    }, {
        "value": "SU",
        "text": Qt.locale().dayName(7, Locale.ShortFormat)
    }]

    function pad(value) {
        return value < 10 ? "0" + value : "" + value;
    }

    function asDate(iso) {
        if (iso === "")
            return new Date();

        var parts = iso.split("-");
        return new Date(Number(parts[0]), Number(parts[1]) - 1, Number(parts[2]));
    }

    function anchorParts() {
        var parts = dialog.anchorDate.split("-");
        return parts.length === 3 ? parts : ["", "", ""];
    }

    function anchorDay() {
        var day = Number(anchorParts()[2]);
        return day >= 1 ? day : 1;
    }

    function anchorMonth() {
        var month = Number(anchorParts()[1]);
        return month >= 1 ? month : 1;
    }

    function anchorWeekday() {
        var day = dialog.asDate(dialog.anchorDate).getDay();
        return dialog.dayOptions[day === 0 ? 6 : day - 1].value;
    }

    function indexOfValue(options, value) {
        for (var i = 0; i < options.length; ++i) {
            if (options[i].value === value)
                return i;

        }
        return 0;
    }

    function unitText() {
        if (dialog.frequency === "DAILY")
            return qsTr("%n days", "", dialog.interval);

        if (dialog.frequency === "WEEKLY")
            return qsTr("%n weeks", "", dialog.interval);

        if (dialog.frequency === "MONTHLY")
            return qsTr("%n months", "", dialog.interval);

        return qsTr("%n years", "", dialog.interval);
    }

    function result() {
        if (dialog.frequency === "")
            return {
            "freq": ""
        };

        var out = {
            "freq": dialog.frequency,
            "interval": dialog.interval,
            "weekStart": dialog.weekStart
        };
        if (dialog.frequency === "WEEKLY") {
            out.byDay = dialog.byDay;
        } else if (dialog.frequency === "MONTHLY") {
            out.byMonthDay = dialog.byMonthDay;
        } else if (dialog.frequency === "YEARLY") {
            out.byMonth = dialog.byMonth;
            out.byMonthDay = dialog.byMonthDay;
        }
        if (dialog.endMode === "count")
            out.count = dialog.count;
        else if (dialog.endMode === "until")
            out.until = dialog.until;
        return out;
    }

    function updateSummary() {
        dialog.summaryText = dialog.frequency === "" ? "" : Askare.repeatText(dialog.result());
        dialog.intervalText = dialog.frequency === "" ? "" : dialog.unitText();
        dialog.anchorText = dialog.anchorLabel();
    }

    function anchorLabel() {
        if (dialog.frequency === "MONTHLY")
            return qsTr("On day %1 of the month").arg(dialog.byMonthDay[0] || dialog.anchorDay());

        if (dialog.frequency === "YEARLY") {
            var month = dialog.byMonth[0] || dialog.anchorMonth();
            var day = dialog.byMonthDay[0] || dialog.anchorDay();
            return qsTr("On day %1 of %2").arg(day).arg(Qt.locale().monthName(month, Locale.LongFormat));
        }
        return "";
    }

    function applyFrequency(value) {
        dialog.frequency = value;
        frequencyBox.currentIndex = dialog.indexOfValue(dialog.frequencies, value);
        if (value === "WEEKLY" && dialog.byDay.length === 0)
            dialog.byDay = [dialog.anchorWeekday()];

        if (value === "MONTHLY" && dialog.byMonthDay.length === 0)
            dialog.byMonthDay = [dialog.anchorDay()];

        if (value === "YEARLY") {
            if (dialog.byMonth.length === 0)
                dialog.byMonth = [dialog.anchorMonth()];

            if (dialog.byMonthDay.length === 0)
                dialog.byMonthDay = [dialog.anchorDay()];

        }
        dialog.updateSummary();
    }

    function load() {
        var rule = dialog.repeat || {
        };
        dialog.frequency = rule.freq || "";
        dialog.interval = rule.interval > 0 ? rule.interval : 1;
        dialog.weekStart = rule.weekStart || "MO";
        dialog.byDay = (rule.byDay || []).slice();
        dialog.byMonthDay = (rule.byMonthDay || []).slice();
        dialog.byMonth = (rule.byMonth || []).slice();
        dialog.count = rule.count > 0 ? rule.count : 0;
        dialog.until = rule.until || "";
        dialog.endMode = rule.count > 0 ? "count" : (rule.until ? "until" : "never");
        if (dialog.frequency === "WEEKLY" && dialog.byDay.length === 0)
            dialog.byDay = [dialog.anchorWeekday()];

        if (dialog.frequency === "MONTHLY" && dialog.byMonthDay.length === 0)
            dialog.byMonthDay = [dialog.anchorDay()];

        if (dialog.frequency === "YEARLY") {
            if (dialog.byMonth.length === 0)
                dialog.byMonth = [dialog.anchorMonth()];

            if (dialog.byMonthDay.length === 0)
                dialog.byMonthDay = [dialog.anchorDay()];

        }
        dialog.updateSummary();
    }

    function valid() {
        if (dialog.frequency === "")
            return true;

        if (dialog.interval < 1)
            return false;

        if (dialog.frequency === "WEEKLY" && dialog.byDay.length === 0)
            return false;

        if (dialog.endMode === "count" && dialog.count < 1)
            return false;

        if (dialog.endMode === "until") {
            if (dialog.until === "")
                return false;

            if (dialog.anchorDate !== "" && dialog.until < dialog.anchorDate)
                return false;

        }
        return true;
    }

    function pickUntil() {
        var picker = pageStack.push("Sailfish.Silica.DatePickerDialog", {
            "date": dialog.asDate(dialog.until)
        });
        picker.accepted.connect(function() {
            dialog.until = picker.year + "-" + dialog.pad(picker.month) + "-" + dialog.pad(picker.day);
            dialog.updateSummary();
        });
    }

    allowedOrientations: Orientation.All
    canAccept: dialog.valid()
    Component.onCompleted: {
        dialog.load();
        frequencyBox.currentIndex = dialog.indexOfValue(dialog.frequencies, dialog.frequency);
        endBox.currentIndex = dialog.indexOfValue(dialog.endModes, dialog.endMode);
        countField.text = dialog.count > 0 ? dialog.count : "";
    }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column

            width: dialog.width

            DialogHeader {
                acceptText: qsTr("Save")
                title: qsTr("Repeat")
            }

            IconComboBox {
                id: frequencyBox

                width: parent.width
                label: qsTr("Frequency")
                icon.source: "image://theme/icon-m-refresh"

                menu: ContextMenu {
                    Repeater {
                        model: dialog.frequencies

                        MenuItem {
                            text: modelData.text
                            horizontalAlignment: Text.AlignLeft
                            leftPadding: Theme.iconSizeMedium + Theme.paddingMedium
                            onClicked: dialog.applyFrequency(modelData.value)
                        }

                    }

                }

            }

            Row {
                width: parent.width
                visible: dialog.frequency !== ""
                spacing: Theme.paddingSmall

                TextField {
                    id: intervalField

                    width: parent.width - unitLabel.width - parent.spacing
                    text: dialog.interval > 0 ? dialog.interval : ""
                    label: qsTr("Repeat every")
                    inputMethodHints: Qt.ImhDigitsOnly
                    EnterKey.iconSource: "image://theme/icon-m-enter-close"
                    EnterKey.onClicked: focus = false
                    onTextChanged: {
                        var value = Number(text);
                        dialog.interval = isNaN(value) ? 0 : value;
                        dialog.updateSummary();
                    }

                    validator: IntValidator {
                        bottom: 1
                        top: 999
                    }

                }

                Label {
                    id: unitLabel

                    anchors.verticalCenter: parent.verticalCenter
                    color: Theme.secondaryColor
                    font.pixelSize: Theme.fontSizeSmall
                    text: dialog.intervalText
                }

            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                visible: dialog.frequency === "MONTHLY" || dialog.frequency === "YEARLY"
                wrapMode: Text.WordWrap
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeExtraSmall
                text: dialog.anchorText
            }

            IconField {
                id: dayField

                width: parent.width
                visible: dialog.frequency === "WEEKLY"
                description: qsTr("On")
                icon.source: "image://theme/icon-m-day-view"
                topPadding: Theme.paddingMedium

                MultiSelectChips {
                    width: parent.width
                    options: dialog.dayOptions
                    selected: dialog.byDay
                    onSelectionChanged: {
                        dialog.byDay = values;
                        dialog.updateSummary();
                    }
                }

            }

            IconComboBox {
                id: endBox

                width: parent.width
                visible: dialog.frequency !== ""
                label: qsTr("Ends")
                icon.source: "image://theme/icon-m-timer"

                menu: ContextMenu {
                    Repeater {
                        model: dialog.endModes

                        MenuItem {
                            text: modelData.text
                            horizontalAlignment: Text.AlignLeft
                            leftPadding: Theme.iconSizeMedium + Theme.paddingMedium
                            onClicked: {
                                dialog.endMode = modelData.value;
                                endBox.currentIndex = index;
                                dialog.updateSummary();
                            }
                        }

                    }

                }

            }

            ValueButton {
                width: parent.width
                visible: dialog.frequency !== "" && dialog.endMode === "until"
                label: qsTr("Until")
                value: dialog.until === "" ? qsTr("Choose a date") : dialog.until
                labelMargin: leftMargin + Theme.iconSizeMedium + Theme.paddingMedium
                minimumContentHeight: Theme.itemSizeMedium + Theme.paddingSmall
                onClicked: dialog.pickUntil()

                Icon {
                    source: "image://theme/icon-m-date"

                    anchors {
                        left: parent.left
                        leftMargin: Theme.horizontalPageMargin
                        verticalCenter: parent.verticalCenter
                    }

                }

            }

            TextField {
                id: countField

                width: parent.width
                visible: dialog.frequency !== "" && dialog.endMode === "count"
                label: qsTr("Occurrences")
                placeholderText: qsTr("Number of times")
                inputMethodHints: Qt.ImhDigitsOnly
                EnterKey.iconSource: "image://theme/icon-m-enter-close"
                EnterKey.onClicked: focus = false
                onTextChanged: {
                    var value = Number(text);
                    dialog.count = isNaN(value) ? 0 : value;
                    dialog.updateSummary();
                }

                validator: IntValidator {
                    bottom: 1
                    top: 999
                }

            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                visible: dialog.summaryText !== ""
                wrapMode: Text.WordWrap
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeSmall
                text: dialog.summaryText
            }

        }

        VerticalScrollDecorator {
        }

    }

}
