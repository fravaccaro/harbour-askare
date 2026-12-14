#include <QtTest>

#include "defaultlist.h"
#include "types.h"

class TestDefaultList : public QObject
{
    Q_OBJECT

private slots:
    void namesCalendar();
    void listsCalendar();
};

// A stored default between All, the built-in views and a saved search names no
// task list; anything else is taken for a calendar href.
void TestDefaultList::namesCalendar()
{
    QVERIFY(!DefaultList::namesCalendar(QString()));
    QVERIFY(!DefaultList::namesCalendar(QStringLiteral("current")));
    QVERIFY(!DefaultList::namesCalendar(QStringLiteral("today")));
    QVERIFY(!DefaultList::namesCalendar(QStringLiteral("important")));
    QVERIFY(!DefaultList::namesCalendar(QStringLiteral("completed")));
    QVERIFY(!DefaultList::namesCalendar(QStringLiteral("smart:3")));

    QVERIFY(DefaultList::namesCalendar(QStringLiteral("/dav/calendars/me/tasks/")));
}

// Membership is read the way the colour bar compares the same hrefs, so one
// written with or without its trailing slash names the same list.
void TestDefaultList::listsCalendar()
{
    CalendarInfo tasks;
    tasks.href = QStringLiteral("/dav/calendars/me/tasks/");

    CalendarInfo home;
    home.href = QStringLiteral("/dav/calendars/me/home/");

    const QVector<CalendarInfo> calendars = QVector<CalendarInfo>() << tasks << home;

    QVERIFY(DefaultList::listsCalendar(calendars, tasks.href));
    QVERIFY(DefaultList::listsCalendar(calendars, QStringLiteral("/dav/calendars/me/tasks")));
    QVERIFY(DefaultList::listsCalendar(calendars, QStringLiteral("/dav/calendars/me/home/")));

    QVERIFY(!DefaultList::listsCalendar(calendars, QStringLiteral("/dav/calendars/me/gone/")));
    QVERIFY(!DefaultList::listsCalendar(QVector<CalendarInfo>(), tasks.href));
}

QTEST_APPLESS_MAIN(TestDefaultList)

#include "tst_defaultlist.moc"
