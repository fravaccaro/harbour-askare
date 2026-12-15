#include "taskedit.h"

#include <QVariantList>

#include "ics.h"
#include "url.h"

namespace {

QVariantList toVariantList(const QList<int> &values)
{
    QVariantList out;
    for (int value : values)
        out.append(value);
    return out;
}

QString weekdayCode(const QDate &day)
{
    static const char *const codes[] = {"MO", "TU", "WE", "TH", "FR", "SA", "SU"};
    if (!day.isValid() || day.dayOfWeek() < 1 || day.dayOfWeek() > 7)
        return QString();
    return QString::fromLatin1(codes[day.dayOfWeek() - 1]);
}

QStringList weekdaysOf(const QVariant &value)
{
    QStringList out;
    for (const QVariant &entry : value.toList()) {
        const QString day = entry.toString().trimmed().toUpper();
        if (!day.isEmpty())
            out.append(day);
    }
    return out;
}

QList<int> numbersOf(const QVariant &value)
{
    QList<int> out;
    for (const QVariant &entry : value.toList())
        out.append(entry.toInt());
    return out;
}

// The rule with the parts a weekly or monthly choice leaves to its anchor
// spelled out, so a rule read from a file and the same one built by the editor
// compare as equal.
QString canonicalRule(const QString &value, const QDate &anchor)
{
    Recurrence::Rule rule = Recurrence::parse(value);
    if (!Recurrence::isValid(rule))
        return value;

    if (rule.freq == QLatin1String("WEEKLY") && rule.byDay.isEmpty()
            && anchor.isValid()) {
        rule.byDay.append(weekdayCode(anchor));
    } else if (rule.freq == QLatin1String("MONTHLY") && rule.byMonthDay.isEmpty()
               && anchor.isValid()) {
        rule.byMonthDay.append(anchor.day());
    } else if (rule.freq == QLatin1String("YEARLY") && anchor.isValid()) {
        if (rule.byMonth.isEmpty())
            rule.byMonth.append(anchor.month());
        if (rule.byMonthDay.isEmpty())
            rule.byMonthDay.append(anchor.day());
    }
    return Recurrence::serialise(rule);
}

void ensureIdentity(LocalTask *task, const QString &calendarHref)
{
    if (!task->href.isEmpty())
        return;

    task->uid = Ics::newUid();
    task->href = Url::taskHref(calendarHref, task->uid);
    task->calendarHref = Url::pathWithSlash(calendarHref);
}

// The identity a task the store has lost comes back under: the uid the file it
// was read from names, at the address that uid has in the list the save names,
// so a task deleted on the server while the dialog held it is the task it was
// rather than a new one, and the subtasks naming it still follow. The address
// is the one it had unless the list was changed under the dialog. A task typed
// by hand carries nothing: it names no file and no href, and has no uid to come
// back under, so ensureIdentity() gives it one.
void restoresIdentity(LocalTask *task, const QString &file,
                      const QVariantMap &fields)
{
    if (!task->href.isEmpty() || file.isEmpty()
            || fields.value(QStringLiteral("href")).toString().isEmpty())
        return;

    const QString uid = Ics::parse(file).uid;
    if (uid.isEmpty())
        return;

    task->uid = uid;
    task->calendarHref = Url::pathWithSlash(
                fields.value(QStringLiteral("calendarHref")).toString());
    task->href = Url::taskHref(task->calendarHref, uid);
}

// The user's fields written over the file, but with the master's state, which
// completion() works out for itself.
QString fieldsOnMaster(const QString &ics, const TodoFields &fields)
{
    const TodoFields stored = Ics::parse(ics);
    TodoFields master = fields;
    master.status = stored.status;
    master.percent = stored.percent;
    master.completed = stored.completed;
    return Ics::rewrite(ics, master);
}

// One series, one file: marking an occurrence done moves the master on, or
// closes it when that was the last, and opening a closed one leaves it open
// again. Askare writes no override for the occurrence; one another client wrote
// is left as it arrived. Any other edit is the master's, as it is for a task
// that does not repeat. The file is the one the edit is written over, so the
// occurrence closed is the one the dialog showed.
Ics::Revision revisedSeries(const QString &ics, const TodoFields &fields)
{
    if (!Ics::isRecurring(ics))
        return Ics::Revision();

    const TodoFields stored = Ics::parse(ics);
    const bool closed = Ics::isCompleted(stored.status)
            || Ics::isCancelled(stored.status);
    if (Ics::isCompleted(fields.status) && !closed)
        return Ics::completion(fieldsOnMaster(ics, fields));

    const bool open = !Ics::isCompleted(fields.status)
            && !Ics::isCancelled(fields.status);
    if (open && closed)
        return Ics::reopening(ics);

    return Ics::Revision();
}

// The status an edit names: the one it carries, or the one its percentage
// makes of a task that has none.
QString statusOf(const QVariantMap &fields)
{
    if (fields.contains(QStringLiteral("status")))
        return fields.value(QStringLiteral("status")).toString();
    return Ics::statusFromPercent(fields.value(QStringLiteral("percent")).toInt());
}

// A task marked done always reads as 100%, whatever the percentage says.
int percentOf(const QVariantMap &fields, const QString &status)
{
    return Ics::isCompleted(status) ? 100
                                    : fields.value(QStringLiteral("percent")).toInt();
}

// A moment the editor names, as the file holds it: a day, and a time of day
// when one was set.
QString momentOf(const QVariantMap &fields, const QString &date,
                 const QString &time)
{
    const QString day = fields.value(date).toString();
    return day.isEmpty()
            ? QString()
            : Ics::dueFromDateTime(day, fields.value(time).toString());
}

// The fields the edit puts on the file: every one the dialog owns, the value
// the file holds for the rest. The uid the row carries wins over the file's, so
// a task the server replaced under this href keeps naming what it names now.
TodoFields fieldsOf(const QString &file, const LocalTask &row,
                    const QVariantMap &fields)
{
    TodoFields todo = Ics::parse(file);
    todo.uid = row.uid.isEmpty() ? todo.uid : row.uid;
    todo.summary = fields.value(QStringLiteral("summary")).toString();
    todo.description = fields.value(QStringLiteral("description")).toString();
    todo.location = fields.value(QStringLiteral("location")).toString();
    todo.url = fields.value(QStringLiteral("url")).toString();
    todo.tags = fields.value(QStringLiteral("tags")).toStringList();
    todo.start = momentOf(fields, QStringLiteral("startDate"), QStringLiteral("startTime"));
    todo.due = momentOf(fields, QStringLiteral("dueDate"), QStringLiteral("dueTime"));
    // A reminder is relative to the due time, so it needs one.
    todo.reminder = todo.due.isEmpty()
            ? -1 : fields.value(QStringLiteral("reminder"), -1).toInt();
    todo.parentUid = fields.value(QStringLiteral("parentUid")).toString();
    todo.priority = fields.value(QStringLiteral("priority")).toInt();
    return todo;
}

// The day a rule is counted from: the one the task already falls on.
QDate anchorOf(const TodoFields &todo)
{
    QDate anchor = Recurrence::dayOf(todo.start);
    if (!anchor.isValid())
        anchor = Recurrence::dayOf(todo.due);
    return anchor;
}

// A repeat the editor changed is written to the master, and a task that stops
// repeating loses the dated occurrences beside the rule as well. Answers
// whether the rule is not the one the file held, which makes the edit the
// master's rather than an occurrence's.
bool appliesRepeat(TodoFields *todo, const QString &previousRule,
                   const QVariantMap &fields)
{
    if (!fields.contains(QStringLiteral("repeat")))
        return false;

    const QDate anchor = anchorOf(*todo);
    todo->rrule = Recurrence::serialise(
                TaskEdit::ruleFromRepeat(fields.value(QStringLiteral("repeat")).toMap(),
                                         anchor));
    if (todo->rrule.isEmpty()) {
        todo->rdate.clear();
        todo->exdate.clear();
    }
    return canonicalRule(previousRule, anchor) != todo->rrule;
}

}

namespace TaskEdit {

QString versionToWrite(const LocalTask &row, const QString &version)
{
    if (row.href.isEmpty() || version.isEmpty())
        return row.etag;
    return version;
}

LocalTask compose(const LocalTask &row, const QString &file,
                  const QVariantMap &fields)
{
    const QString status = statusOf(fields);
    const int percent = percentOf(fields, status);

    LocalTask task = row;
    // The version the text was written from, taken before the identity is
    // restored or named: a task the store has lost is still the one the text
    // came from, and has nothing to offer a write against.
    task.etag = versionToWrite(row, fields.value(QStringLiteral("version")).toString());
    restoresIdentity(&task, file, fields);
    ensureIdentity(&task, fields.value(QStringLiteral("calendarHref")).toString());

    // The file the text was read from, which is the one the edit is written
    // over. Without one the row holds the only copy, as it does for every
    // writer that works from the row as it stands.
    const QString source = file.isEmpty() ? task.ics : file;
    TodoFields todo = fieldsOf(source, task, fields);
    todo.percent = percent;
    todo.status = status;
    todo.completed = Ics::isCompleted(status) ? Ics::nowStamp() : QString();

    const QString previousRule = todo.rrule;
    // A changed rule is the master's edit; completion() would read the old
    // rule instead, and put the change away with the occurrence it closed.
    if (!appliesRepeat(&todo, previousRule, fields)) {
        const Ics::Revision series = revisedSeries(source, todo);
        if (series.valid)
            return carried(task, series.ics, series.fields);
    }

    QString ics = source.isEmpty() ? Ics::create(todo)
                                   : Ics::rewrite(source, todo);
    // The overrides name occurrences of a series that is gone.
    if (!previousRule.isEmpty() && todo.rrule.isEmpty())
        ics = Ics::withoutOverrides(ics);
    return carried(task, ics, todo);
}

LocalTask carried(const LocalTask &task, const QString &ics,
                  const TodoFields &fields)
{    LocalTask out = task;
    out.ics = ics;
    out.summary = fields.summary;
    out.description = fields.description;
    out.location = fields.location;
    out.url = fields.url;
    out.tags = fields.tags;
    out.due = fields.due;
    out.parentUid = fields.parentUid;
    out.priority = fields.priority;
    out.reminder = fields.reminder;
    out.status = fields.status;
    out.completed = fields.completed;
    out.dirty = true;
    out.deleted = false;
    return out;
}

bool movesList(const QString &href, const LocalTask &row,
               const QString &target)
{
    if (row.href.isEmpty())
        return false;
    if (Url::pathWithSlash(target) == Url::pathWithSlash(row.calendarHref))
        return false;
    return Url::pathWithSlash(target) != Url::calendarOf(href);
}

Recurrence::Rule ruleFromRepeat(const QVariantMap &repeat, const QDate &anchor)
{
    Recurrence::Rule rule;
    rule.freq = repeat.value(QStringLiteral("freq")).toString().trimmed().toUpper();
    if (rule.freq.isEmpty())
        return Recurrence::Rule();

    rule.interval = qMax(1, repeat.value(QStringLiteral("interval"), 1).toInt());
    rule.count = qMax(0, repeat.value(QStringLiteral("count"), 0).toInt());
    const QString weekStart = repeat.value(QStringLiteral("weekStart")).toString().trimmed().toUpper();
    if (!weekStart.isEmpty())
        rule.weekStart = weekStart;
    if (rule.count == 0) {
        const QString until = repeat.value(QStringLiteral("until")).toString();
        if (!until.isEmpty())
            rule.until = Ics::dueFromDate(until);
    }

    if (rule.freq == QLatin1String("WEEKLY")) {
        rule.byDay = weekdaysOf(repeat.value(QStringLiteral("byDay")));
        if (rule.byDay.isEmpty() && anchor.isValid())
            rule.byDay.append(weekdayCode(anchor));
    } else if (rule.freq == QLatin1String("MONTHLY")) {
        rule.byMonthDay = numbersOf(repeat.value(QStringLiteral("byMonthDay")));
        if (rule.byMonthDay.isEmpty() && anchor.isValid())
            rule.byMonthDay.append(anchor.day());
    } else if (rule.freq == QLatin1String("YEARLY")) {
        rule.byMonth = numbersOf(repeat.value(QStringLiteral("byMonth")));
        rule.byMonthDay = numbersOf(repeat.value(QStringLiteral("byMonthDay")));
        if (anchor.isValid()) {
            if (rule.byMonth.isEmpty())
                rule.byMonth.append(anchor.month());
            if (rule.byMonthDay.isEmpty())
                rule.byMonthDay.append(anchor.day());
        }
    }

    return Recurrence::isValid(rule) ? rule : Recurrence::Rule();
}

QVariantMap repeatObject(const Recurrence::Rule &rule, const QDate &anchor)
{
    QVariantMap out;
    if (!Recurrence::isValid(rule))
        return out;

    out.insert(QStringLiteral("freq"), rule.freq);
    out.insert(QStringLiteral("interval"), rule.interval);
    out.insert(QStringLiteral("count"), rule.count);
    out.insert(QStringLiteral("weekStart"), rule.weekStart);
    out.insert(QStringLiteral("until"), Ics::dateFromDue(rule.until));
    out.insert(QStringLiteral("byDay"), toVariantList(rule.byDay));
    out.insert(QStringLiteral("byMonthDay"), toVariantList(rule.byMonthDay));
    out.insert(QStringLiteral("byMonth"), toVariantList(rule.byMonth));

    // The dialog works from the day the rule already names, so the parts a
    // rule leaves to the anchor are filled in here rather than guessed in QML.
    if (rule.freq == QLatin1String("WEEKLY") && rule.byDay.isEmpty()
            && anchor.isValid()) {
        out.insert(QStringLiteral("byDay"), toVariantList(QStringList() << weekdayCode(anchor)));
    } else if (rule.freq == QLatin1String("MONTHLY") && rule.byMonthDay.isEmpty()
               && anchor.isValid()) {
        out.insert(QStringLiteral("byMonthDay"), toVariantList(QList<int>() << anchor.day()));
    } else if (rule.freq == QLatin1String("YEARLY") && anchor.isValid()) {
        if (rule.byMonth.isEmpty())
            out.insert(QStringLiteral("byMonth"), toVariantList(QList<int>() << anchor.month()));
        if (rule.byMonthDay.isEmpty())
            out.insert(QStringLiteral("byMonthDay"), toVariantList(QList<int>() << anchor.day()));
    }
    return out;
}

}
