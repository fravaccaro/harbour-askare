#include "newtaskdefaults.h"

#include <QTime>

#include "defaultlist.h"

namespace {

const int SecondsPerHour = 60 * 60;

QString clockFormat()
{
    return QStringLiteral("HH:mm");
}

// A list the server no longer holds cannot take a task, so the preference
// gives way to the list on show rather than naming nothing.
QString chosenCalendar(const QString &preferred, const QString &current,
                       const QVector<CalendarInfo> &calendars)
{
    if (!preferred.isEmpty() && DefaultList::listsCalendar(calendars, preferred))
        return preferred;
    return current;
}

// The hour is reached by letting time pass rather than by counting on the
// clock face, so the hour skipped in spring is not offered. In autumn the clock
// can show the same hour again, which would read as a moment already past, and
// the one after it is taken.
QDateTime nextFullHour(const QDateTime &now)
{
    const int intoHour = now.time().minute() * 60 + now.time().second();
    const QDateTime next = now.addSecs(SecondsPerHour - intoHour);
    return next.time().hour() == now.time().hour() ? next.addSecs(SecondsPerHour) : next;
}

// The day and the time the clock on the wall reads when the task falls due;
// invalid when the preferences ask for no due date. What is asked for by name
// is held as UTC, which only keeps it as written: the editor takes a day and a
// time apart, and a local moment inside the hour skipped in spring would be
// invalid and lose the due date altogether.
QDateTime dueMoment(const NewTaskDefaults::Preferences &preferences, const QDateTime &now)
{
    const QString due = NewTaskDefaults::validDue(preferences.due);
    if (due.isEmpty())
        return QDateTime();

    const QTime time = QTime::fromString(NewTaskDefaults::validTime(preferences.time),
                                         clockFormat());
    if (due == QLatin1String("tomorrow"))
        return QDateTime(now.date().addDays(1), time, Qt::UTC);
    if (time > now.time())
        return QDateTime(now.date(), time, Qt::UTC);
    return nextFullHour(now);
}

}

QString NewTaskDefaults::validDue(const QString &due)
{
    return due == QLatin1String("today") || due == QLatin1String("tomorrow") ? due : QString();
}

QString NewTaskDefaults::validTime(const QString &time)
{
    const QTime parsed = QTime::fromString(time, clockFormat());
    return parsed.isValid() ? parsed.toString(clockFormat()) : Preferences().time;
}

// The offsets ReminderOptions.qml offers, which is where they get their labels.
int NewTaskDefaults::validReminder(int minutes)
{
    const QVector<int> offered = QVector<int>() << 0 << 5 << 15 << 30 << 60 << 120 << 1440;
    return offered.contains(minutes) ? minutes : -1;
}

QVariantMap NewTaskDefaults::fields(const Preferences &preferences,
                                    const QString &currentCalendar,
                                    const QVector<CalendarInfo> &calendars,
                                    const QDateTime &now)
{
    QVariantMap out;
    out.insert(QStringLiteral("calendarHref"),
               chosenCalendar(preferences.list, currentCalendar, calendars));

    // A reminder counts back from the due moment, so without one there is
    // nothing for it to be about.
    const QDateTime due = dueMoment(preferences, now);
    if (!due.isValid())
        return out;

    out.insert(QStringLiteral("dueDate"), due.date().toString(QStringLiteral("yyyy-MM-dd")));
    out.insert(QStringLiteral("dueTime"), due.time().toString(clockFormat()));
    out.insert(QStringLiteral("reminder"), validReminder(preferences.reminder));
    return out;
}
