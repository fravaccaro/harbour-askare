#include "ics.h"

#include <QDate>
#include <QDateTime>
#include <QRegularExpression>
#include <QStringList>
#include <QTime>
#include <QUuid>
#include <QVector>

#include "recurrence.h"

namespace {

const char *kKnown[] = {
    "UID", "SUMMARY", "DESCRIPTION", "LOCATION", "URL", "CATEGORIES", "STATUS",
    "COMPLETED", "DTSTART", "DUE", "PRIORITY", "PERCENT-COMPLETE", "DTSTAMP",
    "RRULE", "RDATE", "EXDATE"
};

const int kKnownCount = sizeof(kKnown) / sizeof(kKnown[0]);

// A point in time the user picks by day, so it is written as a date unless a
// time of day was set. A RECURRENCE-ID carries the same value type as the
// DTSTART it names, so it follows the same rule.
bool isDateOrTime(const QString &name)
{
    return name == QLatin1String("DUE") || name == QLatin1String("DTSTART")
            || name == QLatin1String("RECURRENCE-ID");
}

bool isKnown(const QString &name)
{
    for (int i = 0; i < kKnownCount; ++i) {
        if (name == QLatin1String(kKnown[i]))
            return true;
    }
    return false;
}

QString foldedLine(const QString &line)
{
    if (line.size() <= 75)
        return line;

    QString out = line.left(75);
    int index = 75;
    while (index < line.size()) {
        out += QStringLiteral("\r\n ");
        out += line.mid(index, 74);
        index += 74;
    }
    return out;
}

QString fieldLine(const QString &name, const QString &value)
{
    if (value.isEmpty())
        return QString();
    if (isDateOrTime(name) && !value.contains(QLatin1Char('T')))
        return name + QStringLiteral(";VALUE=DATE:") + value.left(8);
    if (name == QLatin1String("SUMMARY") || name == QLatin1String("DESCRIPTION"))
        return name + QLatin1Char(':') + Ics::escape(value);
    return name + QLatin1Char(':') + value;
}

void appendLine(QStringList *lines, const QString &line)
{
    if (!line.isEmpty())
        lines->append(line);
}

// RFC 5545 asks a VTODO to give DUE and DTSTART the same value type, so a
// server rejects a pair where one names a time of day and the other a bare
// day. True when both are set and at least one carries a time.
bool datePairNeedsTime(const QStringList &lines)
{
    bool haveStart = false;
    bool haveDue = false;
    bool anyTime = false;
    for (const QString &line : lines) {
        const QString name = Ics::propertyName(line);
        if (!isDateOrTime(name))
            continue;
        const QString value = Ics::propertyValue(line);
        if (value.isEmpty())
            continue;
        haveStart = haveStart || name == QLatin1String("DTSTART");
        haveDue = haveDue || name == QLatin1String("DUE");
        anyTime = anyTime || value.contains(QLatin1Char('T'));
    }
    return haveStart && haveDue && anyTime;
}

// A date-only moment lifted to the start of its day, so it can share a
// value type with a partner that names a time. Anything else is left as is.
QString alignedMoment(const QString &value, bool needsTime)
{
    if (!needsTime || value.isEmpty() || value.contains(QLatin1Char('T')))
        return value;
    return value.left(8) + QStringLiteral("T000000");
}

// Minutes before the due time, or -1 when the trigger is absolute, points
// after the due time, or cannot be read. Such alarms are left untouched.
int durationToMinutes(const QString &value)
{
    const QRegularExpression pattern(
        QStringLiteral("^(-)?P(?:(\\d+)W)?(?:(\\d+)D)?"
                       "(?:T(?:(\\d+)H)?(?:(\\d+)M)?(?:(\\d+)S)?)?$"));
    const QRegularExpressionMatch match = pattern.match(value.trimmed());
    if (!match.hasMatch())
        return -1;

    const int minutes = match.captured(2).toInt() * 7 * 24 * 60
            + match.captured(3).toInt() * 24 * 60
            + match.captured(4).toInt() * 60
            + match.captured(5).toInt()
            + match.captured(6).toInt() / 60;
    if (minutes == 0)
        return 0;
    return match.captured(1).isEmpty() ? -1 : minutes;
}

QString minutesToDuration(int minutes)
{
    if (minutes <= 0)
        return QStringLiteral("PT0S");
    if (minutes % (24 * 60) == 0)
        return QStringLiteral("-P%1D").arg(minutes / (24 * 60));
    if (minutes % 60 == 0)
        return QStringLiteral("-PT%1H").arg(minutes / 60);
    return QStringLiteral("-PT%1M").arg(minutes);
}

// RELATED-TO may appear several times with different link types, so only the
// parent entry belongs to Askare. A missing RELTYPE means PARENT.
bool isParentLink(const QString &line)
{
    if (Ics::propertyName(line) != QLatin1String("RELATED-TO"))
        return false;

    const int colon = line.indexOf(QLatin1Char(':'));
    const QString params = colon < 0 ? line : line.left(colon);
    return !params.contains(QLatin1String("RELTYPE="))
            || params.contains(QLatin1String("RELTYPE=PARENT"));
}

QString parentLine(const TodoFields &fields)
{
    if (fields.parentUid.isEmpty())
        return QString();

    return QStringLiteral("RELATED-TO;RELTYPE=PARENT:") + fields.parentUid;
}

bool isSubComponentStart(const QString &line)
{
    return line.startsWith(QLatin1String("BEGIN:"));
}

bool isSubComponentEnd(const QString &line)
{
    return line.startsWith(QLatin1String("END:"));
}

// An alarm Askare can represent: a display alarm with a relative trigger.
bool isManagedAlarm(const QStringList &block)
{
    if (block.isEmpty() || !block.first().startsWith(QLatin1String("BEGIN:VALARM")))
        return false;

    for (const QString &line : block) {
        if (Ics::propertyName(line) == QLatin1String("TRIGGER"))
            return durationToMinutes(Ics::propertyValue(line)) >= 0;
    }
    return false;
}

QStringList alarmBlock(const TodoFields &fields)
{
    QStringList block;
    if (fields.reminder < 0)
        return block;

    const QString text = fields.summary.isEmpty() ? QStringLiteral("Askare")
                                                  : Ics::escape(fields.summary);
    block << QStringLiteral("BEGIN:VALARM")
          << QStringLiteral("ACTION:DISPLAY")
          << QStringLiteral("DESCRIPTION:") + text
          << QStringLiteral("TRIGGER;RELATED=END:") + minutesToDuration(fields.reminder)
          << QStringLiteral("END:VALARM");
    return block;
}

// Where each VTODO of a resource begins and ends. A repeating task may hold
// several: the master, and one component per occurrence that overrides it.
struct Span
{
    int begin;
    int end;
};

QVector<Span> todoSpans(const QStringList &lines)
{
    QVector<Span> spans;
    int begin = -1;
    for (int i = 0; i < lines.size(); ++i) {
        if (lines.at(i).startsWith(QLatin1String("BEGIN:VTODO"))) {
            begin = i;
        } else if (begin >= 0 && lines.at(i).startsWith(QLatin1String("END:VTODO"))) {
            Span span;
            span.begin = begin;
            span.end = i;
            spans.append(span);
            begin = -1;
        }
    }
    return spans;
}

bool hasOverride(const QStringList &lines, const Span &span)
{
    for (int i = span.begin; i <= span.end; ++i) {
        if (Ics::propertyName(lines.at(i)) == QLatin1String("RECURRENCE-ID"))
            return true;
    }
    return false;
}

int masterSpan(const QStringList &lines, const QVector<Span> &spans)
{
    for (int i = 0; i < spans.size(); ++i) {
        if (!hasOverride(lines, spans.at(i)))
            return i;
    }
    return -1;
}

QStringList blockOf(const QStringList &lines, const Span &span)
{
    return lines.mid(span.begin, span.end - span.begin + 1);
}

QStringList masterBlock(const QStringList &lines)
{
    const QVector<Span> spans = todoSpans(lines);
    const int master = masterSpan(lines, spans);
    if (master < 0)
        return QStringList();
    return blockOf(lines, spans.at(master));
}

QString blockValue(const QStringList &block, const QString &name)
{
    for (const QString &line : block) {
        if (Ics::propertyName(line) == name)
            return Ics::propertyValue(line);
    }
    return QString();
}

QString valueOrEmpty(const TodoFields &fields, const QString &name)
{
    if (name == QLatin1String("UID"))
        return fields.uid;
    // SUMMARY and DESCRIPTION are escaped by fieldLine(), which is where every
    // text line is written. Escaping them here as well turned a line break into
    // the two characters "\n" on every rewrite.
    if (name == QLatin1String("SUMMARY"))
        return fields.summary;
    if (name == QLatin1String("DESCRIPTION"))
        return fields.description;
    // LOCATION is a text value, so it is escaped here and written verbatim by
    // fieldLine. URL is a URI and passes through unescaped.
    if (name == QLatin1String("LOCATION"))
        return Ics::escape(fields.location);
    if (name == QLatin1String("URL"))
        return fields.url;
    // The tags are escaped one by one and joined, so the commas that separate
    // them stay apart from any comma inside a tag.
    if (name == QLatin1String("CATEGORIES"))
        return Ics::joinCategories(fields.tags);
    if (name == QLatin1String("STATUS"))
        return fields.status;
    if (name == QLatin1String("COMPLETED"))
        return fields.completed;
    if (name == QLatin1String("DTSTART"))
        return fields.start;
    if (name == QLatin1String("DUE"))
        return fields.due;
    if (name == QLatin1String("PRIORITY"))
        return fields.priority > 0 ? QString::number(fields.priority) : QString();
    if (name == QLatin1String("PERCENT-COMPLETE"))
        return fields.percent > 0 ? QString::number(fields.percent) : QString();
    if (name == QLatin1String("DTSTAMP"))
        return Ics::nowStamp();
    if (name == QLatin1String("RRULE"))
        return fields.rrule;
    if (name == QLatin1String("RDATE"))
        return fields.rdate;
    if (name == QLatin1String("EXDATE"))
        return fields.exdate;
    return QString();
}

// What a backslash followed by this letter stands for, or a null QChar when
// the two are no escape any standard defines.
QChar escapedValue(const QChar &letter)
{
    if (letter == QLatin1Char('n') || letter == QLatin1Char('N'))
        return QLatin1Char('\n');
    if (letter == QLatin1Char('\\') || letter == QLatin1Char(',')
            || letter == QLatin1Char(';'))
        return letter;
    return QChar();
}

// Keeps the tags a task names only once, whichever line they arrived on.
void appendTags(TodoFields *fields, const QStringList &tags)
{
    for (const QString &tag : tags) {
        if (!fields->tags.contains(tag, Qt::CaseInsensitive))
            fields->tags.append(tag);
    }
}

void applyLine(TodoFields *fields, const QString &name, const QString &value)
{
    if (name == QLatin1String("UID"))
        fields->uid = value;
    else if (name == QLatin1String("SUMMARY"))
        fields->summary = Ics::singleLine(Ics::unescape(value));
    else if (name == QLatin1String("DESCRIPTION"))
        fields->description = Ics::unescape(value);
    else if (name == QLatin1String("LOCATION"))
        fields->location = Ics::unescape(value);
    else if (name == QLatin1String("URL"))
        fields->url = value;
    // A VTODO may carry more than one CATEGORIES line; together they name the
    // whole set of tags.
    else if (name == QLatin1String("CATEGORIES"))
        appendTags(fields, Ics::splitCategories(value));
    else if (name == QLatin1String("STATUS"))
        fields->status = value;
    else if (name == QLatin1String("COMPLETED"))
        fields->completed = value;
    else if (name == QLatin1String("DTSTART"))
        fields->start = value;
    else if (name == QLatin1String("DUE"))
        fields->due = value;
    else if (name == QLatin1String("PRIORITY"))
        fields->priority = value.toInt();
    else if (name == QLatin1String("PERCENT-COMPLETE"))
        fields->percent = value.toInt();
    else if (name == QLatin1String("RRULE"))
        fields->rrule = value;
    else if (name == QLatin1String("RDATE"))
        fields->rdate = value;
    else if (name == QLatin1String("EXDATE"))
        fields->exdate = value;
    else if (name == QLatin1String("RECURRENCE-ID"))
        fields->recurrenceId = value;
}

// The calendar days a property names, in the compact form a task is kept by.
QStringList namedDays(const QString &value)
{
    QStringList out;
    for (const QString &part : value.split(QLatin1Char(','), QString::SkipEmptyParts)) {
        const QDate day = Recurrence::dayOf(part.trimmed());
        if (day.isValid())
            out.append(day.toString(QStringLiteral("yyyyMMdd")));
    }
    return out;
}

bool namesDay(const QStringList &days, const QDate &day)
{
    return days.contains(day.toString(QStringLiteral("yyyyMMdd")));
}

QDate anchorDayOf(const TodoFields &fields)
{
    const QDate start = Recurrence::dayOf(fields.start);
    return start.isValid() ? start : Recurrence::dayOf(fields.due);
}

// The day a stamp names, moved to another while its time and value type stay.
QString stampOnDay(const QString &stamp, const QDate &day)
{
    if (stamp.size() < 8 || !day.isValid())
        return QString();
    return day.toString(QStringLiteral("yyyyMMdd")) + stamp.mid(8);
}

Ics::Occurrence occurrenceOnDay(const TodoFields &fields, const QDate &anchor,
                                const QDate &day)
{
    Ics::Occurrence out;
    const QDate dueDay = Recurrence::dayOf(fields.due);
    if (dueDay.isValid())
        out.due = stampOnDay(fields.due, dueDay.addDays(anchor.daysTo(day)));
    if (!fields.start.isEmpty())
        out.start = stampOnDay(fields.start, day);
    out.valid = true;
    return out;
}

// The days that no longer count as open: an occurrence an override completed
// or cancelled, and one an EXDATE took away.
QStringList closedDays(const QString &ics)
{
    const QStringList lines = Ics::unfold(ics).split(QLatin1Char('\n'), QString::SkipEmptyParts);
    const QVector<Span> spans = todoSpans(lines);
    QStringList out;
    for (const Span &span : spans) {
        if (!hasOverride(lines, span))
            continue;
        const QStringList block = blockOf(lines, span);
        const QString status = blockValue(block, QStringLiteral("STATUS"));
        if (!Ics::isCompleted(status) && !Ics::isCancelled(status))
            continue;
        const QDate day = Recurrence::dayOf(blockValue(block, QStringLiteral("RECURRENCE-ID")));
        if (day.isValid())
            out.append(day.toString(QStringLiteral("yyyyMMdd")));
    }
    return out;
}

// The next day the series names, whether the rule or a dated occurrence gives it.
QDate nextNamedDay(const TodoFields &fields, const Recurrence::Rule &rule,
                   const QDate &anchor, const QDate &day)
{
    QDate next;
    if (Recurrence::isValid(rule))
        next = Recurrence::firstAfter(rule, anchor, day);
    for (const QString &stamp : namedDays(fields.rdate)) {
        const QDate extra = Recurrence::dayOf(stamp);
        if (extra.isValid() && extra > day && (!next.isValid() || extra < next))
            next = extra;
    }
    return next;
}

QDate nextOpenDay(const TodoFields &fields, const Recurrence::Rule &rule,
                  const QDate &anchor, const QDate &day, const QStringList &closed)
{
    QDate next = nextNamedDay(fields, rule, anchor, day);
    for (int step = 0; step < 1000 && next.isValid() && namesDay(closed, next); ++step)
        next = nextNamedDay(fields, rule, anchor, next);
    return next;
}

// The first occurrence of a series that is still open, with the master fields
// the file holds. Invalid when the task does not repeat or every occurrence is
// behind it.
Ics::Occurrence firstOpenOccurrence(const TodoFields &fields, const QString &ics)
{
    if (Ics::isCompleted(fields.status) || Ics::isCancelled(fields.status))
        return Ics::Occurrence();

    const QDate anchor = anchorDayOf(fields);
    const Recurrence::Rule rule = Recurrence::parse(fields.rrule);
    if (!anchor.isValid() || (!Recurrence::isValid(rule) && fields.rdate.isEmpty()))
        return Ics::Occurrence();

    const QStringList closed = closedDays(ics) + namedDays(fields.exdate);
    QDate day = anchor;
    for (int step = 0; step < 1000 && day.isValid(); ++step) {
        if (!namesDay(closed, day))
            return occurrenceOnDay(fields, anchor, day);
        day = nextNamedDay(fields, rule, anchor, day);
    }
    return Ics::Occurrence();
}

QStringList overrideBlock(const TodoFields &fields, const Ics::Occurrence &occurrence)
{
    const QString recurrenceId = occurrence.start.isEmpty() ? occurrence.due
                                                           : occurrence.start;
    QStringList block;
    block << QStringLiteral("BEGIN:VTODO");
    appendLine(&block, fieldLine(QStringLiteral("UID"), fields.uid));
    appendLine(&block, fieldLine(QStringLiteral("RECURRENCE-ID"), recurrenceId));
    appendLine(&block, fieldLine(QStringLiteral("DTSTAMP"), Ics::nowStamp()));
    appendLine(&block, fieldLine(QStringLiteral("SUMMARY"), fields.summary));
    appendLine(&block, fieldLine(QStringLiteral("DTSTART"), occurrence.start));
    appendLine(&block, fieldLine(QStringLiteral("DUE"), occurrence.due));
    block << QStringLiteral("STATUS:COMPLETED")
          << QStringLiteral("PERCENT-COMPLETE:100")
          << QStringLiteral("COMPLETED:") + Ics::nowStamp()
          << QStringLiteral("END:VTODO");
    return block;
}

QString appendTodo(const QString &ics, const QStringList &block)
{
    QStringList lines = Ics::unfold(ics).split(QLatin1Char('\n'), QString::SkipEmptyParts);
    const int end = lines.lastIndexOf(QStringLiteral("END:VCALENDAR"));
    const int at = end >= 0 ? end : lines.size();
    for (int i = 0; i < block.size(); ++i)
        lines.insert(at + i, block.at(i));
    return Ics::fold(lines.join(QLatin1Char('\n')));
}

// A rolled-forward COUNT names the occurrences still to come, so it shrinks by
// the one just done. A rule without one is kept byte for byte.
QString shorterRule(const QString &value)
{
    Recurrence::Rule rule = Recurrence::parse(value);
    if (!Recurrence::isValid(rule) || rule.count <= 1)
        return value;
    --rule.count;
    return Recurrence::serialise(rule);
}

int closedOverrideOnDay(const QStringList &lines, const QVector<Span> &spans,
                        const QDate &day)
{
    if (!day.isValid())
        return -1;
    for (int i = 0; i < spans.size(); ++i) {
        if (!hasOverride(lines, spans.at(i)))
            continue;
        const QStringList block = blockOf(lines, spans.at(i));
        const QString status = blockValue(block, QStringLiteral("STATUS"));
        if (!Ics::isCompleted(status) && !Ics::isCancelled(status))
            continue;
        const QDate candidate = Recurrence::dayOf(
                    blockValue(block, QStringLiteral("RECURRENCE-ID")));
        if (candidate == day)
            return i;
    }
    return -1;
}

}

namespace Ics {

QString unfold(const QString &text)
{
    QString normalized = text;
    normalized.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    normalized.replace(QLatin1Char('\r'), QLatin1Char('\n'));
    normalized.replace(QStringLiteral("\n "), QString());
    normalized.replace(QStringLiteral("\n\t"), QString());
    return normalized;
}

QString fold(const QString &text)
{
    const QStringList lines = text.split(QLatin1Char('\n'), QString::SkipEmptyParts);
    QStringList folded;
    for (const QString &line : lines)
        folded.append(foldedLine(line));
    return folded.join(QStringLiteral("\r\n")) + QStringLiteral("\r\n");
}

// One left-to-right pass: a run of replaces reads the first backslash of an
// escaped backslash as the start of the next escape, so "\\n" came out as a
// stray backslash and a line break instead of a backslash and an "n".
QString unescape(const QString &value)
{
    QString out;
    out.reserve(value.size());
    for (int i = 0; i < value.size(); ++i) {
        const QChar letter = value.at(i);
        const QChar escaped = letter == QLatin1Char('\\') && i + 1 < value.size()
                ? escapedValue(value.at(i + 1)) : QChar();
        // A backslash that escapes nothing stands for itself, so a value some
        // other client wrote unescaped loses nothing here.
        if (escaped.isNull()) {
            out += letter;
            continue;
        }
        out += escaped;
        ++i;
    }
    return out;
}

QString escape(const QString &value)
{
    QString out = value;
    out.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
    out.replace(QLatin1Char(';'), QStringLiteral("\\;"));
    out.replace(QLatin1Char(','), QStringLiteral("\\,"));
    out.replace(QLatin1Char('\n'), QStringLiteral("\\n"));
    return out;
}

QString singleLine(const QString &value)
{
    QString out = value;
    out.replace(QLatin1Char('\n'), QLatin1Char(' '));
    return out.simplified();
}

QString propertyName(const QString &line)
{
    const int colon = line.indexOf(QLatin1Char(':'));
    const QString head = colon >= 0 ? line.left(colon) : line;
    const int semi = head.indexOf(QLatin1Char(';'));
    return (semi >= 0 ? head.left(semi) : head).toUpper();
}

QString propertyValue(const QString &line)
{
    const int colon = line.indexOf(QLatin1Char(':'));
    if (colon < 0)
        return QString();

    return line.mid(colon + 1);
}

// CATEGORIES holds several text values on one line, so only a comma that is
// not escaped separates two tags. An escaped one belongs to the tag itself.
QStringList splitCategories(const QString &value)
{
    QStringList out;
    QString current;
    for (int i = 0; i < value.size(); ++i) {
        const QChar letter = value.at(i);
        if (letter == QLatin1Char('\\') && i + 1 < value.size()) {
            current += letter;
            current += value.at(++i);
            continue;
        }
        if (letter == QLatin1Char(',')) {
            out.append(unescape(current).trimmed());
            current.clear();
            continue;
        }
        current += letter;
    }
    out.append(unescape(current).trimmed());
    out.removeAll(QString());
    return out;
}

QString joinCategories(const QStringList &tags)
{
    QStringList escaped;
    for (const QString &tag : tags) {
        if (!tag.trimmed().isEmpty())
            escaped.append(escape(tag.trimmed()));
    }
    return escaped.join(QLatin1Char(','));
}

TodoFields parse(const QString &ics)
{
    TodoFields fields;
    fields.priority = 0;
    fields.percent = 0;
    fields.reminder = -1;
    fields.tags.clear();
    const QStringList lines = unfold(ics).split(QLatin1Char('\n'), QString::SkipEmptyParts);
    int depth = 0;
    for (const QString &line : masterBlock(lines)) {
        if (isSubComponentStart(line)) {
            ++depth;
            continue;
        }
        if (isSubComponentEnd(line)) {
            depth = depth > 0 ? depth - 1 : 0;
            continue;
        }
        // Properties of a nested VALARM must not be read as the task's own.
        if (depth > 1) {
            if (fields.reminder < 0 && propertyName(line) == QLatin1String("TRIGGER"))
                fields.reminder = durationToMinutes(propertyValue(line));
            continue;
        }
        // The link type lives in the parameters, so this needs the whole line.
        if (isParentLink(line)) {
            if (fields.parentUid.isEmpty())
                fields.parentUid = propertyValue(line);
            continue;
        }
        applyLine(&fields, propertyName(line), propertyValue(line));
    }
    return fields;
}

void appendMissing(QStringList *out, QStringList *seen, const TodoFields &fields)
{
    for (int i = 0; i < kKnownCount; ++i) {
        const QString name = QLatin1String(kKnown[i]);
        if (seen->contains(name))
            continue;
        const QString next = fieldLine(name, valueOrEmpty(fields, name));
        if (!next.isEmpty())
            out->append(next);
    }
}

// One VTODO rewritten from the fields, its own subcomponents kept. The alarm
// Askare manages is rebuilt; every other one stays as it was written.
QStringList rewriteTodo(const QStringList &block, const TodoFields &fields)
{
    QStringList out;
    QStringList seen;
    QStringList nested;
    QStringList kept;
    bool replacedAlarm = false;
    int depth = 0;
    for (const QString &line : block) {
        if (line.startsWith(QLatin1String("BEGIN:VTODO"))) {
            out.append(line);
            continue;
        }
        if (depth == 0 && isSubComponentStart(line)) {
            depth = 1;
            nested.clear();
            nested.append(line);
            continue;
        }
        if (depth > 0) {
            nested.append(line);
            if (isSubComponentStart(line))
                ++depth;
            else if (isSubComponentEnd(line))
                --depth;
            if (depth == 0) {
                if (!replacedAlarm && isManagedAlarm(nested))
                    replacedAlarm = true;
                else
                    kept.append(nested);
                nested.clear();
            }
            continue;
        }
        if (line.startsWith(QLatin1String("END:VTODO"))) {
            // A VTODO body is properties first, then its alarms.
            appendMissing(&out, &seen, fields);
            appendLine(&out, parentLine(fields));
            out.append(kept);
            out.append(alarmBlock(fields));
            out.append(line);
            continue;
        }
        // Only the parent link is rebuilt; other link types pass through.
        if (isParentLink(line))
            continue;
        const QString name = propertyName(line);
        if (isKnown(name)) {
            if (seen.contains(name))
                continue;
            seen.append(name);
            const QString next = fieldLine(name, valueOrEmpty(fields, name));
            if (!next.isEmpty())
                out.append(next);
            continue;
        }
        out.append(line);
    }
    return out;
}

// Only the master takes the fields on. An occurrence an override marks done
// is another client's record of it, and is left byte for byte as it arrived.
QString rewrite(const QString &ics, const TodoFields &fields)
{
    const QStringList lines = unfold(ics).split(QLatin1Char('\n'), QString::SkipEmptyParts);
    const QVector<Span> spans = todoSpans(lines);
    const int master = masterSpan(lines, spans);
    if (master < 0)
        return fold(lines.join(QLatin1Char('\n')));

    const Span span = spans.at(master);
    QStringList out;
    for (int i = 0; i < span.begin; ++i)
        out.append(lines.at(i));
    out.append(rewriteTodo(blockOf(lines, span), fields));
    for (int i = span.end + 1; i < lines.size(); ++i)
        out.append(lines.at(i));
    return fold(out.join(QLatin1Char('\n')));
}


// A series that stops repeating keeps the master, not the records of its
// occurrences: those name days the file no longer holds.
QString withoutOverrides(const QString &ics)
{
    const QStringList lines = unfold(ics).split(QLatin1Char('\n'), QString::SkipEmptyParts);
    const QVector<Span> spans = todoSpans(lines);
    const int master = masterSpan(lines, spans);
    if (master < 0)
        return fold(lines.join(QLatin1Char('\n')));

    QStringList out;
    int copied = 0;
    for (int i = 0; i < spans.size(); ++i) {
        if (i == master)
            continue;
        const Span span = spans.at(i);
        for (int line = copied; line < span.begin; ++line)
            out.append(lines.at(line));
        copied = span.end + 1;
    }
    for (int line = copied; line < lines.size(); ++line)
        out.append(lines.at(line));
    return fold(out.join(QLatin1Char('\n')));
}

QString normalize(const QString &ics)
{
    const QStringList lines = unfold(ics).split(QLatin1Char('\n'), QString::SkipEmptyParts);
    const bool needsTime = datePairNeedsTime(lines);
    QStringList out;
    for (const QString &line : lines) {
        const QString name = propertyName(line);
        if (isDateOrTime(name))
            out.append(fieldLine(name, alignedMoment(propertyValue(line), needsTime)));
        else
            out.append(line);
    }
    return fold(out.join(QLatin1Char('\n')));
}

QString create(const TodoFields &fields)
{
    TodoFields copy = fields;
    if (copy.uid.isEmpty())
        copy.uid = newUid();

    QStringList lines;
    const QString stamp = nowStamp();
    lines << QStringLiteral("BEGIN:VCALENDAR")
          << QStringLiteral("VERSION:2.0")
          << QStringLiteral("PRODID:-//Askare//Askare//EN")
          << QStringLiteral("CALSCALE:GREGORIAN")
          << QStringLiteral("BEGIN:VTODO");
    appendLine(&lines, fieldLine(QStringLiteral("UID"), copy.uid));
    appendLine(&lines, fieldLine(QStringLiteral("DTSTAMP"), stamp));
    appendLine(&lines, fieldLine(QStringLiteral("CREATED"), stamp));
    appendLine(&lines, fieldLine(QStringLiteral("LAST-MODIFIED"), stamp));
    appendLine(&lines, fieldLine(QStringLiteral("SUMMARY"), copy.summary));
    appendLine(&lines, fieldLine(QStringLiteral("DESCRIPTION"), copy.description));
    appendLine(&lines, fieldLine(QStringLiteral("LOCATION"), escape(copy.location)));
    appendLine(&lines, fieldLine(QStringLiteral("URL"), copy.url));
    appendLine(&lines, fieldLine(QStringLiteral("CATEGORIES"), joinCategories(copy.tags)));
    appendLine(&lines, fieldLine(QStringLiteral("STATUS"), copy.status));
    appendLine(&lines, fieldLine(QStringLiteral("COMPLETED"), copy.completed));
    appendLine(&lines, fieldLine(QStringLiteral("DTSTART"), copy.start));
    appendLine(&lines, fieldLine(QStringLiteral("DUE"), copy.due));
    appendLine(&lines, fieldLine(QStringLiteral("RRULE"), copy.rrule));
    appendLine(&lines, fieldLine(QStringLiteral("RDATE"), copy.rdate));
    appendLine(&lines, fieldLine(QStringLiteral("EXDATE"), copy.exdate));
    appendLine(&lines, fieldLine(QStringLiteral("PRIORITY"),
                                 copy.priority > 0 ? QString::number(copy.priority)
                                                   : QString()));
    appendLine(&lines, fieldLine(QStringLiteral("PERCENT-COMPLETE"),
                                 copy.percent > 0 ? QString::number(copy.percent)
                                                  : QString()));
    appendLine(&lines, parentLine(copy));
    lines << alarmBlock(copy)
          << QStringLiteral("END:VTODO")
          << QStringLiteral("END:VCALENDAR");
    return fold(lines.join(QLatin1Char('\n')));
}

QString nowStamp()
{
    const QDateTime now = QDateTime::currentDateTimeUtc();
    return now.toString(QStringLiteral("yyyyMMdd")) + QLatin1Char('T')
            + now.toString(QStringLiteral("HHmmss")) + QLatin1Char('Z');
}

QString newUid()
{
    return QUuid::createUuid().toString().remove(QLatin1Char('{')).remove(QLatin1Char('}'));
}

QString dueFromDate(const QString &isoDate)
{
    return QString(isoDate).remove(QLatin1Char('-'));
}

QString dueFromDateTime(const QString &isoDate, const QString &time)
{
    const QString date = dueFromDate(isoDate);
    if (date.isEmpty() || time.isEmpty())
        return date;

    return date + QLatin1Char('T') + QString(time).remove(QLatin1Char(':'))
            + QStringLiteral("00");
}

QString dateFromDue(const QString &due)
{
    if (due.size() < 8)
        return QString();

    return due.left(4) + QLatin1Char('-') + due.mid(4, 2) + QLatin1Char('-') + due.mid(6, 2);
}

QString timeFromDue(const QString &due)
{
    const int mark = due.indexOf(QLatin1Char('T'));
    if (mark < 0 || due.size() < mark + 5)
        return QString();

    return due.mid(mark + 1, 2) + QLatin1Char(':') + due.mid(mark + 3, 2);
}

QDateTime dueDateTime(const QString &due)
{
    const QDate date = QDate::fromString(due.left(8), QStringLiteral("yyyyMMdd"));
    if (!date.isValid())
        return QDateTime();

    const int mark = due.indexOf(QLatin1Char('T'));
    if (mark < 0)
        return QDateTime(date, QTime(0, 0));

    const QTime time = QTime::fromString(due.mid(mark + 1, 6), QStringLiteral("HHmmss"));
    QDateTime stamp(date, time.isValid() ? time : QTime(0, 0));
    if (due.endsWith(QLatin1Char('Z'))) {
        stamp.setTimeSpec(Qt::UTC);
        return stamp.toLocalTime();
    }
    return stamp;
}

QDate localDay(const QString &stamp)
{
    const QDateTime moment = dueDateTime(stamp);
    return moment.isValid() ? moment.date() : QDate();
}

QDateTime reminderAt(const QString &due, int minutesBefore)
{
    if (minutesBefore < 0)
        return QDateTime();

    const QDateTime stamp = dueDateTime(due);
    return stamp.isValid() ? stamp.addSecs(-minutesBefore * 60) : QDateTime();
}

bool isCompleted(const QString &status)
{
    return status.compare(QLatin1String("COMPLETED"), Qt::CaseInsensitive) == 0;
}

// A cancelled task asks for nothing further, so the views that answer "what
// needs doing" leave it out just as they leave out a completed one.
bool isCancelled(const QString &status)
{
    return status.compare(QLatin1String("CANCELLED"), Qt::CaseInsensitive) == 0;
}

QString statusFromPercent(int percent)
{
    if (percent >= 100)
        return QStringLiteral("COMPLETED");
    if (percent > 0)
        return QStringLiteral("IN-PROCESS");
    return QStringLiteral("NEEDS-ACTION");
}

int percentFromStatus(const QString &status, int percent)
{
    if (isCompleted(status))
        return 100;
    return percent;
}

Occurrence::Occurrence()
    : valid(false)
{
}

Revision::Revision()
    : valid(false)
{
}

// The master fields and the occurrence the series has reached, read in one
// pass: most tasks do not repeat, and one parse serves both answers.
Standing standing(const QString &ics)
{
    Standing out;
    out.fields = parse(ics);
    out.occurrence = firstOpenOccurrence(out.fields, ics);
    out.repeating = anchorDayOf(out.fields).isValid()
            && (Recurrence::isValid(Recurrence::parse(out.fields.rrule))
                || !out.fields.rdate.isEmpty());
    return out;
}

bool isRecurring(const QString &ics)
{
    return standing(ics).repeating;
}

QString recurrenceText(const TodoFields &fields)
{
    return Recurrence::describe(Recurrence::parse(fields.rrule));
}

// One occurrence is done: it is written beside the master as an override, and
// the master moves on to the next, or closes when that was the last.
Revision completion(const QString &ics)
{
    Revision out;
    const TodoFields fields = parse(ics);
    const Occurrence open = firstOpenOccurrence(fields, ics);
    const QDate anchor = anchorDayOf(fields);
    const QDate done = Recurrence::dayOf(open.start.isEmpty() ? open.due : open.start);
    if (!open.valid || !done.isValid())
        return out;

    const QDate next = nextOpenDay(fields, Recurrence::parse(fields.rrule), anchor,
                                   done, closedDays(ics) + namedDays(fields.exdate));
    TodoFields master = fields;
    if (next.isValid()) {
        const Occurrence following = occurrenceOnDay(fields, anchor, next);
        if (!following.start.isEmpty())
            master.start = following.start;
        master.due = following.due;
        master.status = QStringLiteral("NEEDS-ACTION");
        master.percent = 0;
        master.completed.clear();
        master.rrule = shorterRule(master.rrule);
    } else {
        master.status = QStringLiteral("COMPLETED");
        master.percent = 100;
        master.completed = nowStamp();
    }

    out.ics = appendTodo(rewrite(ics, master), overrideBlock(fields, open));
    out.fields = master;
    out.valid = true;
    return out;
}

// The series stops at the occurrence it has reached. The master is closed at
// that occurrence, and the rule stays so reopening can resume it; no override
// is written, since there is no later occurrence to move on to.
Revision seriesCompletion(const QString &ics)
{
    Revision out;
    const TodoFields fields = parse(ics);
    if (isCompleted(fields.status) || isCancelled(fields.status))
        return out;

    const Occurrence open = firstOpenOccurrence(fields, ics);
    if (!open.valid)
        return out;

    TodoFields master = fields;
    if (!open.start.isEmpty())
        master.start = open.start;
    master.due = open.due;
    master.status = QStringLiteral("COMPLETED");
    master.percent = 100;
    master.completed = nowStamp();

    out.ics = rewrite(ics, master);
    out.fields = master;
    out.valid = true;
    return out;
}

// A closed series whose own day carries no completed override was closed as a
// whole. One closed at its last occurrence has that occurrence's override.
bool seriesClosed(const QString &ics)
{
    const TodoFields fields = parse(ics);
    if (!isCompleted(fields.status) && !isCancelled(fields.status))
        return false;
    if (fields.rrule.isEmpty() && fields.rdate.isEmpty())
        return false;

    const QStringList lines = unfold(ics).split(QLatin1Char('\n'), QString::SkipEmptyParts);
    const QVector<Span> spans = todoSpans(lines);
    return closedOverrideOnDay(lines, spans, anchorDayOf(fields)) < 0;
}

// The last completed occurrence is taken back: its override leaves the file and
// the master stands at its dates again. A series closed as a whole has no such
// override, so its master is simply opened again.
Revision reopening(const QString &ics)
{
    Revision out;
    const TodoFields fields = parse(ics);
    if (!isCompleted(fields.status) && !isCancelled(fields.status))
        return out;

    const QStringList lines = unfold(ics).split(QLatin1Char('\n'), QString::SkipEmptyParts);
    const QVector<Span> spans = todoSpans(lines);
    const int current = closedOverrideOnDay(lines, spans, anchorDayOf(fields));

    TodoFields master = fields;
    QStringList kept;
    for (int i = 0; i < lines.size(); ++i) {
        if (current >= 0 && i >= spans.at(current).begin && i <= spans.at(current).end)
            continue;
        kept.append(lines.at(i));
    }

    if (current >= 0) {
        const QStringList block = blockOf(lines, spans.at(current));
        const QString start = blockValue(block, QStringLiteral("DTSTART"));
        const QString due = blockValue(block, QStringLiteral("DUE"));
        if (!start.isEmpty())
            master.start = start;
        if (!due.isEmpty())
            master.due = due;
    }
    master.status = QStringLiteral("NEEDS-ACTION");
    master.percent = 0;
    master.completed.clear();

    out.ics = rewrite(fold(kept.join(QLatin1Char('\n'))), master);
    out.fields = master;
    out.valid = true;
    return out;
}

bool isCurrent(const LocalTask &task, const QDate &today)
{
    if (isCompleted(task.status) || isCancelled(task.status))
        return false;

    const Standing now = standing(task.ics);
    const QString moment = now.occurrence.valid
            ? (now.occurrence.due.isEmpty() ? now.occurrence.start : now.occurrence.due)
            : task.due;
    const QDate due = localDay(moment);
    return !due.isValid() || due <= today;
}

// Open work due today, or that starts today, at the occurrence a repeating task
// has reached. Overdue and undated tasks stay in Current unless they also
// start today.
bool isToday(const LocalTask &task, const QDate &today)
{
    if (isCompleted(task.status) || isCancelled(task.status))
        return false;

    const Standing now = standing(task.ics);
    const QString start = now.occurrence.valid ? now.occurrence.start : now.fields.start;
    const QString due = now.occurrence.valid ? now.occurrence.due : task.due;
    return localDay(due) == today || localDay(start) == today;
}

// Nextcloud's Important list: an incomplete task in the high band (1-4).
// Priority 5 is medium and 6-9 low, so neither counts.
bool isImportant(const QString &status, int priority)
{
    return !isCompleted(status) && !isCancelled(status)
            && priority >= 1 && priority <= 4;
}

}
