#ifndef ASKARE_DEFAULTLIST_H
#define ASKARE_DEFAULTLIST_H

#include <QString>
#include <QVector>

#include "types.h"

// What a stored default-list preference names, and whether a task list is still
// one the server lists. Kept pure so the rules can be tested apart from the
// session that applies them.
namespace DefaultList {

// Whether \a view names a task list rather than All, a built-in view or a saved
// search ("smart:<id>").
bool namesCalendar(const QString &view);

// Whether \a calendars still lists \a href, compared on the slash-normalised
// path a calendar already goes by.
bool listsCalendar(const QVector<CalendarInfo> &calendars, const QString &href);

}

#endif
