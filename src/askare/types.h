#ifndef ASKARE_TYPES_H
#define ASKARE_TYPES_H

#include <QString>
#include <QStringList>
#include <QVariantList>

inline QString normalizedSortKey(const QString &key)
{
    if (key == QLatin1String("start") || key == QLatin1String("priority")
            || key == QLatin1String("name") || key == QLatin1String("manual"))
        return key;
    return QStringLiteral("due");
}

struct CalendarInfo
{
    QString href;
    QString displayName;
    QString color;
    QString ctag;
    QString syncToken;
    bool allowsTodos;
    bool writable;

    CalendarInfo()
        : allowsTodos(true)
        , writable(true)
    {
    }
};

// One tag and how many open tasks carry it, for the tag rows of the lists page.
struct TagInfo
{
    QString name;
    int openCount;

    TagInfo()
        : openCount(0)
    {
    }
};

struct RemoteTask
{
    QString href;
    QString etag;
    QString ics;
};

struct LocalTask
{
    QString href;
    QString calendarHref;
    QString uid;
    QString etag;
    QString ics;
    QString summary;
    QString description;
    QString location;
    QString url;
    // The task's tags, held as CATEGORIES on the server.
    QStringList tags;
    QString status;
    QString completed;
    QString due;
    // UID of the parent task, empty when the task stands on its own.
    QString parentUid;
    int priority;
    // Minutes before the due time, or -1 when the task has no reminder.
    int reminder;
    // Reminder stamp already notified, so a reminder fires only once.
    QString remindedFor;
    bool dirty;
    bool deleted;
    // A create was offered and the server has not answered it. A create names
    // a resource the server may already hold, and it is the answer - not the
    // request - that says so, so a row whose answer never came home may be on
    // the server all the same. Empty of meaning for a task the server has
    // answered for.
    bool offered;

    LocalTask()
        : priority(0)
        , reminder(-1)
        , dirty(false)
        , deleted(false)
        , offered(false)
    {
    }
};

struct TodoFields
{
    QString appleSortOrder;
    QString created;
    QString uid;
    QString summary;
    QString description;
    QString location;
    QString url;
    QStringList tags;
    QString status;
    QString completed;
    QString start;
    QString due;
    // A repeating task: the rule that names the next occurrences, and the
    // dated ones the file adds or takes away.
    QString rrule;
    QString rdate;
    QString exdate;
    // Set on the component that overrides one occurrence of a series.
    QString recurrenceId;
    QString parentUid;
    int priority;
    int percent;
    int reminder;

    TodoFields()
        : priority(0)
        , percent(0)
        , reminder(-1)
    {
    }
};

// A list of strings as QML reads it: a QStringList carried through a plain
// object boxes as one element, where a QVariantList arrives as an array.
inline QVariantList toVariantList(const QStringList &values)
{
    QVariantList out;
    for (const QString &value : values)
        out.append(value);
    return out;
}

#endif
