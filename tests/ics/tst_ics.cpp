#include <QtTest>
#include <ctime>

#include "ics.h"
#include "recurrence.h"

namespace {

QString calendarOf(const QString &todo)
{
    return QStringLiteral("BEGIN:VCALENDAR\r\nVERSION:2.0\r\n")
            + QStringLiteral("PRODID:-//Askare//Askare//EN\r\n")
            + todo + QStringLiteral("END:VCALENDAR\r\n");
}

QString dailyTodo(const QString &stamp, const QString &rule)
{
    return QStringLiteral("BEGIN:VTODO\r\nUID:plant\r\nSUMMARY:Water the plants\r\n")
            + QStringLiteral("DTSTAMP:20261201T090000Z\r\n")
            + QStringLiteral("DTSTART;VALUE=DATE:") + stamp + QStringLiteral("\r\n")
            + QStringLiteral("DUE;VALUE=DATE:") + stamp + QStringLiteral("\r\n")
            + QStringLiteral("RRULE:") + rule + QStringLiteral("\r\n")
            + QStringLiteral("END:VTODO\r\n");
}

QString dailyTask(const QString &stamp, const QString &rule)
{
    return calendarOf(dailyTodo(stamp, rule));
}

// A repeating todo carrying a time of day, as another client may write it.
QString timedDailyTodo(const QString &stamp, const QString &rule)
{
    return QStringLiteral("BEGIN:VTODO\r\nUID:timed\r\nSUMMARY:Water\r\n")
            + QStringLiteral("DTSTAMP:20261201T090000Z\r\n")
            + QStringLiteral("DTSTART:") + stamp + QStringLiteral("\r\n")
            + QStringLiteral("DUE:") + stamp + QStringLiteral("\r\n")
            + QStringLiteral("RRULE:") + rule + QStringLiteral("\r\n")
            + QStringLiteral("END:VTODO\r\n");
}

// A resource another client wrote: the master stays anchored and a completed
// override closes one of its days.
QString dailyTaskWithOverride(const QString &stamp, const QString &rule,
                              const QString &overrideStamp)
{
    return calendarOf(
                dailyTodo(stamp, rule)
                + QStringLiteral("BEGIN:VTODO\r\nUID:plant\r\n")
                + QStringLiteral("RECURRENCE-ID;VALUE=DATE:") + overrideStamp
                + QStringLiteral("\r\nDTSTART;VALUE=DATE:") + overrideStamp
                + QStringLiteral("\r\nDUE;VALUE=DATE:") + overrideStamp
                + QStringLiteral("\r\nSTATUS:COMPLETED\r\nEND:VTODO\r\n"));
}

// The lines of a resource, unfolded, so a test can name one exactly.
QStringList linesOf(const QString &ics)
{
    return Ics::unfold(ics).split(QLatin1Char('\n'), QString::SkipEmptyParts);
}

int countOf(const QString &ics, const QString &line)
{
    int found = 0;
    for (const QString &candidate : linesOf(ics)) {
        if (candidate == line)
            ++found;
    }
    return found;
}

bool holds(const QString &ics, const QString &line)
{
    return countOf(ics, line) > 0;
}

// The row the store would keep for a resource.
LocalTask storedTask(const QString &ics)
{
    const TodoFields fields = Ics::parse(ics);
    LocalTask task;
    task.href = QStringLiteral("/cal/plant.ics");
    task.calendarHref = QStringLiteral("/cal/");
    task.uid = fields.uid;
    task.ics = ics;
    task.summary = fields.summary;
    task.status = fields.status;
    task.due = fields.due;
    return task;
}

} // namespace

class TestIcs : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void readsARule();
    void readsTheDatesBesideIt();
    void marksATaskRecurring();
    void leavesAnUnreadRuleAlone();
    void keepsOverridesAsWritten();
    void rewritesTextOnce();
    void dropsTheOverrides();
    void takesTheOccurrenceTheSeriesReached();
    void skipsTheDaysClosed();
    void advancesTheMaster();
    void countsDownTheRule();
    void closesTheLastOccurrence();
    void closesTheWholeSeries();
    void reopensTheWholeSeries();
    void takesTheLastOccurrenceBack();
    void todayFollowsTheOccurrence();
    void currentFollowsTheOccurrence();
    void readsADayFromAStamp();
    void readsLocalMomentFromAUtcStamp();
    void leavesADayAlone();
    void readsTheUtcLineNextcloudWrites();
    void readsFloatingTimeAsWritten();
    void convertsSummerUtcWithDst();
    void shiftsTheDayAcrossMidnight();
    void reminderMatchesTheShownMoment();
    void acceptsATimeWithoutSeconds();
    void readsTzidOnStartToo();
    void dropsTheInvalidTzidOnRewrite();
    void givesNothingForABadStamp();
    void aTimedSeriesKeepsItsZoneWhenItAdvances();
};

void TestIcs::initTestCase()
{
    // The moment a UTC stamp stands for depends on the device's zone; pin it
    // so the display tests below name a fixed local time.
    qputenv("TZ", "Europe/Berlin");
    tzset();
}

void TestIcs::readsARule()
{
    const TodoFields fields = Ics::parse(dailyTask(QStringLiteral("20261210"),
                                                   QStringLiteral("FREQ=DAILY;COUNT=4")));
    QCOMPARE(fields.rrule, QStringLiteral("FREQ=DAILY;COUNT=4"));
    QCOMPARE(fields.start, QStringLiteral("20261210"));
    QCOMPARE(fields.due, QStringLiteral("20261210"));
}

void TestIcs::readsTheDatesBesideIt()
{
    const QString ics = calendarOf(
                QStringLiteral("BEGIN:VTODO\r\nUID:plant\r\nSUMMARY:Water\r\n")
                + QStringLiteral("DTSTART;VALUE=DATE:20261210\r\n")
                + QStringLiteral("DUE;VALUE=DATE:20261210\r\n")
                + QStringLiteral("RRULE:FREQ=WEEKLY\r\n")
                + QStringLiteral("RDATE;VALUE=DATE:20261220\r\n")
                + QStringLiteral("EXDATE;VALUE=DATE:20261217\r\n")
                + QStringLiteral("END:VTODO\r\n"));

    const TodoFields fields = Ics::parse(ics);
    QCOMPARE(Recurrence::dayOf(fields.rdate), QDate(2026, 12, 20));
    QCOMPARE(Recurrence::dayOf(fields.exdate), QDate(2026, 12, 17));
}

void TestIcs::marksATaskRecurring()
{
    QVERIFY(Ics::isRecurring(dailyTask(QStringLiteral("20261210"),
                                       QStringLiteral("FREQ=DAILY"))));
    QVERIFY(!Ics::isRecurring(calendarOf(
                  QStringLiteral("BEGIN:VTODO\r\nUID:plant\r\nSUMMARY:Water\r\n")
                  + QStringLiteral("DUE;VALUE=DATE:20261210\r\n")
                  + QStringLiteral("END:VTODO\r\n"))));
}

void TestIcs::leavesAnUnreadRuleAlone()
{
    // BYWEEKNO is outside what Recurrence walks, so the dates the file holds
    // are the ones the task shows.
    const QString ics = dailyTask(QStringLiteral("20261210"),
                                  QStringLiteral("FREQ=YEARLY;BYWEEKNO=2"));
    QVERIFY(!Ics::isRecurring(ics));
    QVERIFY(!Ics::standing(ics).occurrence.valid);
}

void TestIcs::keepsOverridesAsWritten()
{
    const QString closed = dailyTaskWithOverride(
                QStringLiteral("20261210"), QStringLiteral("FREQ=DAILY"),
                QStringLiteral("20261210"));
    const QStringList before = linesOf(closed);

    TodoFields fields = Ics::parse(closed);
    fields.summary = QStringLiteral("Water the ferns");
    const QString rewritten = Ics::rewrite(closed, fields);
    const QStringList after = linesOf(rewritten);

    QVERIFY(holds(rewritten, QStringLiteral("SUMMARY:Water the ferns")));
    QCOMPARE(countOf(rewritten, QStringLiteral("RECURRENCE-ID;VALUE=DATE:20261210")), 1);
    // The master gained its rename, the override kept every line it arrived
    // with: another client's record of that occurrence is not rewritten.
    QCOMPARE(after.size(), before.size());
    QCOMPARE(after.last(), QStringLiteral("END:VCALENDAR"));
}

void TestIcs::rewritesTextOnce()
{
    TodoFields fields;
    fields.uid = QStringLiteral("notes");
    fields.summary = QStringLiteral("A\\B,C;D");
    fields.description = QStringLiteral("first\nsecond\\third,fourth;fifth");

    const QString ics = Ics::create(fields);
    const QString rewritten = Ics::rewrite(ics, Ics::parse(ics));
    const TodoFields again = Ics::parse(rewritten);

    QCOMPARE(again.summary, fields.summary);
    QCOMPARE(again.description, fields.description);
}

void TestIcs::dropsTheOverrides()
{
    const QString closed = dailyTaskWithOverride(
                QStringLiteral("20261210"), QStringLiteral("FREQ=DAILY"),
                QStringLiteral("20261210"));
    const QString single = Ics::withoutOverrides(closed);

    QVERIFY(holds(single, QStringLiteral("RRULE:FREQ=DAILY")));
    QVERIFY(holds(single, QStringLiteral("SUMMARY:Water the plants")));
    QVERIFY(!holds(single, QStringLiteral("RECURRENCE-ID;VALUE=DATE:20261210")));
    QCOMPARE(Ics::parse(single).status, Ics::parse(closed).status);
}

void TestIcs::takesTheOccurrenceTheSeriesReached()
{
    // The master stands at the first day; a completed override closes it, so
    // the day still open is the one after.
    const QString ics = calendarOf(
                dailyTodo(QStringLiteral("20261210"), QStringLiteral("FREQ=DAILY"))
                + QStringLiteral("BEGIN:VTODO\r\nUID:plant\r\n")
                + QStringLiteral("RECURRENCE-ID;VALUE=DATE:20261210\r\n")
                + QStringLiteral("DTSTART;VALUE=DATE:20261210\r\n")
                + QStringLiteral("DUE;VALUE=DATE:20261210\r\n")
                + QStringLiteral("STATUS:COMPLETED\r\n")
                + QStringLiteral("END:VTODO\r\n"));

    const Ics::Occurrence open = Ics::standing(ics).occurrence;
    QVERIFY(open.valid);
    QCOMPARE(open.due, QStringLiteral("20261211"));
}

void TestIcs::skipsTheDaysClosed()
{
    // The first day is taken out of the series and the second one cancelled, so
    // the first day still open is the third.
    const QString ics = calendarOf(
                dailyTodo(QStringLiteral("20261210"), QStringLiteral("FREQ=DAILY"))
                        .replace(QStringLiteral("RRULE:FREQ=DAILY\r\n"),
                                 QStringLiteral("RRULE:FREQ=DAILY\r\n"
                                                "EXDATE;VALUE=DATE:20261210\r\n"))
                + QStringLiteral("BEGIN:VTODO\r\nUID:plant\r\n")
                + QStringLiteral("RECURRENCE-ID;VALUE=DATE:20261211\r\n")
                + QStringLiteral("DTSTART;VALUE=DATE:20261211\r\n")
                + QStringLiteral("DUE;VALUE=DATE:20261211\r\n")
                + QStringLiteral("STATUS:CANCELLED\r\n")
                + QStringLiteral("END:VTODO\r\n"));

    const Ics::Occurrence open = Ics::standing(ics).occurrence;
    QVERIFY(open.valid);
    QCOMPARE(open.due, QStringLiteral("20261212"));
}

void TestIcs::advancesTheMaster()
{
    const Ics::Revision done = Ics::completion(
                dailyTask(QStringLiteral("20261210"), QStringLiteral("FREQ=DAILY")));

    QVERIFY(done.valid);
    QVERIFY(holds(done.ics, QStringLiteral("DTSTART;VALUE=DATE:20261211")));
    QVERIFY(holds(done.ics, QStringLiteral("DUE;VALUE=DATE:20261211")));
    QVERIFY(holds(done.ics, QStringLiteral("RRULE:FREQ=DAILY")));
    // The occurrence is not kept as an override: its RECURRENCE-ID would lie
    // before the master's new DTSTART.
    QVERIFY(!holds(done.ics, QStringLiteral("RECURRENCE-ID")));
    QVERIFY(!holds(done.ics, QStringLiteral("STATUS:COMPLETED")));
    // The series carries on open at the day it moved to.
    QCOMPARE(done.fields.status, QStringLiteral("NEEDS-ACTION"));
    QCOMPARE(Ics::standing(done.ics).occurrence.due, QStringLiteral("20261211"));
}

void TestIcs::countsDownTheRule()
{
    const Ics::Revision done = Ics::completion(
                dailyTask(QStringLiteral("20261210"),
                          QStringLiteral("FREQ=DAILY;COUNT=3")));
    QVERIFY(done.valid);
    QVERIFY(holds(done.ics, QStringLiteral("RRULE:FREQ=DAILY;COUNT=2")));
    QVERIFY(!holds(done.ics, QStringLiteral("RECURRENCE-ID")));
}

void TestIcs::closesTheLastOccurrence()
{
    const Ics::Revision done = Ics::completion(
                dailyTask(QStringLiteral("20261210"),
                          QStringLiteral("FREQ=DAILY;COUNT=1")));

    QVERIFY(done.valid);
    QCOMPARE(done.fields.status, QStringLiteral("COMPLETED"));
    QVERIFY(holds(done.ics, QStringLiteral("STATUS:COMPLETED")));
    QVERIFY(holds(done.ics, QStringLiteral("RRULE:FREQ=DAILY;COUNT=1")));
    QVERIFY(!holds(done.ics, QStringLiteral("RECURRENCE-ID")));
    QVERIFY(!Ics::standing(done.ics).occurrence.valid);
    QVERIFY(!Ics::isRecurring(QString()));
}

void TestIcs::closesTheWholeSeries()
{
    const QString open = dailyTaskWithOverride(
                QStringLiteral("20261210"), QStringLiteral("FREQ=DAILY"),
                QStringLiteral("20261210"));
    const Ics::Revision closed = Ics::seriesCompletion(open);

    QVERIFY(closed.valid);
    QCOMPARE(closed.fields.status, QStringLiteral("COMPLETED"));
    QCOMPARE(closed.fields.due, QStringLiteral("20261211"));
    QVERIFY(holds(closed.ics, QStringLiteral("RRULE:FREQ=DAILY")));
    // The occurrence the series stopped at is not written as an override; the
    // master being completed is what closes it.
    QVERIFY(!holds(closed.ics, QStringLiteral("RECURRENCE-ID;VALUE=DATE:20261211")));
    // A foreign override from an earlier day is history and stays.
    QVERIFY(holds(closed.ics, QStringLiteral("RECURRENCE-ID;VALUE=DATE:20261210")));
    QVERIFY(!Ics::standing(closed.ics).occurrence.valid);
}

void TestIcs::reopensTheWholeSeries()
{
    const QString open = dailyTaskWithOverride(
                QStringLiteral("20261210"), QStringLiteral("FREQ=DAILY"),
                QStringLiteral("20261210"));
    const Ics::Revision back = Ics::reopening(Ics::seriesCompletion(open).ics);

    QVERIFY(back.valid);
    QCOMPARE(back.fields.status, QStringLiteral("NEEDS-ACTION"));
    QCOMPARE(back.fields.due, QStringLiteral("20261211"));
    // The earlier completed occurrence is history, not part of the reopening.
    QVERIFY(holds(back.ics, QStringLiteral("RECURRENCE-ID;VALUE=DATE:20261210")));
    QCOMPARE(Ics::standing(back.ics).occurrence.due, QStringLiteral("20261211"));
}

void TestIcs::takesTheLastOccurrenceBack()
{
    const Ics::Revision done = Ics::completion(
                dailyTask(QStringLiteral("20261210"),
                          QStringLiteral("FREQ=DAILY;COUNT=1")));
    const Ics::Revision back = Ics::reopening(done.ics);

    QVERIFY(back.valid);
    QCOMPARE(back.fields.status, QStringLiteral("NEEDS-ACTION"));
    QCOMPARE(back.fields.due, QStringLiteral("20261210"));
    QVERIFY(!holds(back.ics, QStringLiteral("RECURRENCE-ID;VALUE=DATE:20261210")));
    QCOMPARE(Ics::standing(back.ics).occurrence.due, QStringLiteral("20261210"));
}

void TestIcs::todayFollowsTheOccurrence()
{
    const QString ics = Ics::completion(
                dailyTask(QStringLiteral("20261210"), QStringLiteral("FREQ=DAILY"))).ics;
    const LocalTask task = storedTask(ics);

    QVERIFY(Ics::isToday(task, QDate(2026, 12, 11)));
    QVERIFY(!Ics::isToday(task, QDate(2026, 12, 12)));
    // The day just completed is closed, so it is no longer today's work.
    QVERIFY(!Ics::isToday(task, QDate(2026, 12, 10)));
}

void TestIcs::currentFollowsTheOccurrence()
{
    const LocalTask task = storedTask(
                dailyTask(QStringLiteral("20261220"), QStringLiteral("FREQ=DAILY")));

    QVERIFY(!Ics::isCurrent(task, QDate(2026, 12, 10)));
    QVERIFY(!Ics::isToday(task, QDate(2026, 12, 10)));
    QVERIFY(Ics::isCurrent(task, QDate(2026, 12, 20)));
    QVERIFY(Ics::isToday(task, QDate(2026, 12, 20)));
    // Later occurrences are still ahead, so the task stays out of Today.
    QVERIFY(!Ics::isToday(task, QDate(2026, 12, 21)));
}

void TestIcs::readsADayFromAStamp()
{
    QCOMPARE(Recurrence::dayOf(QStringLiteral("20261210")), QDate(2026, 12, 10));
    QCOMPARE(Ics::localDay(QStringLiteral("20261210")), QDate(2026, 12, 10));
    QVERIFY(!Recurrence::dayOf(QString()).isValid());
}

void TestIcs::readsLocalMomentFromAUtcStamp()
{
    // 09:00 UTC is 10:00 in Berlin in December. Display reads the moment the
    // reminder fires at, so the time shown is the local one, not the raw UTC.
    const QString stamp = QStringLiteral("20261221T090000Z");
    QCOMPARE(Ics::dateFromDue(stamp), QStringLiteral("2026-12-21"));
    QCOMPARE(Ics::timeFromDue(stamp), QStringLiteral("10:00"));

    const QDateTime local = Ics::dueDateTime(stamp);
    QCOMPARE(Ics::dateFromDue(stamp),
             local.date().toString(QStringLiteral("yyyy-MM-dd")));
    QCOMPARE(Ics::timeFromDue(stamp),
             local.time().toString(QStringLiteral("HH:mm")));
}

void TestIcs::leavesADayAlone()
{
    QCOMPARE(Ics::dateFromDue(QStringLiteral("20261221")), QStringLiteral("2026-12-21"));
    QVERIFY(Ics::timeFromDue(QStringLiteral("20261221")).isEmpty());
}

void TestIcs::readsTheUtcLineNextcloudWrites()
{
    // Nextcloud Tasks writes TZID on a Z time. RFC 5545 forbids it, and the Z
    // wins: the moment is UTC and the TZID is ignored.
    const QString ics = calendarOf(
                QStringLiteral("BEGIN:VTODO\r\nUID:plant\r\nSUMMARY:Water\r\n")
                + QStringLiteral("DUE;TZID=Europe/Berlin:20261221T090000Z\r\n")
                + QStringLiteral("END:VTODO\r\n"));
    const TodoFields fields = Ics::parse(ics);
    QCOMPARE(fields.due, QStringLiteral("20261221T090000Z"));
    QCOMPARE(Ics::timeFromDue(fields.due), QStringLiteral("10:00"));
}

void TestIcs::readsFloatingTimeAsWritten()
{
    // A floating time carries no zone, so it stands for the device's own clock.
    QCOMPARE(Ics::dateFromDue(QStringLiteral("20261221T090000")), QStringLiteral("2026-12-21"));
    QCOMPARE(Ics::timeFromDue(QStringLiteral("20261221T090000")), QStringLiteral("09:00"));
}

void TestIcs::convertsSummerUtcWithDst()
{
    // Berlin is UTC+2 in June, so the same UTC hour is an hour later than in
    // December: the local moment follows the zone's daylight rules.
    QCOMPARE(Ics::timeFromDue(QStringLiteral("20260621T090000Z")), QStringLiteral("11:00"));
}

void TestIcs::shiftsTheDayAcrossMidnight()
{
    // Late evening UTC is already the next day in Berlin; the date shown moves
    // with the time rather than staying on the UTC day.
    const QString stamp = QStringLiteral("20261221T233000Z");
    QCOMPARE(Ics::dateFromDue(stamp), QStringLiteral("2026-12-22"));
    QCOMPARE(Ics::timeFromDue(stamp), QStringLiteral("00:30"));
    QCOMPARE(Ics::localDay(stamp), QDate(2026, 12, 22));
}

void TestIcs::reminderMatchesTheShownMoment()
{
    // A reminder is placed off the same local moment the task shows, so the
    // notice's time agrees with the row's time.
    const QString stamp = QStringLiteral("20261221T090000Z");
    const QDateTime moment = Ics::dueDateTime(stamp);
    const QDateTime reminder = Ics::reminderAt(stamp, 15);
    QCOMPARE(reminder, moment.addSecs(-15 * 60));
    QCOMPARE(reminder.time().toString(QStringLiteral("HH:mm")), QStringLiteral("09:45"));
}

void TestIcs::acceptsATimeWithoutSeconds()
{
    // A four-digit time another client wrote still stands for its own hour
    // rather than falling back to midnight.
    QCOMPARE(Ics::dueDateTime(QStringLiteral("20261221T0900")),
             QDateTime(QDate(2026, 12, 21), QTime(9, 0)));
    QCOMPARE(Ics::dueDateTime(QStringLiteral("20261221T0900Z")),
             QDateTime(QDate(2026, 12, 21), QTime(10, 0)));
    QCOMPARE(Ics::timeFromDue(QStringLiteral("20261221T0900Z")), QStringLiteral("10:00"));
}

void TestIcs::readsTzidOnStartToo()
{
    // The same reading applies to DTSTART, including Nextcloud's invalid TZID
    // on a UTC time.
    const QString ics = calendarOf(
                QStringLiteral("BEGIN:VTODO\r\nUID:plant\r\nSUMMARY:Water\r\n")
                + QStringLiteral("DTSTART;TZID=Europe/Berlin:20261221T090000Z\r\n")
                + QStringLiteral("DUE;TZID=Europe/Berlin:20261221T090000Z\r\n")
                + QStringLiteral("END:VTODO\r\n"));
    const TodoFields fields = Ics::parse(ics);
    QCOMPARE(fields.start, QStringLiteral("20261221T090000Z"));
    QCOMPARE(fields.due, QStringLiteral("20261221T090000Z"));
    QCOMPARE(Ics::timeFromDue(fields.start), QStringLiteral("10:00"));
    QCOMPARE(Ics::dateFromDue(fields.due), QStringLiteral("2026-12-21"));
}

void TestIcs::dropsTheInvalidTzidOnRewrite()
{
    // Rewriting the master keeps the Z moment and writes no TZID, which RFC
    // 5545 forbids on a UTC time.
    const QString ics = calendarOf(
                QStringLiteral("BEGIN:VTODO\r\nUID:plant\r\nSUMMARY:Water\r\n")
                + QStringLiteral("DUE;TZID=Europe/Berlin:20261221T090000Z\r\n")
                + QStringLiteral("END:VTODO\r\n"));
    const TodoFields fields = Ics::parse(ics);
    const QString rewritten = Ics::rewrite(ics, fields);
    QVERIFY(holds(rewritten, QStringLiteral("DUE:20261221T090000Z")));
    QVERIFY(!rewritten.contains(QStringLiteral("TZID=")));
}

void TestIcs::givesNothingForABadStamp()
{
    QVERIFY(Ics::dateFromDue(QString()).isEmpty());
    QVERIFY(Ics::timeFromDue(QString()).isEmpty());
    QVERIFY(Ics::timeFromDue(QStringLiteral("20261221")).isEmpty());
    QVERIFY(!Ics::dueDateTime(QStringLiteral("not-a-stamp")).isValid());
    QVERIFY(Ics::dateFromDue(QStringLiteral("2026")).isEmpty());
}

void TestIcs::aTimedSeriesKeepsItsZoneWhenItAdvances()
{
    // Completing an occurrence moves a timed series to the next day while the
    // Z stays on its stamps, so the new occurrence still shows local time.
    const QString ics = calendarOf(timedDailyTodo(QStringLiteral("20261210T090000Z"),
                                                  QStringLiteral("FREQ=DAILY")));
    const Ics::Revision done = Ics::completion(ics);
    QVERIFY(done.valid);
    QCOMPARE(done.fields.due, QStringLiteral("20261211T090000Z"));
    QCOMPARE(done.fields.start, QStringLiteral("20261211T090000Z"));
    QCOMPARE(Ics::timeFromDue(done.fields.due), QStringLiteral("10:00"));
    QCOMPARE(Ics::standing(done.ics).occurrence.due, QStringLiteral("20261211T090000Z"));
}

QTEST_APPLESS_MAIN(TestIcs)

#include "tst_ics.moc"
