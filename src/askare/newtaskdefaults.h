#ifndef ASKARE_NEWTASKDEFAULTS_H
#define ASKARE_NEWTASKDEFAULTS_H

#include <QDateTime>
#include <QString>
#include <QVariantMap>
#include <QVector>

#include "types.h"

// What a new task starts out with, worked out from the preferences of this
// device. Kept pure, with the moment handed in, so that the rules about hours
// already past and days that turn can be tested at a fixed time.
namespace NewTaskDefaults {

struct Preferences
{
    // The href of a task list, or empty for the list on show.
    QString list;
    // "today", "tomorrow", or empty for no due date.
    QString due;
    // The time of day the due date carries, as "HH:mm".
    QString time;
    // Minutes before the due moment, 0 at the moment itself, -1 for none.
    int reminder;

    Preferences()
        : time(QStringLiteral("09:00"))
        , reminder(-1)
    {
    }
};

// Each answers the value it was given when it is one the settings can hold, and
// the default when it is not: the settings file can be edited by hand.
QString validDue(const QString &due);
QString validTime(const QString &time);
int validReminder(int minutes);

// The fields TaskEditPage takes as properties for a new task: calendarHref, and
// when a due day applies dueDate, dueTime and reminder. A start is never among
// them.
QVariantMap fields(const Preferences &preferences, const QString &currentCalendar,
                   const QVector<CalendarInfo> &calendars, const QDateTime &now);

}

#endif
