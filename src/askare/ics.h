#ifndef ASKARE_ICS_H
#define ASKARE_ICS_H

#include <QDateTime>
#include <QString>
#include <QStringList>

#include "types.h"

namespace Ics {

// One occurrence of a repeating task. A task that does not repeat has none.
struct Occurrence
{
    QString start;
    QString due;
    bool valid;

    Occurrence();
};

// A repeating task after one of its occurrences was marked done, or after that
// was undone: the whole resource, and the master as it reads now.
struct Revision
{
    QString ics;
    TodoFields fields;
    bool valid;

    Revision();
};

// A task's master fields, and the occurrence it now stands at (invalid when it
// does not repeat or its series has ended).
struct Standing
{
    TodoFields fields;
    Occurrence occurrence;
    bool repeating;

    Standing()
        : repeating(false)
    {
    }
};

QString unfold(const QString &text);
QString fold(const QString &text);
QString unescape(const QString &value);
QString escape(const QString &value);
// A summary is a title: a line break inside one pushes the single-line rows
// that show it past their height, so it reads as one paragraph.
QString singleLine(const QString &value);
QString propertyName(const QString &line);
QString propertyValue(const QString &line);
QStringList splitCategories(const QString &value);
QString joinCategories(const QStringList &tags);
TodoFields parse(const QString &ics);
QString rewrite(const QString &ics, const TodoFields &fields);
// The resource with the master alone: every occurrence an override marked is
// taken out, for a task that no longer repeats.
QString withoutOverrides(const QString &ics);
QString create(const TodoFields &fields);
QString normalize(const QString &ics);
QString nowStamp();
QString newUid();
QString dueFromDate(const QString &isoDate);
QString dueFromDateTime(const QString &isoDate, const QString &time);
QString dateFromDue(const QString &due);
QString timeFromDue(const QString &due);
QDateTime dueDateTime(const QString &due);
// The calendar day a stamp names, in the device's own time zone.
QDate localDay(const QString &stamp);
QDateTime reminderAt(const QString &due, int minutesBefore);
bool isCompleted(const QString &status);
bool isCancelled(const QString &status);

// Whether a task repeats in a way Askare can walk. A rule outside the subset
// Recurrence reads leaves the task showing the dates the file holds.
bool isRecurring(const QString &ics);
Standing standing(const QString &ics);
// The series as words: "Every week on Monday, 10 times".
QString recurrenceText(const TodoFields &fields);
// The resource after that occurrence is marked done, and after that is undone.
// A revision is invalid when there is nothing to mark or undo.
Revision completion(const QString &ics);
// The series closed at its current occurrence, without writing an override for
// it: the master is completed and keeps the rule, so reopening can resume.
Revision seriesCompletion(const QString &ics);
// Whether a closed series was closed as a whole rather than at its last
// occurrence: the master is completed and no closed override names its day.
bool seriesClosed(const QString &ics);
Revision reopening(const QString &ics);

bool isCurrent(const QString &status, const QString &due);
bool isCurrent(const LocalTask &task, const QDate &today);
bool isToday(const LocalTask &task, const QDate &today);
bool isImportant(const QString &status, int priority);
QString statusFromPercent(int percent);
int percentFromStatus(const QString &status, int percent);

}

#endif
