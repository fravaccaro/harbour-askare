#include <QtTest>

#include <ctime>
#include <functional>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QTemporaryDir>

#include "ics.h"
#include "reminders.h"
#include "store.h"
#include "taskedit.h"
#include "types.h"
#include "url.h"

namespace {

const QString Href = QStringLiteral("/calendars/fra/plants/plant.ics");
const QString CalendarHref = QStringLiteral("/calendars/fra/plants/");
const QString GardenTaskHref = QStringLiteral("/calendars/fra/garden/plant.ics");
const QString GardenHref = QStringLiteral("/calendars/fra/garden/");
const QString ShedHref = QStringLiteral("/calendars/fra/shed/");

QString calendarOf(const QString &todos)
{
    return QStringLiteral("BEGIN:VCALENDAR\r\n"
                          "VERSION:2.0\r\n"
                          "PRODID:-//Askare//Askare//EN\r\n")
            + todos + QStringLiteral("END:VCALENDAR\r\n");
}

// A task that does not repeat, with whatever else the file is given. The uid
// is "plant" unless a pull needs more than one task to tell apart.
QString plainFile(const QString &summary, const QString &extra,
                  const QString &uid = QStringLiteral("plant"))
{
    return calendarOf(QStringLiteral("BEGIN:VTODO\r\n"
                                     "UID:") + uid + QStringLiteral("\r\n"
                                     "SUMMARY:") + summary + QStringLiteral("\r\n"
                                     "DTSTAMP:20261214T090000Z\r\n"
                                     "DUE;VALUE=DATE:20261220\r\n")
                       + extra + QStringLiteral("END:VTODO\r\n"));
}

// A task whose due moment is a UTC stamp, as a client that writes UTC leaves it.
QString utcDueFile(const QString &summary, const QString &due)
{
    return calendarOf(QStringLiteral("BEGIN:VTODO\r\n"
                                     "UID:plant\r\n"
                                     "SUMMARY:") + summary + QStringLiteral("\r\n"
                                     "DTSTAMP:20261214T090000Z\r\n"
                                     "DUE:") + due + QStringLiteral("\r\n"
                                     "END:VTODO\r\n"));
}

// The master of a task that repeats every day from the day given.
QString masterTodo(const QString &start)
{
    return QStringLiteral("BEGIN:VTODO\r\n"
                          "UID:plant\r\n"
                          "SUMMARY:Water the plants\r\n"
                          "DTSTAMP:20261214T090000Z\r\n"
                          "DTSTART;VALUE=DATE:") + start + QStringLiteral("\r\n"
                          "DUE;VALUE=DATE:") + start + QStringLiteral("\r\n"
                          "RRULE:FREQ=DAILY\r\n"
                          "END:VTODO\r\n");
}

// An occurrence of that series, closed by whoever worked on it elsewhere.
QString overrideTodo(const QString &day)
{
    return QStringLiteral("BEGIN:VTODO\r\n"
                          "UID:plant\r\n"
                          "RECURRENCE-ID;VALUE=DATE:") + day + QStringLiteral("\r\n"
                          "DTSTART;VALUE=DATE:") + day + QStringLiteral("\r\n"
                          "DUE;VALUE=DATE:") + day + QStringLiteral("\r\n"
                          "STATUS:COMPLETED\r\n"
                          "END:VTODO\r\n");
}

// The row the store keeps for a resource, as a pull would leave it.
LocalTask storedTask(const QString &etag, const QString &ics)
{
    const TodoFields fields = Ics::parse(ics);
    LocalTask task;
    task.href = Href;
    task.calendarHref = CalendarHref;
    task.uid = fields.uid;
    task.etag = etag;
    task.ics = ics;
    task.summary = fields.summary;
    task.description = fields.description;
    task.status = fields.status;
    task.due = fields.due;
    task.priority = fields.priority;
    task.reminder = fields.reminder;
    return task;
}

RemoteTask remoteAt(const QString &href, const QString &etag, const QString &ics)
{
    RemoteTask task;
    task.href = href;
    task.etag = etag;
    task.ics = ics;
    return task;
}

RemoteTask remote(const QString &etag, const QString &ics)
{
    return remoteAt(Href, etag, ics);
}

// The fields an editor hands back: what it read, the version it read and the
// file it read from, then the text on show.
QVariantMap editorFields(const QString &summary, const QString &version,
                         const QString &file)
{
    QVariantMap fields;
    fields.insert(QStringLiteral("href"), Href);
    fields.insert(QStringLiteral("calendarHref"), CalendarHref);
    fields.insert(QStringLiteral("version"), version);
    fields.insert(QStringLiteral("file"), file);
    fields.insert(QStringLiteral("summary"), summary);
    fields.insert(QStringLiteral("status"), QStringLiteral("NEEDS-ACTION"));
    fields.insert(QStringLiteral("percent"), 0);
    fields.insert(QStringLiteral("priority"), 0);
    fields.insert(QStringLiteral("reminder"), -1);
    fields.insert(QStringLiteral("dueDate"), QStringLiteral("2026-12-20"));
    return fields;
}

// The device that will not write. The database refuses any row carrying this
// summary, which is all the store can tell of a disk with no room left or a
// file gone bad: the write is refused, and nothing about it reaches the disk.
const QString Refused = QStringLiteral("Refused by the device");

// The store keeps its rows on a connection of its own, named for the app, so
// the refusal is installed on that one. The triggers are dropped by init(),
// which is the one place a test starts from a database it can write.
QSqlDatabase storeDatabase()
{
    return QSqlDatabase::database(QStringLiteral("askare"));
}

bool refuseWrites(bool refused)
{
    QSqlQuery query(storeDatabase());
    if (!refused)
        return query.exec(QStringLiteral("DROP TRIGGER IF EXISTS refuse_insert"))
                && query.exec(QStringLiteral("DROP TRIGGER IF EXISTS refuse_update"))
                && query.exec(QStringLiteral("DROP TRIGGER IF EXISTS refuse_delete"));

    return query.exec(QStringLiteral(
                "CREATE TRIGGER IF NOT EXISTS refuse_insert BEFORE INSERT ON tasks"
                " WHEN NEW.summary = 'Refused by the device'"
                " BEGIN SELECT RAISE(ABORT, 'refused'); END"))
            && query.exec(QStringLiteral(
                "CREATE TRIGGER IF NOT EXISTS refuse_update BEFORE UPDATE ON tasks"
                " WHEN NEW.etag = 'refused' OR NEW.offered = 1"
                " BEGIN SELECT RAISE(ABORT, 'refused'); END"))
            && query.exec(QStringLiteral(
                "CREATE TRIGGER IF NOT EXISTS refuse_delete BEFORE DELETE ON tasks"
                " BEGIN SELECT RAISE(ABORT, 'refused'); END"));
}


// Where the store keeps its database: the same place `store.cpp` works it out,
// since the upgrade test has to write there before the store opens it.
QString databasePath()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
            + QStringLiteral("/askare.db");
}

// The store's connection is closed as closing the app closes it, so the open
// after it is the one a launch makes: the upgrade happens between two of them.
void closeStore()
{
    QSqlDatabase::database(QStringLiteral("askare"), false).close();
}

// A database file written by hand, as another version of the app - or a broken
// one - would leave it. Every statement has to run: a file that was only half
// written would make the tests say nothing about what they meant to.
bool writeDatabase(const std::function<bool(QSqlDatabase &)> &write)
{
    QFile::remove(databasePath());
    QDir().mkpath(QFileInfo(databasePath()).path());

    bool written = false;
    {
        QSqlDatabase older = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"),
                                                        QStringLiteral("older"));
        older.setDatabaseName(databasePath());
        if (older.open()) {
            written = write(older);
            older.close();
        }
    }
    QSqlDatabase::removeDatabase(QStringLiteral("older"));
    return written;
}

// The database the first version of the app left: its schema and a row of
// each, without any of the columns added since.
bool buildOlderDatabase()
{
    return writeDatabase([](QSqlDatabase &older) {
        QSqlQuery query(older);
        const bool calendars = query.exec(QStringLiteral(
                "CREATE TABLE calendars (href TEXT PRIMARY KEY, display_name TEXT,"
                " ctag TEXT, sync_token TEXT)"));
        const bool tasks = query.exec(QStringLiteral(
                "CREATE TABLE tasks (href TEXT PRIMARY KEY, calendar_href TEXT,"
                " uid TEXT, etag TEXT, ics TEXT, summary TEXT, description TEXT,"
                " status TEXT, completed TEXT, due TEXT, priority INTEGER,"
                " dirty INTEGER DEFAULT 0, deleted INTEGER DEFAULT 0)"));

        QSqlQuery calendar(older);
        calendar.prepare(QStringLiteral(
                "INSERT INTO calendars (href, display_name) VALUES (?, ?)"));
        calendar.addBindValue(CalendarHref);
        calendar.addBindValue(QStringLiteral("Plants"));

        QSqlQuery task(older);
        task.prepare(QStringLiteral(
                "INSERT INTO tasks (href, calendar_href, uid, etag, ics, summary,"
                " status, due, priority, dirty, deleted)"
                " VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"));
        task.addBindValue(Href);
        task.addBindValue(CalendarHref);
        task.addBindValue(QStringLiteral("plant"));
        task.addBindValue(QStringLiteral("v1"));
        task.addBindValue(plainFile(QStringLiteral("Water the plants"), QString()));
        task.addBindValue(QStringLiteral("Water the plants"));
        task.addBindValue(QStringLiteral("NEEDS-ACTION"));
        task.addBindValue(QStringLiteral("20261220"));
        task.addBindValue(5);
        task.addBindValue(1);
        task.addBindValue(0);

        return calendars && tasks && calendar.exec() && task.exec();
    });
}

// A tasks table the upgrade cannot bring up to this version: no href, which is
// the key every read is done by, and no ALTER that could add it.
bool buildBrokenDatabase()
{
    return writeDatabase([](QSqlDatabase &older) {
        QSqlQuery query(older);
        return query.exec(QStringLiteral("CREATE TABLE tasks (summary TEXT)"));
    });
}

}

class TestTaskEdit : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void composesOnTheFileTheTextWasReadFrom();
    void composesOnTheRowWithoutAFile();
    void completesTheOccurrenceTheDialogShowed();
    void asksAboutAChangeMadeWhileTheDialogWasHeld();
    void writesOverWhatItNeverReadWithoutTheVersion();
    void takesTheVersionTheRowCarries();
    void writesBackWhereItWasWhenTheTaskIsGone();
    void writesBackIntoTheListTheSaveNames();
    void namesANewTaskOfItsOwn();
    void theVanishedTaskIsOwedAtItsOwnAddress();
    void anEditFollowsTheTaskToTheListItMovedTo();
    void movesListOnlyWhenTheDialogNamesAnother();
    void aRefusedEditIsNotKept();
    void aRefusedSettleKeepsTheEditOwed();
    void aRefusedPullLeavesTheCacheAsItWas();
    void aRefusedMoveLeavesTheTaskWhereItWas();
    void aRefusedVersionIsNotAdopted();
    void aRefusedSignOutKeepsTheTasks();
    void aCreateOfferedAndUnansweredIsDeletedOnTheServer();
    void aTaskTheServerNeverSawIsLetGoOfAtOnce();
    void theOfferedMarkSurvivesAnEdit();
    void theOfferedMarkIsClearedByAnAnswer();
    void theOfferedMarkGoesWithAVersionAdopted();
    void aRefusedMarkIsAnswered();
    void countsWhatTheServerHasNotBeenTold();
    void theRowSurvivesTheDatabaseRoundTrip();
    void theColumnsFollowTheFile();
    void aPullReportsTheTasksItNoLongerFinds();
    void savingAUtcTaskKeepsTheMoment();
    void aUtcReminderAnnouncesTheLocalMoment();

private:
    Store m_store;
};

// The store opens on the database the first version of the app wrote, and the
// upgrade adds every column the task table has gained since: a column left out
// of migrate() makes the select fail, and the task is then found nowhere.
void TestTaskEdit::initTestCase()
{
    // Local times below are read in a zone with a fixed winter offset, so the
    // UTC conversions name a determinate local hour whatever the host's zone.
    qputenv("TZ", "Europe/Berlin");
    tzset();

    // A device with no database at all: the first launch, where the schema has
    // to be made rather than widened, and a row has to survive being written
    // and read back through it.
    QVERIFY(m_store.open());
    LocalTask fresh;
    fresh.href = Href;
    fresh.calendarHref = CalendarHref;
    fresh.uid = QStringLiteral("plant");
    fresh.ics = plainFile(QStringLiteral("Water the plants"), QString());
    fresh.summary = QStringLiteral("Water the plants");
    fresh.dirty = true;
    QVERIFY(m_store.upsertLocal(fresh));
    QCOMPARE(m_store.task(Href).summary, QStringLiteral("Water the plants"));

    // The launch after that one, on a schema already current: every ALTER fails
    // because its column is there, which is no reason to refuse the file - the
    // most common open of all, and the one the check could have spoiled.
    closeStore();
    QVERIFY(m_store.open());
    closeStore();

    // A schema the upgrade cannot bring up to this version is refused whole,
    // rather than left open with a column missing: every query would then fail
    // on its own and the app be empty with nothing said about why.
    QVERIFY(buildBrokenDatabase());
    QVERIFY(!m_store.open());
    QVERIFY(!m_store.isOpen());
    closeStore();

    // And the database every existing install has, opened on the next launch.
    QVERIFY(buildOlderDatabase());
    QVERIFY(m_store.open());

    const LocalTask task = m_store.task(Href);
    QCOMPARE(task.summary, QStringLiteral("Water the plants"));
    QCOMPARE(task.calendarHref, CalendarHref);
    QCOMPARE(task.uid, QStringLiteral("plant"));
    QCOMPARE(task.etag, QStringLiteral("v1"));
    QCOMPARE(task.priority, 5);
    QCOMPARE(task.due, QStringLiteral("20261220"));
    QVERIFY(task.dirty);
    QVERIFY(!task.deleted);

    // What the upgrade added reads as the default it was added with: a task
    // from before a column cannot know what it would have said.
    QCOMPARE(task.reminder, -1);
    QVERIFY(task.remindedFor.isEmpty());
    QVERIFY(task.parentUid.isEmpty());
    QVERIFY(task.location.isEmpty());
    QVERIFY(task.url.isEmpty());
    QVERIFY(task.tags.isEmpty());
    QVERIFY(!task.offered);

    // The list it sits in came through as well, its colour being one of the
    // columns added since.
    QCOMPARE(m_store.calendars().size(), 1);
    QCOMPARE(m_store.calendars().first().displayName, QStringLiteral("Plants"));
}

void TestTaskEdit::init()
{
    // The refusals a test installs are dropped before the cache is emptied:
    // the next test starts from a database that will write again.
    QVERIFY(refuseWrites(false));
    QVERIFY(m_store.clear());
}

// The dialog read the file as it stood, and a pull has replaced it since. The
// save is made over the file that was read: the editor's text, and nothing of
// the version that arrived after - no property Askare does not model, and no
// occurrence another client closed. The version it offers is the one it read,
// so the write is refused rather than landing over a change nobody saw.
void TestTaskEdit::composesOnTheFileTheTextWasReadFrom()
{
    const QString opened = plainFile(QStringLiteral("Water the plants"),
                                     QStringLiteral("SEQUENCE:1\r\n"));
    const QString pulled = plainFile(QStringLiteral("Water the plants, back door"),
                                     QStringLiteral("SEQUENCE:2\r\n"));

    const LocalTask composed = TaskEdit::compose(
                storedTask(QStringLiteral("v2"), pulled), opened,
                editorFields(QStringLiteral("Water the plants"), QStringLiteral("v1"),
                             opened));

    QCOMPARE(composed.summary, QStringLiteral("Water the plants"));
    QCOMPARE(composed.etag, QStringLiteral("v1"));
    QVERIFY(composed.dirty);
    QVERIFY(composed.ics.contains(QStringLiteral("SEQUENCE:1")));
    QVERIFY(!composed.ics.contains(QStringLiteral("SEQUENCE:2")));
}

// A tick from a list, a mark done, any writer that works from the row as it
// stands: no file and no version to give, so the row's own file is composed
// over and the version it carries is the one the write offers.
void TestTaskEdit::composesOnTheRowWithoutAFile()
{
    const QString pulled = plainFile(QStringLiteral("Water the plants, back door"),
                                     QStringLiteral("SEQUENCE:2\r\n"));

    const LocalTask composed = TaskEdit::compose(
                storedTask(QStringLiteral("v2"), pulled), QString(),
                editorFields(QStringLiteral("Water the plants"), QString(), QString()));

    QCOMPARE(composed.etag, QStringLiteral("v2"));
    QVERIFY(composed.ics.contains(QStringLiteral("SEQUENCE:2")));
}

// The dialog was held across a pull that closed the occurrence after the one
// it shows and moved the series past it. The completion it makes is the one it
// saw: the master moves to the day after the day on show, and no override is
// written - neither for the day it closed nor for the day another client closed.
void TestTaskEdit::completesTheOccurrenceTheDialogShowed()
{
    const QString opened = calendarOf(masterTodo(QStringLiteral("20261201")));
    const QString pulled = calendarOf(masterTodo(QStringLiteral("20261203"))
                                      + overrideTodo(QStringLiteral("20261202")));
    QCOMPARE(Ics::standing(pulled).occurrence.due, QStringLiteral("20261203"));

    QVariantMap fields = editorFields(QStringLiteral("Water the plants"),
                                      QStringLiteral("v1"), opened);
    fields.insert(QStringLiteral("status"), QStringLiteral("COMPLETED"));
    fields.insert(QStringLiteral("percent"), 100);
    fields.insert(QStringLiteral("startDate"), QStringLiteral("2026-12-01"));
    fields.insert(QStringLiteral("dueDate"), QStringLiteral("2026-12-01"));

    const LocalTask composed = TaskEdit::compose(
                storedTask(QStringLiteral("v2"), pulled), opened, fields);

    QVERIFY(!composed.ics.contains(QStringLiteral("RECURRENCE-ID;VALUE=DATE:20261201")));
    QVERIFY(!composed.ics.contains(QStringLiteral("RECURRENCE-ID;VALUE=DATE:20261202")));
    QVERIFY(composed.ics.contains(QStringLiteral("DTSTART;VALUE=DATE:20261202")));
    QCOMPARE(composed.etag, QStringLiteral("v1"));
}

// The composition is what the store keeps until the answer arrives, and the
// pull that follows reads the version the server holds: the pair to choose
// from is the text on show and the version that arrived, not an overwrite.
void TestTaskEdit::asksAboutAChangeMadeWhileTheDialogWasHeld()
{
    const QString opened = plainFile(QStringLiteral("Water the plants"), QString());
    const QString pulled = plainFile(QStringLiteral("Water the plants, back door"),
                                     QString());
    QVERIFY(m_store.mergeRemote(CalendarHref,
                                {remote(QStringLiteral("v2"), pulled)}).isEmpty());

    m_store.upsertLocal(TaskEdit::compose(
                            m_store.task(Href), opened,
                            editorFields(QStringLiteral("Water the plants"),
                                         QStringLiteral("v1"), opened)));

    const QVector<LocalTask> owed = m_store.dirtyTasks();
    QCOMPARE(owed.size(), 1);
    QCOMPARE(owed.first().etag, QStringLiteral("v1"));

    const QVector<RemoteTask> clashes =
            m_store.mergeRemote(CalendarHref,
                                {remote(QStringLiteral("v2"), pulled)});
    QCOMPARE(clashes.size(), 1);
    QCOMPARE(clashes.first().etag, QStringLiteral("v2"));
    QCOMPARE(m_store.task(Href).summary, QStringLiteral("Water the plants"));
}

// The other side of the same coin, and the reason the version and the file
// have to travel with the text: a save that works from the row takes the v2
// the pull left, is refused by nothing, and lands over the change.
void TestTaskEdit::writesOverWhatItNeverReadWithoutTheVersion()
{
    const QString pulled = plainFile(QStringLiteral("Water the plants, back door"),
                                     QString());
    QVERIFY(m_store.mergeRemote(CalendarHref,
                                {remote(QStringLiteral("v2"), pulled)}).isEmpty());

    m_store.upsertLocal(TaskEdit::compose(
                            m_store.task(Href), QString(),
                            editorFields(QStringLiteral("Water the plants"), QString(),
                                         QString())));

    QCOMPARE(m_store.task(Href).etag, QStringLiteral("v2"));
    QVERIFY(m_store.mergeRemote(CalendarHref,
                                {remote(QStringLiteral("v2"), pulled)}).isEmpty());
}

void TestTaskEdit::takesTheVersionTheRowCarries()
{
    LocalTask row;
    row.href = Href;
    row.etag = QStringLiteral("v2");

    QCOMPARE(TaskEdit::versionToWrite(row, QString()), QStringLiteral("v2"));
    QCOMPARE(TaskEdit::versionToWrite(row, QStringLiteral("v2")), QStringLiteral("v2"));
    QCOMPARE(TaskEdit::versionToWrite(row, QStringLiteral("v1")), QStringLiteral("v1"));
}

// A task deleted on the server while the dialog held it is not a task of its
// own: the text came from one, and the write puts it back where it was, under
// the uid the file names, so the subtasks that name it still follow. It is a
// create - there is no resource left to offer a version against - and the
// server answers whether the address is still free.
void TestTaskEdit::writesBackWhereItWasWhenTheTaskIsGone()
{
    const QString opened = plainFile(QStringLiteral("Water the plants"), QString());

    const LocalTask composed = TaskEdit::compose(
                LocalTask(), opened,
                editorFields(QStringLiteral("Water the plants"), QStringLiteral("v1"),
                             opened));

    QVERIFY(composed.etag.isEmpty());
    QCOMPARE(composed.uid, QStringLiteral("plant"));
    QCOMPARE(composed.href, Href);
    QCOMPARE(composed.calendarHref, CalendarHref);
    QVERIFY(composed.dirty);
    QVERIFY(composed.ics.contains(QStringLiteral("UID:plant")));
}

// The list was changed under the dialog as well: the task comes back in the
// list the save names, under the same uid rather than under a new one.
void TestTaskEdit::writesBackIntoTheListTheSaveNames()
{
    const QString opened = plainFile(QStringLiteral("Water the plants"), QString());
    QVariantMap fields = editorFields(QStringLiteral("Water the plants"),
                                      QStringLiteral("v1"), opened);
    fields.insert(QStringLiteral("calendarHref"),
                  QStringLiteral("/calendars/fra/garden/"));

    const LocalTask composed = TaskEdit::compose(LocalTask(), opened, fields);

    QCOMPARE(composed.uid, QStringLiteral("plant"));
    QCOMPARE(composed.href, QStringLiteral("/calendars/fra/garden/plant.ics"));
    QCOMPARE(composed.calendarHref, QStringLiteral("/calendars/fra/garden/"));
    QVERIFY(composed.etag.isEmpty());
}

// A task typed by hand names no file and no href to come back to, so it is
// given an identity of its own, under the list the save names.
void TestTaskEdit::namesANewTaskOfItsOwn()
{
    QVariantMap fields = editorFields(QStringLiteral("Water the plants"), QString(),
                                      QString());
    fields.insert(QStringLiteral("href"), QString());

    const LocalTask composed = TaskEdit::compose(LocalTask(), QString(), fields);

    QVERIFY(!composed.uid.isEmpty());
    QCOMPARE(composed.href, Url::taskHref(CalendarHref, composed.uid));
    QVERIFY(composed.etag.isEmpty());
    QVERIFY(composed.dirty);
    QVERIFY(composed.ics.contains(QStringLiteral("UID:") + composed.uid));
}

// The same walk through the store: the row the dialog opened on, a pull that
// finds the task gone, and the save that follows. The row comes back under its
// own href, which is the key it is read by, carrying the uid its subtasks name
// and no version at all - what goes out is the create.
void TestTaskEdit::theVanishedTaskIsOwedAtItsOwnAddress()
{
    const QString file = plainFile(QStringLiteral("Water the plants"), QString());
    QVERIFY(m_store.mergeRemote(CalendarHref,
                                {remote(QStringLiteral("v1"), file)}).isEmpty());
    const QString version = m_store.task(Href).etag;

    // The pull that brings the deletion removes the row: it is clean.
    QVERIFY(m_store.mergeRemote(CalendarHref, {}).isEmpty());
    QVERIFY(m_store.task(Href).href.isEmpty());

    m_store.upsertLocal(TaskEdit::compose(
                            m_store.task(Href), file,
                            editorFields(QStringLiteral("Water the plants"), version,
                                         file)));

    const LocalTask row = m_store.task(Href);
    QCOMPARE(row.uid, QStringLiteral("plant"));
    QCOMPARE(row.calendarHref, CalendarHref);
    QVERIFY(row.etag.isEmpty());
    QVERIFY(row.dirty);
    QCOMPARE(m_store.dirtyTasks().size(), 1);
}

// Another client carried the task to another list, so the href the dialog was
// opened on names nothing. It is not a task of its own: the row it went to is
// the task, found by the uid the edit carries, and the edit is written there.
// A text put back at the old href would be a second copy in the old list.
void TestTaskEdit::anEditFollowsTheTaskToTheListItMovedTo()
{
    const QString file = plainFile(QStringLiteral("Water the plants"), QString());
    QVERIFY(m_store.mergeRemote(GardenHref,
                                {remoteAt(GardenTaskHref, QStringLiteral("v2"), file)})
            .isEmpty());

    const LocalTask row = m_store.taskForEdit(Href, QStringLiteral("plant"));
    QCOMPARE(row.href, GardenTaskHref);
    QCOMPARE(row.etag, QStringLiteral("v2"));

    const LocalTask composed = TaskEdit::compose(
                row, file,
                editorFields(QStringLiteral("Water the plants"), QStringLiteral("v1"), file));

    // Where the task now lives, offered against the version the text was read
    // at rather than the one the moved resource carries, so the server refuses
    // it and the pull asks which of the two to keep.
    QCOMPARE(composed.href, GardenTaskHref);
    QCOMPARE(composed.calendarHref, GardenHref);
    QCOMPARE(composed.uid, QStringLiteral("plant"));
    QCOMPARE(composed.etag, QStringLiteral("v1"));

    m_store.upsertLocal(composed);
    QVERIFY(m_store.task(Href).href.isEmpty());
    QCOMPARE(m_store.dirtyTasks().size(), 1);

    const QVector<RemoteTask> clashes =
            m_store.mergeRemote(GardenHref,
                                {remoteAt(GardenTaskHref, QStringLiteral("v2"), file)});
    QCOMPARE(clashes.size(), 1);
    QCOMPARE(m_store.task(GardenTaskHref).summary, QStringLiteral("Water the plants"));
}

// The dialog's list is the one it was opened in, which is no move by itself: a
// task another client has carried elsewhere stays there. Only a list the dialog
// names, and the task is not already in, carries it.
void TestTaskEdit::movesListOnlyWhenTheDialogNamesAnother()
{
    const LocalTask here = storedTask(QStringLiteral("v1"), QString());
    QVERIFY(!TaskEdit::movesList(Href, here, CalendarHref));
    QVERIFY(TaskEdit::movesList(Href, here, ShedHref));

    LocalTask elsewhere = storedTask(QStringLiteral("v2"), QString());
    elsewhere.href = GardenTaskHref;
    elsewhere.calendarHref = GardenHref;
    // Opened in the plants list and left there: the task stays where it went.
    QVERIFY(!TaskEdit::movesList(Href, elsewhere, CalendarHref));
    // Named the list it has already been carried to: nothing to carry.
    QVERIFY(!TaskEdit::movesList(Href, elsewhere, GardenHref));
    // Named a third list: the task goes on from where it is.
    QVERIFY(TaskEdit::movesList(Href, elsewhere, ShedHref));

    // A task typed by hand, and one the store has lost, are written where the
    // save names rather than being carried anywhere.
    QVERIFY(!TaskEdit::movesList(QString(), LocalTask(), GardenHref));
    QVERIFY(!TaskEdit::movesList(Href, LocalTask(), GardenHref));
}

// A device that will not keep the edit answers, so the caller knows the text is
// not on it: the dialog has already been accepted, and the only way to keep
// what was typed is for the caller to take it back.
void TestTaskEdit::aRefusedEditIsNotKept()
{
    const QString file = plainFile(QStringLiteral("Water the plants"), QString());
    QVERIFY(m_store.mergeRemote(CalendarHref,
                                {remote(QStringLiteral("v1"), file)}).isEmpty());

    QVERIFY(refuseWrites(true));

    const LocalTask composed = TaskEdit::compose(
                m_store.task(Href), file,
                editorFields(Refused, QStringLiteral("v1"), file));
    QVERIFY(!m_store.upsertLocal(composed));

    // What is on the device is the task as it was: the text, the version, and
    // nothing owed to the server.
    QCOMPARE(m_store.task(Href).summary, QStringLiteral("Water the plants"));
    QCOMPARE(m_store.task(Href).etag, QStringLiteral("v1"));
    QVERIFY(m_store.dirtyTasks().isEmpty());
}

// The settle of a task the server has taken is one write: the version and the
// text land together, or neither does. A device that took the version and not
// the text would settle an edit nobody has seen, and the next pull would write
// the server's over it without a word.
void TestTaskEdit::aRefusedSettleKeepsTheEditOwed()
{
    const QString file = plainFile(QStringLiteral("Water the plants"), QString());
    QVERIFY(m_store.mergeRemote(CalendarHref,
                                {remote(QStringLiteral("v1"), file)}).isEmpty());

    LocalTask mine = m_store.task(Href);
    mine.summary = QStringLiteral("Water the plants, back door");
    mine.etag = QStringLiteral("v1");
    mine.dirty = true;
    QVERIFY(m_store.upsertLocal(mine));

    QVERIFY(refuseWrites(true));

    const RemoteTask theirs = remote(QStringLiteral("v2"),
                                     plainFile(Refused, QString()));
    QVERIFY(!m_store.acceptRemote(CalendarHref, theirs));

    const LocalTask after = m_store.task(Href);
    QVERIFY(after.dirty);
    QCOMPARE(after.etag, QStringLiteral("v1"));
    QCOMPARE(after.summary, QStringLiteral("Water the plants, back door"));
}

// A pull is one write as well: what the device refused nothing of is kept, and
// the cache is the one it was before the refresh rather than half of a pull
// short of it.
void TestTaskEdit::aRefusedPullLeavesTheCacheAsItWas()
{
    const QString file = plainFile(QStringLiteral("Water the plants"), QString());
    QVERIFY(m_store.mergeRemote(CalendarHref,
                                {remote(QStringLiteral("v1"), file)}).isEmpty());

    QVERIFY(refuseWrites(true));

    const QVector<RemoteTask> clashes = m_store.mergeRemote(CalendarHref,
            {remote(QStringLiteral("v2"),
                    plainFile(QStringLiteral("Water the plants, back door"), QString())),
             remoteAt(QStringLiteral("/calendars/fra/plants/other.ics"),
                      QStringLiteral("v1"), plainFile(Refused, QString()))});

    QVERIFY(clashes.isEmpty());
    QCOMPARE(m_store.task(Href).etag, QStringLiteral("v1"));
    QCOMPARE(m_store.task(Href).summary, QStringLiteral("Water the plants"));
}

// A move is one write too: the subtree is written where it is going and the
// originals retired together, so a device that refuses part of it leaves the
// task in the list it was in rather than in both or in neither.
void TestTaskEdit::aRefusedMoveLeavesTheTaskWhereItWas()
{
    LocalTask task;
    task.href = Href;
    task.calendarHref = CalendarHref;
    task.uid = QStringLiteral("plant");
    task.etag = QStringLiteral("v1");
    task.ics = plainFile(QStringLiteral("Water the plants"), QString());
    task.summary = QStringLiteral("Water the plants");
    QVERIFY(m_store.upsertLocal(task));

    // A subtask the device will not write, so the move lands part of the way
    // through: the task is already at its new href when the refusal comes.
    LocalTask child;
    child.href = QStringLiteral("/calendars/fra/plants/seed.ics");
    child.calendarHref = CalendarHref;
    child.uid = QStringLiteral("seed");
    child.etag = QStringLiteral("v1");
    child.parentUid = task.uid;
    child.ics = plainFile(Refused, QString());
    child.summary = Refused;
    QVERIFY(m_store.upsertLocal(child));

    QVector<LocalTask> written;
    QVector<LocalTask> retired;
    for (const LocalTask &origin : m_store.descendants(Href)) {
        LocalTask next = origin;
        next.href = GardenHref + origin.uid + QStringLiteral(".ics");
        next.calendarHref = GardenHref;
        next.etag.clear();
        written.append(next);
        retired.append(origin);
    }
    LocalTask moved = task;
    moved.href = GardenTaskHref;
    moved.calendarHref = GardenHref;
    moved.etag.clear();
    written.append(moved);
    retired.append(task);
    QCOMPARE(written.size(), 2);

    QVERIFY(refuseWrites(true));
    QVERIFY(!m_store.carryOver(written, retired));

    // Both are still where they were, and nothing was written into the list
    // they were being carried to.
    QCOMPARE(m_store.task(Href).href, Href);
    QVERIFY(!m_store.task(Href).deleted);
    QCOMPARE(m_store.task(QStringLiteral("/calendars/fra/plants/seed.ics")).href,
             QStringLiteral("/calendars/fra/plants/seed.ics"));
    QVERIFY(m_store.task(GardenTaskHref).href.isEmpty());
    QVERIFY(m_store.task(GardenHref + QStringLiteral("seed.ics")).href.isEmpty());
}

// A version adopted by an update answers as well: a device that refuses it
// leaves the row with the one it had, so the write that follows is offered
// against the same version as before.
void TestTaskEdit::aRefusedVersionIsNotAdopted()
{
    const QString file = plainFile(QStringLiteral("Water the plants"), QString());
    QVERIFY(m_store.mergeRemote(CalendarHref,
                                {remote(QStringLiteral("v1"), file)}).isEmpty());

    QVERIFY(refuseWrites(true));
    QVERIFY(!m_store.setEtag(Href, QStringLiteral("refused")));
    QCOMPARE(m_store.task(Href).etag, QStringLiteral("v1"));
}

// Signing out empties the copy on the device, and a device that will not empty
// it says so rather than leaving the last account's tasks behind a sign-in
// page that promises they are gone.
void TestTaskEdit::aRefusedSignOutKeepsTheTasks()
{
    const QString file = plainFile(QStringLiteral("Water the plants"), QString());
    QVERIFY(m_store.mergeRemote(CalendarHref,
                                {remote(QStringLiteral("v1"), file)}).isEmpty());

    QVERIFY(refuseWrites(true));
    QVERIFY(!m_store.clear());
    QCOMPARE(m_store.task(Href).summary, QStringLiteral("Water the plants"));
}

// A task the server has never answered for may be on the server all the same:
// a create whose reply never came home was made there just as likely as not.
// Deleting it here asks the server to delete it, whose 404 for an href it does
// not hold is a success, rather than dropping the row and leaving a copy that
// the next pull brings back.
void TestTaskEdit::aCreateOfferedAndUnansweredIsDeletedOnTheServer()
{
    LocalTask task = storedTask(QString(), plainFile(QStringLiteral("Water the plants"),
                                                     QString()));
    task.etag.clear();
    task.dirty = true;
    QVERIFY(m_store.upsertLocal(task));
    QVERIFY(m_store.markOffered(Href));
    QVERIFY(m_store.task(Href).offered);

    QVERIFY(m_store.retire(m_store.task(Href)));

    const LocalTask after = m_store.task(Href);
    QVERIFY(after.deleted);
    QVERIFY(after.dirty);
    QCOMPARE(m_store.dirtyTasks().size(), 1);
}

// One that was never offered has nothing on the server to delete, so it goes at
// once rather than waiting for a round trip that would only answer 404.
void TestTaskEdit::aTaskTheServerNeverSawIsLetGoOfAtOnce()
{
    LocalTask task = storedTask(QString(), plainFile(QStringLiteral("Water the plants"),
                                                     QString()));
    task.etag.clear();
    task.dirty = true;
    QVERIFY(m_store.upsertLocal(task));
    QVERIFY(!m_store.task(Href).offered);

    QVERIFY(m_store.retire(m_store.task(Href)));

    QVERIFY(m_store.task(Href).href.isEmpty());
}

// An edit of a create whose answer is still owed keeps the mark: it goes out as
// a conditional write at the same address, and a delete that follows is still
// one to ask the server about.
void TestTaskEdit::theOfferedMarkSurvivesAnEdit()
{
    const QString file = plainFile(QStringLiteral("Water the plants"), QString());
    LocalTask task = storedTask(QString(), file);
    task.etag.clear();
    task.dirty = true;
    QVERIFY(m_store.upsertLocal(task));
    QVERIFY(m_store.markOffered(Href));

    const LocalTask composed = TaskEdit::compose(
                m_store.task(Href), file,
                editorFields(QStringLiteral("Water the plants, back door"), QString(), file));
    QVERIFY(m_store.upsertLocal(composed));

    QVERIFY(m_store.task(Href).offered);
}

// The answer settles the doubt, so the mark goes with it.
void TestTaskEdit::theOfferedMarkIsClearedByAnAnswer()
{
    LocalTask task = storedTask(QString(), plainFile(QStringLiteral("Water the plants"),
                                                     QString()));
    task.etag.clear();
    task.dirty = true;
    QVERIFY(m_store.upsertLocal(task));
    QVERIFY(m_store.markOffered(Href));

    QVERIFY(m_store.markClean(Href, QStringLiteral("v1")));

    QVERIFY(!m_store.task(Href).offered);
    QVERIFY(!m_store.task(Href).dirty);
}

// A device that will not take the mark answers, and the caller holds the row
// back rather than sending a create whose doubt it cannot record.
void TestTaskEdit::aRefusedMarkIsAnswered()
{
    LocalTask task = storedTask(QString(), plainFile(QStringLiteral("Water the plants"),
                                                     QString()));
    task.etag.clear();
    task.dirty = true;
    QVERIFY(m_store.upsertLocal(task));

    QVERIFY(refuseWrites(true));
    QVERIFY(!m_store.markOffered(Href));

    QVERIFY(!m_store.task(Href).offered);
}

// The number the page before signing out shows: a change and a delete alike,
// counted whether or not anything is in doubt, and nothing at all once the
// server has been told.
void TestTaskEdit::countsWhatTheServerHasNotBeenTold()
{
    QCOMPARE(m_store.dirtyCount(), 0);
    const QString file = plainFile(QStringLiteral("Water the plants"), QString());
    QVERIFY(m_store.mergeRemote(CalendarHref,
                                {remote(QStringLiteral("v1"), file)}).isEmpty());
    // A pull is nothing owed: it is the server telling, not the phone.
    QCOMPARE(m_store.dirtyCount(), 0);

    LocalTask mine = m_store.task(Href);
    mine.summary = QStringLiteral("Water the plants, back door");
    mine.dirty = true;
    QVERIFY(m_store.upsertLocal(mine));
    QCOMPARE(m_store.dirtyCount(), 1);

    // A delete still to go out is work the phone would lose just the same.
    QVERIFY(m_store.markDeleted(Href));
    QCOMPARE(m_store.dirtyCount(), 1);

    QVERIFY(m_store.markClean(Href, QStringLiteral("v2")));
    QCOMPARE(m_store.dirtyCount(), 0);
}

// A task the listing no longer carries is reported with the uid it names, which
// is what lets the pull tell one carried to another list from one deleted here.
// A row still owed here is not reported at all - the server has not been told
// about it, so its absence says nothing - and a pull the device refused says
// nothing either, having dropped nothing.
void TestTaskEdit::aPullReportsTheTasksItNoLongerFinds()
{
    const QString first = plainFile(QStringLiteral("Water the plants"), QString());
    const QString second = plainFile(QStringLiteral("Sweep the path"), QString(),
                                     QStringLiteral("seed"));
    const QString secondHref = QStringLiteral("/calendars/fra/plants/seed.ics");
    QVERIFY(m_store.mergeRemote(CalendarHref,
                                {remote(QStringLiteral("v1"), first),
                                 remoteAt(secondHref, QStringLiteral("v1"), second)})
            .isEmpty());

    // Owed here: the pull may not drop it, and has nothing to report.
    LocalTask mine = m_store.task(secondHref);
    mine.summary = QStringLiteral("Sweep the path, later");
    mine.dirty = true;
    QVERIFY(m_store.upsertLocal(mine));

    QVector<LocalTask> gone;
    QVERIFY(m_store.mergeRemote(CalendarHref, {remote(QStringLiteral("v1"), first)},
                                &gone).isEmpty());
    QVERIFY(gone.isEmpty());
    QCOMPARE(m_store.task(secondHref).summary, QStringLiteral("Sweep the path, later"));

    // Settled, so the same listing drops it, and the pull says what went.
    QVERIFY(m_store.markClean(secondHref, QStringLiteral("v1")));
    gone.clear();
    QVERIFY(m_store.mergeRemote(CalendarHref, {remote(QStringLiteral("v1"), first)},
                                &gone).isEmpty());
    QCOMPARE(gone.size(), 1);
    QCOMPARE(gone.first().href, secondHref);
    QCOMPARE(gone.first().uid, QStringLiteral("seed"));
    QVERIFY(m_store.task(secondHref).href.isEmpty());

    // A pull the device refused part of dropped nothing, and says nothing: the
    // rollback leaves the task where the report would have said it had gone.
    QVERIFY(m_store.mergeRemote(CalendarHref,
                                {remote(QStringLiteral("v1"), first),
                                 remoteAt(secondHref, QStringLiteral("v1"), second)})
            .isEmpty());
    QVERIFY(refuseWrites(true));
    gone.clear();
    QVERIFY(m_store.mergeRemote(CalendarHref, {remote(QStringLiteral("v2"), first)},
                                &gone).isEmpty());
    QVERIFY(gone.isEmpty());
    QCOMPARE(m_store.task(secondHref).href, secondHref);
}

// A version can only come from an answer, so the doubt a create was in is
// settled with it - while the row stays owed, its text still to go out.
void TestTaskEdit::theOfferedMarkGoesWithAVersionAdopted()
{
    LocalTask task = storedTask(QString(), plainFile(QStringLiteral("Water the plants"),
                                                     QString()));
    task.etag.clear();
    task.dirty = true;
    QVERIFY(m_store.upsertLocal(task));
    QVERIFY(m_store.markOffered(Href));

    QVERIFY(m_store.setEtag(Href, QStringLiteral("v2")));

    QVERIFY(!m_store.task(Href).offered);
    QVERIFY(m_store.task(Href).dirty);
    QCOMPARE(m_store.task(Href).etag, QStringLiteral("v2"));
}

// Every field of a task, written and read back: the columns are named in one
// list now, and a transposition in it would put one field's value in another's
// place with nothing else in the app to notice.
void TestTaskEdit::theRowSurvivesTheDatabaseRoundTrip()
{
    LocalTask task;
    task.href = Href;
    task.calendarHref = CalendarHref;
    task.uid = QStringLiteral("plant");
    task.etag = QStringLiteral("v1");
    task.ics = plainFile(QStringLiteral("Water the plants"), QString());
    task.summary = QStringLiteral("Water the plants");
    task.description = QStringLiteral("In the greenhouse");
    task.location = QStringLiteral("Greenhouse");
    task.url = QStringLiteral("https://example.org/plants");
    task.tags = QStringList() << QStringLiteral("home") << QStringLiteral("garden");
    task.status = QStringLiteral("IN-PROCESS");
    task.completed = QStringLiteral("20261214T090000Z");
    task.due = QStringLiteral("20261220");
    task.parentUid = QStringLiteral("shed");
    task.priority = 5;
    task.reminder = 30;
    task.remindedFor = QStringLiteral("20261220T1200");
    task.dirty = true;
    task.deleted = false;
    task.offered = true;
    QVERIFY(m_store.upsertLocal(task));

    const LocalTask back = m_store.task(Href);
    QCOMPARE(back.href, task.href);
    QCOMPARE(back.calendarHref, task.calendarHref);
    QCOMPARE(back.uid, task.uid);
    QCOMPARE(back.etag, task.etag);
    QCOMPARE(back.ics, task.ics);
    QCOMPARE(back.summary, task.summary);
    QCOMPARE(back.description, task.description);
    QCOMPARE(back.location, task.location);
    QCOMPARE(back.url, task.url);
    QCOMPARE(back.tags, task.tags);
    QCOMPARE(back.status, task.status);
    QCOMPARE(back.completed, task.completed);
    QCOMPARE(back.due, task.due);
    QCOMPARE(back.parentUid, task.parentUid);
    QCOMPARE(back.priority, task.priority);
    QCOMPARE(back.reminder, task.reminder);
    QCOMPARE(back.remindedFor, task.remindedFor);
    QCOMPARE(back.dirty, task.dirty);
    QCOMPARE(back.deleted, task.deleted);
    QCOMPARE(back.offered, task.offered);
}

// The columns are the file read into a table: search, the filters, the cover
// counts and the reminders read them, while the editor and the list read the
// file. A save that wrote one without the other would leave the app disagreeing
// with itself about the same task.
void TestTaskEdit::theColumnsFollowTheFile()
{
    const QString file = plainFile(QStringLiteral("Water the plants"), QString());
    QVERIFY(m_store.mergeRemote(CalendarHref,
                                {remote(QStringLiteral("v1"), file)}).isEmpty());

    QVariantMap fields = editorFields(QStringLiteral("Water the plants, back door"),
                                      QStringLiteral("v1"), file);
    fields.insert(QStringLiteral("description"), QStringLiteral("In the greenhouse"));
    fields.insert(QStringLiteral("location"), QStringLiteral("Greenhouse"));
    fields.insert(QStringLiteral("url"), QStringLiteral("https://example.org/plants"));
    fields.insert(QStringLiteral("tags"),
                  QStringList() << QStringLiteral("home") << QStringLiteral("garden"));
    fields.insert(QStringLiteral("status"), QStringLiteral("IN-PROCESS"));
    fields.insert(QStringLiteral("percent"), 40);
    fields.insert(QStringLiteral("priority"), 5);
    fields.insert(QStringLiteral("reminder"), 30);
    fields.insert(QStringLiteral("dueTime"), QStringLiteral("09:00"));

    QVERIFY(m_store.upsertLocal(TaskEdit::compose(m_store.task(Href), file, fields)));

    const LocalTask row = m_store.task(Href);
    const TodoFields written = Ics::parse(row.ics);
    QCOMPARE(row.summary, written.summary);
    QCOMPARE(row.description, written.description);
    QCOMPARE(row.location, written.location);
    QCOMPARE(row.url, written.url);
    QCOMPARE(row.tags, written.tags);
    QCOMPARE(row.status, written.status);
    QCOMPARE(row.completed, written.completed);
    QCOMPARE(row.due, written.due);
    QCOMPARE(row.priority, written.priority);
    QCOMPARE(row.reminder, written.reminder);
    QCOMPARE(row.parentUid, written.parentUid);
    QCOMPARE(row.uid, written.uid);
}

// The editor shows a UTC task in local time, and the save puts that same
// moment back: the task does not move by the zone's offset.
void TestTaskEdit::savingAUtcTaskKeepsTheMoment()
{
    const QString file = utcDueFile(QStringLiteral("Water the plants"),
                                    QStringLiteral("20261221T090000Z"));
    const TodoFields shown = Ics::parse(file);

    // What Session::taskFields hands the editor: the local moment, not the
    // raw UTC hour.
    QVariantMap fields = editorFields(QStringLiteral("Water the plants"),
                                      QStringLiteral("v1"), file);
    fields.insert(QStringLiteral("dueDate"), Ics::dateFromDue(shown.due));
    fields.insert(QStringLiteral("dueTime"), Ics::timeFromDue(shown.due));
    QCOMPARE(fields.value(QStringLiteral("dueDate")).toString(), QStringLiteral("2026-12-21"));
    QCOMPARE(fields.value(QStringLiteral("dueTime")).toString(), QStringLiteral("10:00"));

    const LocalTask composed = TaskEdit::compose(storedTask(QStringLiteral("v1"), file),
                                                 file, fields);
    const TodoFields written = Ics::parse(composed.ics);
    QCOMPARE(written.due, QStringLiteral("20261221T100000"));
    // The moment on disk is the one it was: saving did not shift the task.
    QCOMPARE(Ics::dueDateTime(written.due), Ics::dueDateTime(shown.due));
}

// A UTC task's reminder announces the same local time the row shows; the
// trigger and the text both come from the local moment, not the raw UTC hour.
void TestTaskEdit::aUtcReminderAnnouncesTheLocalMoment()
{
    const QString file = utcDueFile(QStringLiteral("Water the plants"),
                                    QStringLiteral("20261210T090000Z"));
    LocalTask task = storedTask(QStringLiteral("v1"), file);
    task.reminder = 0;
    QVERIFY(m_store.upsertLocal(task));

    Reminders reminders(&m_store);
    QString announced;
    QObject::connect(&reminders, &Reminders::due,
                     [&announced](const QString &, const QString &, const QString &dueText,
                                  const QString &) { announced = dueText; });
    reminders.check();
    QCOMPARE(announced, QStringLiteral("2026-12-10 10:00"));
}

int main(int argc, char *argv[])
{
    // The store keeps its database under the application's data directory, so
    // this run is given one of its own rather than the device's.
    QTemporaryDir data;
    qputenv("XDG_DATA_HOME", QFile::encodeName(data.path()));

    QCoreApplication app(argc, argv);
    app.setOrganizationName(QStringLiteral("org.frapps"));
    app.setApplicationName(QStringLiteral("askare-tests"));

    TestTaskEdit test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_taskedit.moc"
