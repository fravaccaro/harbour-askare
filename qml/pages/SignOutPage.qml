import QtQuick 2.0
import Sailfish.Silica 1.0

// What the server has not been told, on the way out of an account. Signing out
// empties the copy of the lists and tasks the phone holds, so a change that
// never reached the server goes with it, and so does the pair of versions a
// task that changed on both sides is waiting to be settled with. The page says
// how much of either is waiting and offers the two ways out that name what
// happens to them: Sync and sign out, which sends what is owed and leaves only
// once the server has taken it all, and Sign out anyway, which lets it go.
// Navigating back is the third answer: nothing happens.
//
// A run already going out when the page is asked to leave has not carried what
// this page waits on, so one of the app's own is started once it is quiet, and
// the account is left when that run settles with nothing left owing. A refusal,
// an unreachable server or a conflict keeps the tasks where they are and says
// so, rather than leaving half-way.
//
// Signing out from a page of its own, rather than from a dialog, is what gives
// the account two answers to leave by while the way back stays the navigation
// every other page has.
Page {
    id: page

    // The user's answer, and whether the run it waits on has been started.
    property bool leaving: false
    property bool pushed: false

    function syncAndLeave() {
        page.leaving = true;
        page.pushOwed();
    }

    // Nothing is asked of a session that is already busy: a run of its own is
    // what says the server has taken everything, and it is started here the
    // moment the other one is done.
    function pushOwed() {
        if (Askare.busy)
            return ;

        page.pushed = true;
        Askare.sync();
    }

    // The run has settled: the account is left only where nothing is owed any
    // more. A conflict is not something a run can settle, so it keeps the tasks
    // here as surely as a refusal does.
    function leaveIfNothingOwed() {
        if (!page.leaving || Askare.busy)
            return ;

        if (!page.pushed) {
            page.pushOwed();
            return ;
        }

        page.leaving = false;
        page.pushed = false;
        if (Askare.owedCount === 0 && Askare.conflictCount === 0) {
            Askare.logout();
            return ;
        }

        app.showToast(qsTr("What was waiting has not reached the server."));
    }

    allowedOrientations: Orientation.All

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        PullDownMenu {
            MenuItem {
                text: qsTr("Sync and sign out")
                enabled: !page.leaving
                onClicked: page.syncAndLeave()
            }

            MenuItem {
                // Said and answered on this page, so the account is left
                // without a second question.
                text: qsTr("Sign out anyway")
                enabled: !page.leaving
                onClicked: Askare.logout()
            }

        }

        Column {
            id: column

            width: parent.width

            PageHeader {
                title: qsTr("Sign out")
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                visible: Askare.owedCount > 0
                wrapMode: Text.WordWrap
                text: qsTr("%n task(s) here with a change the server has not been told about.", "", Askare.owedCount)
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                visible: Askare.conflictCount > 0
                wrapMode: Text.WordWrap
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeSmall
                text: qsTr("%n of them changed on the server as well, with a version to choose.", "", Askare.conflictCount)
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                wrapMode: Text.WordWrap
                color: Theme.secondaryColor
                text: qsTr("Signing out removes the tasks from this phone. The server keeps what has already reached it, and anything waiting here is lost.")
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                wrapMode: Text.WordWrap
                color: Theme.secondaryColor
                text: qsTr("Sync and sign out, in the menu, sends what is waiting first and leaves only once the server has all of it.")
            }

        }

        VerticalScrollDecorator {
        }

    }

    Connections {
        target: Askare
        onBusyChanged: page.leaveIfNothingOwed()
    }

}
