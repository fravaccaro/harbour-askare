#include "recurrence.h"

#include <QCoreApplication>
#include <QLocale>

#include <algorithm>

namespace Recurrence {

namespace {

// A guard for a rule that names no day at all: the walk stops rather than
// running on to the end of the calendar.
const int kMaxPeriods = 100000;

QString upper(const QString &text)
{
    return text.trimmed().toUpper();
}

bool isFrequency(const QString &freq)
{
    return freq == QLatin1String("DAILY") || freq == QLatin1String("WEEKLY")
            || freq == QLatin1String("MONTHLY") || freq == QLatin1String("YEARLY");
}

bool hasPrefix(const QString &entry)
{
    return entry.size() > 2;
}

int weekdayOf(const QString &name)
{
    static const char *const names[] = {"MO", "TU", "WE", "TH", "FR", "SA", "SU"};
    for (int i = 0; i < 7; ++i) {
        if (name == QLatin1String(names[i]))
            return i + 1;
    }
    return 0;
}

QString weekdayCode(int weekday)
{
    static const char *const names[] = {"MO", "TU", "WE", "TH", "FR", "SA", "SU"};
    if (weekday < 1 || weekday > 7)
        return QString();
    return QString::fromLatin1(names[weekday - 1]);
}

QString weekdayName(int weekday)
{
    return QLocale().dayName(weekday, QLocale::LongFormat);
}

QString monthName(int month)
{
    return QLocale().monthName(month, QLocale::LongFormat);
}

int weekdayIndex(const QDate &day)
{
    return day.dayOfWeek();
}

QDate dayFromStamp(const QString &stamp)
{
    if (stamp.size() < 8)
        return QDate();
    return QDate::fromString(stamp.left(8), QStringLiteral("yyyyMMdd"));
}

int weekStartOf(const Rule &rule)
{
    const int weekday = weekdayOf(rule.weekStart);
    return weekday > 0 ? weekday : 1;
}

QDate startOfWeek(const QDate &day, int weekStart)
{
    const int back = (weekdayIndex(day) - weekStart + 7) % 7;
    return day.addDays(-back);
}

QDate periodStart(const Rule &rule, const QDate &day)
{
    if (rule.freq == QLatin1String("WEEKLY"))
        return startOfWeek(day, weekStartOf(rule));
    if (rule.freq == QLatin1String("MONTHLY"))
        return QDate(day.year(), day.month(), 1);
    if (rule.freq == QLatin1String("YEARLY"))
        return QDate(day.year(), 1, 1);
    return day;
}

QDate nextPeriod(const Rule &rule, const QDate &period)
{
    if (rule.freq == QLatin1String("WEEKLY"))
        return period.addDays(7);
    if (rule.freq == QLatin1String("MONTHLY"))
        return period.addMonths(1);
    if (rule.freq == QLatin1String("YEARLY"))
        return period.addYears(1);
    return period.addDays(1);
}

int periodsBetween(const Rule &rule, const QDate &anchor, const QDate &period)
{
    const QDate from = periodStart(rule, anchor);
    if (rule.freq == QLatin1String("WEEKLY"))
        return from.daysTo(period) / 7;
    if (rule.freq == QLatin1String("MONTHLY"))
        return (period.year() - from.year()) * 12 + period.month() - from.month();
    if (rule.freq == QLatin1String("YEARLY"))
        return period.year() - from.year();
    return from.daysTo(period);
}

bool inInterval(const Rule &rule, const QDate &anchor, const QDate &period)
{
    return periodsBetween(rule, anchor, period) % rule.interval == 0;
}

bool monthMatches(const Rule &rule, int month)
{
    return rule.byMonth.isEmpty() || rule.byMonth.contains(month);
}

bool weekdayMatches(const QList<QString> &byDay, int weekday)
{
    for (const QString &entry : byDay) {
        if (weekdayOf(entry.right(2)) == weekday)
            return true;
    }
    return false;
}

int dayOfMonth(int value, int last)
{
    return value > 0 ? value : last + value + 1;
}

QDate nthWeekdayOfMonth(int year, int month, int weekday, int ordinal)
{
    const int last = QDate(year, month, 1).daysInMonth();
    if (ordinal > 0) {
        const QDate first(year, month, 1);
        const int delta = (weekday - weekdayIndex(first) + 7) % 7;
        const QDate day = first.addDays(delta + (ordinal - 1) * 7);
        return day.month() == month ? day : QDate();
    }
    const QDate lastDay(year, month, last);
    const int delta = (weekdayIndex(lastDay) - weekday + 7) % 7;
    const QDate day = lastDay.addDays(-delta + (ordinal + 1) * 7);
    return day.month() == month ? day : QDate();
}

QDate nthWeekdayOfYear(int year, int weekday, int ordinal)
{
    if (ordinal > 0) {
        const QDate first(year, 1, 1);
        const int delta = (weekday - weekdayIndex(first) + 7) % 7;
        const QDate day = first.addDays(delta + (ordinal - 1) * 7);
        return day.year() == year ? day : QDate();
    }
    const QDate lastDay(year, 12, 31);
    const int delta = (weekdayIndex(lastDay) - weekday + 7) % 7;
    const QDate day = lastDay.addDays(-delta + (ordinal + 1) * 7);
    return day.year() == year ? day : QDate();
}

QList<QDate> sortedUnique(const QList<QDate> &days)
{
    QList<QDate> out = days;
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}

QList<QDate> weekdaysInMonth(int year, int month, int weekday)
{
    QList<QDate> out;
    QDate day(year, month, 1);
    while (day.month() == month) {
        if (weekdayIndex(day) == weekday)
            out.append(day);
        day = day.addDays(1);
    }
    return out;
}

QList<QDate> weekdaysInYear(int year, int weekday)
{
    QList<QDate> out;
    QDate day(year, 1, 1);
    while (day.year() == year) {
        if (weekdayIndex(day) == weekday)
            out.append(day);
        day = day.addDays(1);
    }
    return out;
}

QList<QDate> monthDays(const Rule &rule, const QDate &anchor, int year, int month)
{
    if (!monthMatches(rule, month))
        return QList<QDate>();

    const int last = QDate(year, month, 1).daysInMonth();
    QList<QDate> out;
    if (!rule.byMonthDay.isEmpty()) {
        for (int value : rule.byMonthDay) {
            const int day = dayOfMonth(value, last);
            if (day >= 1 && day <= last)
                out.append(QDate(year, month, day));
        }
    } else if (!rule.byDay.isEmpty()) {
        for (const QString &entry : rule.byDay) {
            const int weekday = weekdayOf(entry.right(2));
            if (weekday == 0)
                continue;
            if (hasPrefix(entry)) {
                const QDate day = nthWeekdayOfMonth(year, month, weekday,
                                                    entry.left(entry.size() - 2).toInt());
                if (day.isValid())
                    out.append(day);
            } else {
                out.append(weekdaysInMonth(year, month, weekday));
            }
        }
    } else if (anchor.day() <= last) {
        out.append(QDate(year, month, anchor.day()));
    }

    QList<QDate> kept;
    const bool filterByName = !rule.byDay.isEmpty() && !rule.byMonthDay.isEmpty();
    for (const QDate &day : sortedUnique(out)) {
        if (!filterByName || weekdayMatches(rule.byDay, weekdayIndex(day)))
            kept.append(day);
    }
    return kept;
}

bool hasOrdinalDay(const Rule &rule)
{
    for (const QString &entry : rule.byDay) {
        if (hasPrefix(entry))
            return true;
    }
    return false;
}

QList<QDate> yearDays(const Rule &rule, const QDate &anchor, int year)
{
    QList<QDate> out;
    if (rule.byMonth.isEmpty() && hasOrdinalDay(rule)) {
        for (const QString &entry : rule.byDay) {
            const int weekday = weekdayOf(entry.right(2));
            if (weekday == 0)
                continue;
            if (hasPrefix(entry)) {
                const QDate day = nthWeekdayOfYear(year, weekday,
                                                   entry.left(entry.size() - 2).toInt());
                if (day.isValid())
                    out.append(day);
            } else {
                out.append(weekdaysInYear(year, weekday));
            }
        }
        return sortedUnique(out);
    }

    QList<int> months = rule.byMonth;
    if (months.isEmpty()) {
        const bool spreads = !rule.byDay.isEmpty() || !rule.byMonthDay.isEmpty();
        if (!spreads) {
            months.append(anchor.month());
        } else {
            for (int month = 1; month <= 12; ++month)
                months.append(month);
        }
    }
    for (int month : months)
        out.append(monthDays(rule, anchor, year, month));
    return sortedUnique(out);
}

QList<QDate> weekDays(const Rule &rule, const QDate &anchor, const QDate &weekStart)
{
    QStringList byDay = rule.byDay;
    if (byDay.isEmpty())
        byDay.append(weekdayCode(weekdayIndex(anchor)));

    QList<QDate> out;
    for (const QString &entry : byDay) {
        const int weekday = weekdayOf(entry.right(2));
        if (weekday == 0)
            continue;
        const QDate day = weekStart.addDays((weekday - weekdayIndex(weekStart) + 7) % 7);
        if (!monthMatches(rule, day.month()))
            continue;
        if (!rule.byMonthDay.isEmpty()) {
            bool matches = false;
            for (int value : rule.byMonthDay) {
                if (dayOfMonth(value, day.daysInMonth()) == day.day())
                    matches = true;
            }
            if (!matches)
                continue;
        }
        out.append(day);
    }
    return sortedUnique(out);
}

QList<QDate> dayDays(const Rule &rule, const QDate &day)
{
    if (!monthMatches(rule, day.month()))
        return QList<QDate>();
    if (!rule.byDay.isEmpty() && !weekdayMatches(rule.byDay, weekdayIndex(day)))
        return QList<QDate>();
    if (!rule.byMonthDay.isEmpty()) {
        bool matches = false;
        for (int value : rule.byMonthDay) {
            if (dayOfMonth(value, day.daysInMonth()) == day.day())
                matches = true;
        }
        if (!matches)
            return QList<QDate>();
    }
    return QList<QDate>() << day;
}

QList<QDate> periodDays(const Rule &rule, const QDate &anchor, const QDate &period)
{
    if (!inInterval(rule, anchor, period))
        return QList<QDate>();
    if (rule.freq == QLatin1String("DAILY"))
        return dayDays(rule, period);
    if (rule.freq == QLatin1String("WEEKLY"))
        return weekDays(rule, anchor, period);
    if (rule.freq == QLatin1String("MONTHLY"))
        return monthDays(rule, anchor, period.year(), period.month());
    return yearDays(rule, anchor, period.year());
}

void applySetPos(QList<QDate> &days, const QList<int> &positions)
{
    if (positions.isEmpty() || days.isEmpty())
        return;

    QList<QDate> picked;
    for (int position : positions) {
        const int index = position > 0 ? position - 1 : days.size() + position;
        if (index >= 0 && index < days.size() && !picked.contains(days.at(index)))
            picked.append(days.at(index));
    }
    days = sortedUnique(picked);
}

QList<QDate> namedDays(const Rule &rule, const QDate &anchor, const QDate &period)
{
    QList<QDate> days = periodDays(rule, anchor, period);
    applySetPos(days, rule.bySetPos);
    return days;
}

QString joined(const QStringList &parts)
{
    if (parts.size() <= 1)
        return parts.join(QString());
    QString head = parts.mid(0, parts.size() - 1).join(QStringLiteral(", "));
    return QCoreApplication::translate("Recurrence", "%1 and %2")
            .arg(head, parts.last());
}

QString ordinal(int value)
{
    switch (value) {
    case 1:
        return QCoreApplication::translate("Recurrence", "first");
    case 2:
        return QCoreApplication::translate("Recurrence", "second");
    case 3:
        return QCoreApplication::translate("Recurrence", "third");
    case 4:
        return QCoreApplication::translate("Recurrence", "fourth");
    case 5:
        return QCoreApplication::translate("Recurrence", "fifth");
    case -1:
        return QCoreApplication::translate("Recurrence", "last");
    case -2:
        return QCoreApplication::translate("Recurrence", "second to last");
    default:
        return value < 0
                ? QCoreApplication::translate("Recurrence", "%1 from the end").arg(-value)
                : QString::number(value);
    }
}

QString frequencyText(const Rule &rule)
{
    if (rule.interval <= 1) {
        if (rule.freq == QLatin1String("DAILY"))
            return QCoreApplication::translate("Recurrence", "Every day");
        if (rule.freq == QLatin1String("WEEKLY"))
            return QCoreApplication::translate("Recurrence", "Every week");
        if (rule.freq == QLatin1String("MONTHLY"))
            return QCoreApplication::translate("Recurrence", "Every month");
        return QCoreApplication::translate("Recurrence", "Every year");
    }

    const QString unit = rule.freq == QLatin1String("DAILY")
            ? QCoreApplication::translate("Recurrence", "Every %n days", "", rule.interval)
            : rule.freq == QLatin1String("WEEKLY")
                    ? QCoreApplication::translate("Recurrence", "Every %n weeks", "", rule.interval)
                    : rule.freq == QLatin1String("MONTHLY")
                            ? QCoreApplication::translate("Recurrence", "Every %n months", "", rule.interval)
                            : QCoreApplication::translate("Recurrence", "Every %n years", "", rule.interval);
    return unit;
}

QString dayNames(const QStringList &entries)
{
    QStringList names;
    for (const QString &entry : entries) {
        const QString name = weekdayName(weekdayOf(entry.right(2)));
        if (!name.isEmpty())
            names.append(name);
    }
    return joined(names);
}

QString weeklyText(const Rule &rule)
{
    if (rule.byDay.isEmpty())
        return QString();
    return QCoreApplication::translate("Recurrence", "on %1").arg(dayNames(rule.byDay));
}

QString monthDayText(const QList<int> &values)
{
    QStringList names;
    for (int value : values) {
        if (value == -1) {
            names.append(QCoreApplication::translate("Recurrence", "the last day"));
        } else if (value == -2) {
            names.append(QCoreApplication::translate("Recurrence", "the second to last day"));
        } else if (value < 0) {
            names.append(QCoreApplication::translate("Recurrence", "the %1 day from the end")
                         .arg(ordinal(-value)));
        } else {
            names.append(QCoreApplication::translate("Recurrence", "day %1").arg(value));
        }
    }
    return QCoreApplication::translate("Recurrence", "on %1").arg(joined(names));
}

QString byDayText(const Rule &rule)
{
    QStringList names;
    for (const QString &entry : rule.byDay) {
        const QString day = weekdayName(weekdayOf(entry.right(2)));
        if (day.isEmpty())
            continue;
        names.append(hasPrefix(entry)
                     ? QCoreApplication::translate("Recurrence", "%1 %2")
                       .arg(ordinal(entry.left(entry.size() - 2).toInt()), day)
                     : day);
    }
    return QCoreApplication::translate("Recurrence", "on the %1").arg(joined(names));
}

QString monthlyText(const Rule &rule)
{
    if (!rule.byMonthDay.isEmpty())
        return monthDayText(rule.byMonthDay);
    if (!rule.byDay.isEmpty())
        return byDayText(rule);
    return QString();
}

QString monthList(const Rule &rule)
{
    if (rule.byMonth.isEmpty())
        return QString();
    QStringList names;
    for (int month : rule.byMonth)
        names.append(monthName(month));
    return QCoreApplication::translate("Recurrence", "in %1").arg(joined(names));
}

QString yearlyText(const Rule &rule)
{
    const QString months = monthList(rule);
    const QString day = monthlyText(rule);
    if (months.isEmpty())
        return day;
    if (day.isEmpty())
        return months;
    return QCoreApplication::translate("Recurrence", "%1 %2").arg(day, months);
}

QString daysText(const Rule &rule)
{
    if (rule.freq == QLatin1String("WEEKLY"))
        return weeklyText(rule);
    if (rule.freq == QLatin1String("MONTHLY"))
        return monthlyText(rule);
    if (rule.freq == QLatin1String("YEARLY"))
        return yearlyText(rule);
    return QString();
}

QString endText(const Rule &rule)
{
    if (rule.count > 0)
        return QCoreApplication::translate("Recurrence", "%n times", "", rule.count);
    const QDate until = dayFromStamp(rule.until);
    if (!until.isValid())
        return QString();
    return QCoreApplication::translate("Recurrence", "until %1")
            .arg(QLocale().toString(until, QLocale::ShortFormat));
}

} // namespace

Rule::Rule()
    : interval(1)
    , count(0)
    , weekStart(QStringLiteral("MO"))
{
}

Rule parse(const QString &value)
{
    Rule rule;
    const QStringList parts = upper(value).split(QLatin1Char(';'), QString::SkipEmptyParts);
    for (const QString &part : parts) {
        const int equals = part.indexOf(QLatin1Char('='));
        if (equals <= 0)
            return Rule();

        const QString key = part.left(equals);
        const QString setting = part.mid(equals + 1);
        bool ok = true;
        if (key == QLatin1String("FREQ")) {
            rule.freq = setting;
        } else if (key == QLatin1String("INTERVAL")) {
            rule.interval = setting.toInt(&ok);
        } else if (key == QLatin1String("COUNT")) {
            rule.count = setting.toInt(&ok);
        } else if (key == QLatin1String("UNTIL")) {
            rule.until = setting;
        } else if (key == QLatin1String("BYDAY")) {
            rule.byDay = setting.split(QLatin1Char(','), QString::SkipEmptyParts);
        } else if (key == QLatin1String("BYMONTHDAY")) {
            for (const QString &day : setting.split(QLatin1Char(','), QString::SkipEmptyParts)) {
                rule.byMonthDay.append(day.toInt(&ok));
                if (!ok)
                    return Rule();
            }
        } else if (key == QLatin1String("BYMONTH")) {
            for (const QString &month : setting.split(QLatin1Char(','), QString::SkipEmptyParts)) {
                rule.byMonth.append(month.toInt(&ok));
                if (!ok)
                    return Rule();
            }
        } else if (key == QLatin1String("BYSETPOS")) {
            for (const QString &pos : setting.split(QLatin1Char(','), QString::SkipEmptyParts)) {
                rule.bySetPos.append(pos.toInt(&ok));
                if (!ok)
                    return Rule();
            }
        } else if (key == QLatin1String("WKST")) {
            rule.weekStart = setting;
        } else {
            // A part Askare does not know would make the days wrong, so the
            // whole rule is left to the dates the file holds.
            return Rule();
        }

        if (!ok)
            return Rule();
    }
    return rule;
}

bool isValid(const Rule &rule)
{
    if (!isFrequency(rule.freq) || rule.interval < 1 || rule.count < 0)
        return false;
    if (rule.weekStart.size() != 2 || weekdayOf(rule.weekStart) == 0)
        return false;
    if (!rule.until.isEmpty() && !dayFromStamp(rule.until).isValid())
        return false;
    for (const QString &entry : rule.byDay) {
        if (entry.size() < 2 || weekdayOf(entry.right(2)) == 0)
            return false;
        if (hasPrefix(entry)) {
            bool ok = true;
            const int ordinal = entry.left(entry.size() - 2).toInt(&ok);
            if (!ok || ordinal == 0 || ordinal > 53 || ordinal < -53)
                return false;
        }
    }
    for (int day : rule.byMonthDay) {
        if (day == 0 || day > 31 || day < -31)
            return false;
    }
    for (int month : rule.byMonth) {
        if (month < 1 || month > 12)
            return false;
    }
    for (int position : rule.bySetPos) {
        if (position == 0 || position > 366 || position < -366)
            return false;
    }
    return true;
}

// The editor offers a frequency, an interval, an end, plain weekdays for a
// weekly rule, and the day and month the task already falls on. Anything else
// would be lost when it wrote the rule back.
bool isEditable(const Rule &rule)
{
    if (!isValid(rule) || !rule.bySetPos.isEmpty())
        return false;
    // The editor offers one end, not both at once.
    if (rule.count > 0 && !rule.until.isEmpty())
        return false;
    for (const QString &entry : rule.byDay) {
        if (hasPrefix(entry))
            return false;
    }
    if (rule.freq != QLatin1String("WEEKLY") && !rule.byDay.isEmpty())
        return false;
    if (rule.freq != QLatin1String("MONTHLY") && rule.freq != QLatin1String("YEARLY")
            && !rule.byMonthDay.isEmpty()) {
        return false;
    }
    if (rule.freq != QLatin1String("YEARLY") && !rule.byMonth.isEmpty())
        return false;
    return true;
}

QString serialise(const Rule &rule)
{
    if (!isValid(rule))
        return QString();

    QStringList parts;
    parts.append(QStringLiteral("FREQ=") + rule.freq);
    if (rule.interval > 1)
        parts.append(QStringLiteral("INTERVAL=") + QString::number(rule.interval));
    if (rule.count > 0)
        parts.append(QStringLiteral("COUNT=") + QString::number(rule.count));
    if (!rule.until.isEmpty())
        parts.append(QStringLiteral("UNTIL=") + rule.until);
    if (!rule.byDay.isEmpty())
        parts.append(QStringLiteral("BYDAY=") + rule.byDay.join(QLatin1Char(',')));
    if (!rule.byMonthDay.isEmpty()) {
        QStringList days;
        for (int day : rule.byMonthDay)
            days.append(QString::number(day));
        parts.append(QStringLiteral("BYMONTHDAY=") + days.join(QLatin1Char(',')));
    }
    if (!rule.byMonth.isEmpty()) {
        QStringList months;
        for (int month : rule.byMonth)
            months.append(QString::number(month));
        parts.append(QStringLiteral("BYMONTH=") + months.join(QLatin1Char(',')));
    }
    if (!rule.bySetPos.isEmpty()) {
        QStringList positions;
        for (int position : rule.bySetPos)
            positions.append(QString::number(position));
        parts.append(QStringLiteral("BYSETPOS=") + positions.join(QLatin1Char(',')));
    }
    if (rule.weekStart != QLatin1String("MO"))
        parts.append(QStringLiteral("WKST=") + rule.weekStart);
    return parts.join(QLatin1Char(';'));
}

QList<QDate> days(const Rule &rule, const QDate &anchor, const QDate &last, int limit)
{
    QList<QDate> out;
    if (!isValid(rule) || !anchor.isValid() || !last.isValid() || limit <= 0)
        return out;
    if (anchor > last)
        return out;

    out.append(anchor);
    const QDate until = dayFromStamp(rule.until);
    const QDate end = until.isValid() && until < last ? until : last;
    int produced = 1;
    QDate period = periodStart(rule, anchor);
    for (int guard = 0; guard < kMaxPeriods && out.size() < limit; ++guard) {
        for (const QDate &day : namedDays(rule, anchor, period)) {
            if (day <= anchor || day > end)
                continue;
            if (rule.count > 0 && produced >= rule.count)
                return out;
            out.append(day);
            ++produced;
            if (out.size() >= limit)
                return out;
        }
        period = nextPeriod(rule, period);
        if (period > end)
            break;
    }
    return out;
}

QDate firstAfter(const Rule &rule, const QDate &anchor, const QDate &day)
{
    if (!isValid(rule) || !anchor.isValid() || !day.isValid())
        return QDate();

    const QDate until = dayFromStamp(rule.until);
    int produced = 1;
    QDate period = periodStart(rule, anchor);
    for (int guard = 0; guard < kMaxPeriods; ++guard) {
        if (until.isValid() && period > until)
            return QDate();
        for (const QDate &candidate : namedDays(rule, anchor, period)) {
            if (candidate <= anchor)
                continue;
            if (until.isValid() && candidate > until)
                return QDate();
            if (rule.count > 0 && produced >= rule.count)
                return QDate();
            if (candidate > day)
                return candidate;
            ++produced;
        }
        period = nextPeriod(rule, period);
        if (period.year() > 9998)
            return QDate();
    }
    return QDate();
}

QString describe(const Rule &rule)
{
    if (!isValid(rule))
        return QString();

    QString text = frequencyText(rule);
    const QString days = daysText(rule);
    if (!days.isEmpty())
        text = QCoreApplication::translate("Recurrence", "%1, %2").arg(text, days);
    const QString end = endText(rule);
    if (!end.isEmpty())
        text = QCoreApplication::translate("Recurrence", "%1, %2").arg(text, end);
    return text;
}

QDate dayOf(const QString &stamp)
{
    return dayFromStamp(stamp);
}

} // namespace Recurrence
