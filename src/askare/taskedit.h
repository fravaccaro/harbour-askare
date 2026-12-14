#ifndef ASKARE_TASKEDIT_H
#define ASKARE_TASKEDIT_H

#include <QDate>
#include <QString>
#include <QVariantMap>

#include "recurrence.h"
#include "types.h"

// What an edit makes of a task: the resource its fields compose, the version
// that write is offered to the server against, and the plain repeat object the
// editor shows and reads back. None of it touches the store, so a save can be
// followed from the fields it is given to the file it writes without a session
// and a server.
namespace TaskEdit {

// The version a change is offered to the server against, given the row it is
// written to and the version its text was read at. A task edited from a row as
// it stands has no version to give and takes the one the row carries now; an
// editor left open across a pull has the one it opened with, and offering that
// earns the refusal the conflict question is built on rather than letting the
// older text land over a change nobody here has read. A row that is gone names
// no resource to be offered against, so its write is a create.
QString versionToWrite(const LocalTask &row, const QString &version);

// The task the fields name, owed to the server. The fields are written over
// the file their text was read from - the one an open editor holds - rather
// than over whatever a pull has put in the row since: an edit is made from the
// task as it was shown, overrides and all, and the version it carries is what
// turns a task that moved under the dialog into a refusal instead of an
// overwrite. A row the store no longer holds is not a task of its own either:
// the text came from one, and the write puts it back under the uid and address
// it had. An empty file is a task the row itself holds the only copy of, which
// is how every writer that works from the row as it stands saves.
LocalTask compose(const LocalTask &row, const QString &file,
                  const QVariantMap &fields);

// The task as its resource now reads, owed to the server.
LocalTask carried(const LocalTask &task, const QString &ics,
                  const TodoFields &fields);

// Whether the save carries the task to another list. The list a dialog was
// opened on is the one its href sits in, so a list it was not changed to is no
// move - not even when the task has been carried elsewhere since, which is
// where the edit goes rather than being dragged back to the list the dialog
// opened in. A task already in the list named is not moved either, and a task
// with no row, or one typed by hand, has no list of its own to be carried from
// and is written where the save says.
bool movesList(const QString &href, const LocalTask &row,
               const QString &target);

// The editor's plain repeat object as a rule. The anchor fills in what a weekly
// or monthly choice leaves unsaid: the day the task already falls on.
Recurrence::Rule ruleFromRepeat(const QVariantMap &repeat, const QDate &anchor);

// The same rule as the object the editor shows, with the parts the anchor
// supplies spelled out rather than guessed in QML.
QVariantMap repeatObject(const Recurrence::Rule &rule, const QDate &anchor);

}

#endif
