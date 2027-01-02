#include <QtTest>
#include <ctime>

#include "newtaskdefaults.h"
#include "types.h"

namespace {

const QString Tasks = QStringLiteral("/dav/calendars/me/tasks/");
const QString Home = QStringLiteral("/dav/calendars/me/home/");
const QString Gone = QStringLiteral("/dav/calendars/me/gone/");

QVector<CalendarInfo> listed()
{
    CalendarInfo tasks;
    tasks.href = Tasks;
    CalendarInfo home;
    home.href = Home;
    return QVector<CalendarInfo>() << tasks << home;
}

QDateTime at(const QString &moment)
{
    return QDateTime::fromString(moment, QStringLiteral("yyyy-MM-dd HH:mm:ss"));
}

NewTaskDefaults::Preferences dueOn(const QString &due, const QString &time,
                                   int reminder = -1)
{
    NewTaskDefaults::Preferences out;
    out.due = due;
    out.time = time;
    out.reminder = reminder;
    return out;
}

QVariantMap fieldsAt(const NewTaskDefaults::Preferences &preferences, const QDateTime &now)
{
    return NewTaskDefaults::fields(preferences, Tasks, listed(), now);
}

}

class TestNewTaskDefaults : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void untouchedPreferencesFillInNothing();
    void theListIsChosen_data();
    void theListIsChosen();
    void theDueMomentIsWorkedOut_data();
    void theDueMomentIsWorkedOut();
    void theReminderNeedsADueDate();
    void aStartIsNeverFilledIn();
    void valuesOutsideTheSettingsFallBack();
};

void TestNewTaskDefaults::initTestCase()
{
    // The clock changes below are the ones of one zone, whatever the host's is.
    qputenv("TZ", "Europe/Berlin");
    tzset();
}

// A device whose settings were never touched opens the editor as it always
// has: on the list on show, and with nothing else said.
void TestNewTaskDefaults::untouchedPreferencesFillInNothing()
{
    const QVariantMap fields = fieldsAt(NewTaskDefaults::Preferences(),
                                        at(QStringLiteral("2026-12-27 10:20:00")));
    QCOMPARE(QStringList(fields.keys()), QStringList(QStringLiteral("calendarHref")));
    QCOMPARE(fields.value(QStringLiteral("calendarHref")).toString(), Tasks);
}

void TestNewTaskDefaults::theListIsChosen_data()
{
    QTest::addColumn<QString>("preferred");
    QTest::addColumn<QString>("current");
    QTest::addColumn<QString>("expected");

    QTest::newRow("a list still there") << Home << Tasks << Home;
    QTest::newRow("a list still there, from All") << Home << QString() << Home;
    QTest::newRow("a list gone since") << Gone << Tasks << Tasks;
    QTest::newRow("a list gone since, from All") << Gone << QString() << QString();
    QTest::newRow("the list on show") << QString() << Tasks << Tasks;
    QTest::newRow("no list on show") << QString() << QString() << QString();
}

void TestNewTaskDefaults::theListIsChosen()
{
    QFETCH(QString, preferred);
    QFETCH(QString, current);
    QFETCH(QString, expected);

    NewTaskDefaults::Preferences preferences;
    preferences.list = preferred;
    const QVariantMap fields = NewTaskDefaults::fields(
                preferences, current, listed(), at(QStringLiteral("2026-12-27 10:20:00")));
    QVERIFY(fields.contains(QStringLiteral("calendarHref")));
    QCOMPARE(fields.value(QStringLiteral("calendarHref")).toString(), expected);
}

void TestNewTaskDefaults::theDueMomentIsWorkedOut_data()
{
    QTest::addColumn<QString>("due");
    QTest::addColumn<QString>("time");
    QTest::addColumn<QString>("now");
    QTest::addColumn<QString>("expected");

    const QString today = QStringLiteral("today");
    const QString tomorrow = QStringLiteral("tomorrow");
    const QString nine = QStringLiteral("09:00");

    QTest::newRow("still ahead today")
            << today << nine << "2026-12-27 08:00:00" << "2026-12-27 09:00";
    QTest::newRow("a second ahead")
            << today << nine << "2026-12-27 08:59:59" << "2026-12-27 09:00";
    QTest::newRow("already past")
            << today << nine << "2026-12-27 10:20:00" << "2026-12-27 11:00";
    QTest::newRow("past, on the full hour")
            << today << nine << "2026-12-27 10:00:00" << "2026-12-27 11:00";
    QTest::newRow("exactly now")
            << today << nine << "2026-12-27 09:00:00" << "2026-12-27 10:00";
    QTest::newRow("the next hour is tomorrow's")
            << today << nine << "2026-12-27 23:30:00" << "2026-12-28 00:00";
    QTest::newRow("the next hour is next year's")
            << today << nine << "2026-12-31 23:00:00" << "2027-01-01 00:00";
    QTest::newRow("tomorrow is next year")
            << tomorrow << nine << "2026-12-31 15:00:00" << "2027-01-01 09:00";
    QTest::newRow("tomorrow is next month")
            << tomorrow << nine << "2027-02-28 08:00:00" << "2027-03-01 09:00";
    QTest::newRow("spring, later the same day")
            << today << nine << "2026-03-29 01:30:00" << "2026-03-29 09:00";
    // 02:00 does not exist on this day: the clock goes from 01:59 to 03:00.
    QTest::newRow("spring, over the skipped hour")
            << today << "01:00" << "2026-03-29 01:30:00" << "2026-03-29 03:00";
    // As the editor takes it when picked by hand, rather than no date at all.
    QTest::newRow("spring, inside the skipped hour")
            << tomorrow << "02:30" << "2026-03-28 12:00:00" << "2026-03-29 02:30";
    // 02:00 comes round twice on this day, and reads as past from 02:20.
    QTest::newRow("autumn, inside the repeated hour")
            << today << "01:00" << "2026-10-25 02:20:00" << "2026-10-25 03:00";
}

void TestNewTaskDefaults::theDueMomentIsWorkedOut()
{
    QFETCH(QString, due);
    QFETCH(QString, time);
    QFETCH(QString, now);
    QFETCH(QString, expected);

    const QVariantMap fields = fieldsAt(dueOn(due, time), at(now));
    QCOMPARE(fields.value(QStringLiteral("dueDate")).toString() + QLatin1Char(' ')
             + fields.value(QStringLiteral("dueTime")).toString(), expected);
}

void TestNewTaskDefaults::theReminderNeedsADueDate()
{
    const QDateTime now = at(QStringLiteral("2026-12-27 10:20:00"));
    const QString nine = QStringLiteral("09:00");
    const QString reminder = QStringLiteral("reminder");

    QVERIFY(!fieldsAt(dueOn(QString(), nine, 15), now).contains(reminder));

    // 0 is a reminder at the due moment itself, not the lack of one.
    const QVariantMap atDue = fieldsAt(dueOn(QStringLiteral("tomorrow"), nine, 0), now);
    QVERIFY(atDue.contains(reminder));
    QCOMPARE(atDue.value(reminder).toInt(), 0);

    const QVariantMap none = fieldsAt(dueOn(QStringLiteral("today"), nine), now);
    QCOMPARE(none.value(reminder, -1).toInt(), -1);
}

void TestNewTaskDefaults::aStartIsNeverFilledIn()
{
    const QStringList days = QStringList() << QString() << QStringLiteral("today")
                                           << QStringLiteral("tomorrow");
    for (const QString &day : days) {
        const QVariantMap fields = fieldsAt(dueOn(day, QStringLiteral("09:00"), 15),
                                            at(QStringLiteral("2026-12-27 10:20:00")));
        QVERIFY(!fields.contains(QStringLiteral("startDate")));
        QVERIFY(!fields.contains(QStringLiteral("startTime")));
    }
}

void TestNewTaskDefaults::valuesOutsideTheSettingsFallBack()
{
    QCOMPARE(NewTaskDefaults::validDue(QStringLiteral("today")), QStringLiteral("today"));
    QCOMPARE(NewTaskDefaults::validDue(QStringLiteral("tomorrow")), QStringLiteral("tomorrow"));
    QCOMPARE(NewTaskDefaults::validDue(QStringLiteral("yesterday")), QString());

    const QString nine = QStringLiteral("09:00");
    QCOMPARE(NewTaskDefaults::validTime(QStringLiteral("23:59")), QStringLiteral("23:59"));
    QCOMPARE(NewTaskDefaults::validTime(QStringLiteral("24:00")), nine);
    QCOMPARE(NewTaskDefaults::validTime(QStringLiteral("noon")), nine);
    QCOMPARE(NewTaskDefaults::validTime(QString()), nine);

    const QVector<int> offered = QVector<int>() << -1 << 0 << 5 << 15 << 30 << 60 << 120 << 1440;
    for (int minutes : offered)
        QCOMPARE(NewTaskDefaults::validReminder(minutes), minutes);
    QCOMPARE(NewTaskDefaults::validReminder(7), -1);
    QCOMPARE(NewTaskDefaults::validReminder(-5), -1);
}

QTEST_APPLESS_MAIN(TestNewTaskDefaults)

#include "tst_newtaskdefaults.moc"
