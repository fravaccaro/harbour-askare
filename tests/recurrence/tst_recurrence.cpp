#include <QtTest>

#include "recurrence.h"

namespace {

QList<QDate> daysOf(const QString &rule, const QString &anchor, const QString &last)
{
    return Recurrence::days(Recurrence::parse(rule),
                            QDate::fromString(anchor, QStringLiteral("yyyy-MM-dd")),
                            QDate::fromString(last, QStringLiteral("yyyy-MM-dd")));
}

QStringList datesOf(const QList<QDate> &days)
{
    QStringList out;
    for (const QDate &day : days)
        out.append(day.toString(QStringLiteral("yyyy-MM-dd")));
    return out;
}

} // namespace

class TestRecurrence : public QObject
{
    Q_OBJECT

private slots:
    void readsParts();
    void turnsPartsBackIntoText();
    void refusesWhatItCannotRepeat();
    void namesNoDaysWithoutAFrequency();
    void repeatsEveryDay();
    void keepsTheInterval();
    void stopsAtTheLastDay();
    void repeatsOnWeekdays();
    void skipsWeeks();
    void repeatsOnTheMonthDay();
    void countsBackFromTheEndOfTheMonth();
    void picksTheLastWorkday();
    void picksTheSecondTuesday();
    void repeatsYearly();
    void knowsWhatTheEditorCanCarry();
    void endsTheSeries();
    void findsTheDayAfter();
    void describeReadsAsWords();
};

void TestRecurrence::readsParts()
{
    const Recurrence::Rule rule = Recurrence::parse(
                QStringLiteral("FREQ=WEEKLY;INTERVAL=2;COUNT=4;"
                               "BYDAY=MO,WE;UNTIL=20261231T235959Z;WKST=SU"));

    QCOMPARE(rule.freq, QStringLiteral("WEEKLY"));
    QCOMPARE(rule.interval, 2);
    QCOMPARE(rule.count, 4);
    QCOMPARE(rule.until, QStringLiteral("20261231T235959Z"));
    QCOMPARE(rule.byDay, QStringList() << QStringLiteral("MO") << QStringLiteral("WE"));
    QCOMPARE(rule.weekStart, QStringLiteral("SU"));
    QVERIFY(Recurrence::isValid(rule));
}

void TestRecurrence::turnsPartsBackIntoText()
{
    const QString value = QStringLiteral("FREQ=MONTHLY;INTERVAL=3;COUNT=2;"
                                         "BYMONTHDAY=1,-1;BYMONTH=1,7");
    QCOMPARE(Recurrence::serialise(Recurrence::parse(value)), value);
}

void TestRecurrence::refusesWhatItCannotRepeat()
{
    QVERIFY(!Recurrence::isValid(
                Recurrence::parse(QStringLiteral("FREQ=DAILY;BYWEEKNO=2"))));
    QVERIFY(!Recurrence::isValid(
                Recurrence::parse(QStringLiteral("FREQ=HOURLY"))));
    QVERIFY(!Recurrence::isValid(
                Recurrence::parse(QStringLiteral("FREQ=WEEKLY;BYDAY=XY"))));
}

void TestRecurrence::namesNoDaysWithoutAFrequency()
{
    QVERIFY(!Recurrence::isValid(Recurrence::parse(QString())));
    QVERIFY(Recurrence::days(Recurrence::parse(QString()), QDate(2026, 12, 13),
                             QDate(2030, 1, 1)).isEmpty());
}

void TestRecurrence::repeatsEveryDay()
{
    QCOMPARE(datesOf(daysOf(QStringLiteral("FREQ=DAILY;COUNT=3"),
                            QStringLiteral("2026-12-13"),
                            QStringLiteral("2026-12-31"))),
             QStringList() << QStringLiteral("2026-12-13")
                           << QStringLiteral("2026-12-14")
                           << QStringLiteral("2026-12-15"));
}

void TestRecurrence::keepsTheInterval()
{
    QCOMPARE(datesOf(daysOf(QStringLiteral("FREQ=DAILY;INTERVAL=2;COUNT=3"),
                            QStringLiteral("2026-12-13"),
                            QStringLiteral("2026-12-31"))),
             QStringList() << QStringLiteral("2026-12-13")
                           << QStringLiteral("2026-12-15")
                           << QStringLiteral("2026-12-17"));
}

void TestRecurrence::stopsAtTheLastDay()
{
    QCOMPARE(datesOf(daysOf(QStringLiteral("FREQ=DAILY;UNTIL=20261215T235959Z"),
                            QStringLiteral("2026-12-13"),
                            QStringLiteral("2026-12-31"))),
             QStringList() << QStringLiteral("2026-12-13")
                           << QStringLiteral("2026-12-14")
                           << QStringLiteral("2026-12-15"));
}

void TestRecurrence::repeatsOnWeekdays()
{
    QCOMPARE(datesOf(daysOf(QStringLiteral("FREQ=WEEKLY;BYDAY=MO,WE;COUNT=5"),
                            QStringLiteral("2026-12-14"),
                            QStringLiteral("2027-01-31"))),
             QStringList() << QStringLiteral("2026-12-14")
                           << QStringLiteral("2026-12-16")
                           << QStringLiteral("2026-12-21")
                           << QStringLiteral("2026-12-23")
                           << QStringLiteral("2026-12-28"));
}

void TestRecurrence::skipsWeeks()
{
    QCOMPARE(datesOf(daysOf(QStringLiteral("FREQ=WEEKLY;INTERVAL=2;BYDAY=SU;"
                                           "WKST=SU;COUNT=3"),
                            QStringLiteral("2026-12-13"),
                            QStringLiteral("2027-02-28"))),
             QStringList() << QStringLiteral("2026-12-13")
                           << QStringLiteral("2026-12-27")
                           << QStringLiteral("2027-01-10"));
}

void TestRecurrence::repeatsOnTheMonthDay()
{
    QCOMPARE(datesOf(daysOf(QStringLiteral("FREQ=MONTHLY;BYMONTHDAY=31;COUNT=3"),
                            QStringLiteral("2026-01-31"),
                            QStringLiteral("2026-12-31"))),
             QStringList() << QStringLiteral("2026-01-31")
                           << QStringLiteral("2026-03-31")
                           << QStringLiteral("2026-05-31"));
}

void TestRecurrence::countsBackFromTheEndOfTheMonth()
{
    QCOMPARE(datesOf(daysOf(QStringLiteral("FREQ=MONTHLY;BYMONTHDAY=-1;COUNT=3"),
                            QStringLiteral("2026-01-31"),
                            QStringLiteral("2026-12-31"))),
             QStringList() << QStringLiteral("2026-01-31")
                           << QStringLiteral("2026-02-28")
                           << QStringLiteral("2026-03-31"));
}

void TestRecurrence::picksTheLastWorkday()
{
    QCOMPARE(datesOf(daysOf(QStringLiteral("FREQ=MONTHLY;BYDAY=MO,TU,WE,TH,FR;"
                                           "BYSETPOS=-1;COUNT=3"),
                            QStringLiteral("2026-01-30"),
                            QStringLiteral("2026-12-31"))),
             QStringList() << QStringLiteral("2026-01-30")
                           << QStringLiteral("2026-02-27")
                           << QStringLiteral("2026-03-31"));
}

void TestRecurrence::picksTheSecondTuesday()
{
    QCOMPARE(datesOf(daysOf(QStringLiteral("FREQ=MONTHLY;BYDAY=2TU;COUNT=3"),
                            QStringLiteral("2026-12-08"),
                            QStringLiteral("2027-12-31"))),
             QStringList() << QStringLiteral("2026-12-08")
                           << QStringLiteral("2027-01-12")
                           << QStringLiteral("2027-02-09"));
}

void TestRecurrence::repeatsYearly()
{
    QCOMPARE(datesOf(daysOf(QStringLiteral("FREQ=YEARLY;BYMONTH=3;BYMONTHDAY=15;COUNT=3"),
                            QStringLiteral("2026-03-15"),
                            QStringLiteral("2030-12-31"))),
             QStringList() << QStringLiteral("2026-03-15")
                           << QStringLiteral("2027-03-15")
                           << QStringLiteral("2028-03-15"));
}

void TestRecurrence::knowsWhatTheEditorCanCarry()
{
    QVERIFY(Recurrence::isEditable(Recurrence::parse(
                QStringLiteral("FREQ=WEEKLY;INTERVAL=2;BYDAY=MO,WE;COUNT=4"))));
    QVERIFY(Recurrence::isEditable(Recurrence::parse(
                QStringLiteral("FREQ=MONTHLY;BYMONTHDAY=14"))));
    QVERIFY(Recurrence::isEditable(Recurrence::parse(
                QStringLiteral("FREQ=YEARLY;BYMONTH=12;BYMONTHDAY=14"))));
    // The dialog has no place for these, so they stay read-only rather than
    // losing a part when the task is saved.
    QVERIFY(!Recurrence::isEditable(Recurrence::parse(
                QStringLiteral("FREQ=MONTHLY;BYDAY=2TU"))));
    QVERIFY(!Recurrence::isEditable(Recurrence::parse(
                QStringLiteral("FREQ=MONTHLY;BYDAY=MO,TU,WE,TH,FR;BYSETPOS=-1"))));
    QVERIFY(!Recurrence::isEditable(Recurrence::parse(
                QStringLiteral("FREQ=WEEKLY;BYMONTHDAY=14"))));
}

void TestRecurrence::endsTheSeries()
{
    const Recurrence::Rule rule = Recurrence::parse(QStringLiteral("FREQ=DAILY;COUNT=2"));
    QVERIFY(Recurrence::firstAfter(rule, QDate(2026, 12, 13), QDate(2026, 12, 13))
            == QDate(2026, 12, 14));
    QVERIFY(!Recurrence::firstAfter(rule, QDate(2026, 12, 13), QDate(2026, 12, 14)).isValid());
}

void TestRecurrence::findsTheDayAfter()
{
    const Recurrence::Rule rule = Recurrence::parse(QStringLiteral("FREQ=WEEKLY;BYDAY=MO"));
    QVERIFY(Recurrence::firstAfter(rule, QDate(2026, 12, 14), QDate(2026, 12, 20))
            == QDate(2026, 12, 21));
    QVERIFY(Recurrence::firstAfter(rule, QDate(2026, 12, 14), QDate(2026, 12, 21))
            == QDate(2026, 12, 28));
}

void TestRecurrence::describeReadsAsWords()
{
    QVERIFY(Recurrence::describe(
                Recurrence::parse(QStringLiteral("FREQ=WEEKLY;BYDAY=MO,WE"))).size() > 0);
    QVERIFY(Recurrence::describe(Recurrence::parse(QString())).isEmpty());
}

QTEST_APPLESS_MAIN(TestRecurrence)

#include "tst_recurrence.moc"
