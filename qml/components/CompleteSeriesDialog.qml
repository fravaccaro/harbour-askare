/*!
    \qmltype CompleteSeriesDialog
    \brief Confirms that a repeating task stops at its current occurrence.

    The caller passes the task's \c summary and reads \c accepted once the
    choice is made. The dialog carries no model reference; the caller performs
    the completion.

    \qml
    var dialog = pageStack.push(Qt.resolvedUrl("CompleteSeriesDialog.qml"), {
        "summary": fields.summary
    })
    dialog.accepted.connect(function() {
        Askare.completeSeries(href)
    })
    \endqml
*/
import QtQuick 2.0
import Sailfish.Silica 1.0

Dialog {
    id: dialog

    property string summary

    allowedOrientations: Orientation.All
    canAccept: true

    Column {
        width: parent.width

        DialogHeader {
            acceptText: qsTr("Complete all")
            title: qsTr("Complete all occurrences?")
        }

        Label {
            x: Theme.horizontalPageMargin
            width: parent.width - 2 * Theme.horizontalPageMargin
            wrapMode: Text.WordWrap
            color: Theme.primaryColor
            font.pixelSize: Theme.fontSizeMedium
            text: dialog.summary
        }

        Label {
            x: Theme.horizontalPageMargin
            width: parent.width - 2 * Theme.horizontalPageMargin
            wrapMode: Text.WordWrap
            color: Theme.secondaryColor
            font.pixelSize: Theme.fontSizeSmall
            text: qsTr("The task will stop repeating from this occurrence. Occurrences already completed stay in the task history.")
        }

    }

}
