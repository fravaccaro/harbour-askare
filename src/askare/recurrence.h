#ifndef ASKARE_RECURRENCE_H
#define ASKARE_RECURRENCE_H

#include <QDate>
#include <QList>
#include <QString>
#include <QStringList>

// The RRULE of a repeating task, and the days it names. The rule is read from
// and written back to the value of an RRULE line; DTSTART, RDATE, EXDATE and
// the overrides that mark one occurrence are the calendar file's business, and
// live in ics.cpp.
//
// The subset covers what a task repeats by: a frequency and interval, a last
// day or a number of occurrences, days of the week (with an ordinal for the
// second Tuesday and the like), days of the month, months, and the positions
// that pick the last working day of a month. A rule outside it reads as
// invalid, and the task then shows with the dates the file holds.
namespace Recurrence {

struct Rule
{
    QString freq;
    int interval;
    int count;
    QString until;
    QStringList byDay;
    QList<int> byMonthDay;
    QList<int> byMonth;
    QList<int> bySetPos;
    QString weekStart;

    Rule();
};

// The value of an RRULE line, as in "FREQ=WEEKLY;INTERVAL=2;BYDAY=MO,WE".
Rule parse(const QString &value);
QString serialise(const Rule &rule);
bool isValid(const Rule &rule);
// Whether the repeat editor can carry the whole rule. A valid rule can still
// be more specific than the dialog: an ordinal weekday, a set position, or a
// day or month on a frequency that has no place for it.
bool isEditable(const Rule &rule);

// The days the rule names, with \a anchor (the task's DTSTART) as the first
// one, through \a last. At most \a limit days are built.
QList<QDate> days(const Rule &rule, const QDate &anchor, const QDate &last,
                  int limit = 500);

// The first day named after \a day, or an invalid date when the series ends.
QDate firstAfter(const Rule &rule, const QDate &anchor, const QDate &day);

// "Every 2 weeks on Monday and Wednesday, 10 times", for the task page.
QString describe(const Rule &rule);

// The compact day a DUE, UNTIL or RECURRENCE-ID stamp names.
QDate dayOf(const QString &stamp);

}

#endif
