#include <QtTest>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QStandardPaths>

#include "ics.h"
#include "store.h"
#include "types.h"
#include "url.h"

namespace {

const QString Server = QStringLiteral("https://cloud.example.org");
const QString CalendarHref = QStringLiteral("/remote.php/dav/calendars/alice/tasks/");
const QString Href = CalendarHref + QStringLiteral("plant.ics");
const QString Summary = QStringLiteral("Water the plants");

QString calendarFile(const QString &summary)
{
    return QStringLiteral("BEGIN:VCALENDAR\r\n"
                          "VERSION:2.0\r\n"
                          "PRODID:-//Askare//Askare//EN\r\n"
                          "BEGIN:VTODO\r\n"
                          "UID:plant\r\n"
                          "SUMMARY:") + summary + QStringLiteral("\r\n"
                          "DTSTAMP:20261214T090000Z\r\n"
                          "DUE;VALUE=DATE:20261220\r\n"
                          "END:VTODO\r\n"
                          "END:VCALENDAR\r\n");
}

// A row that has been written here and not yet sent: the one thing an account
// signing in over another must not find.
LocalTask owedTask()
{
    LocalTask task;
    task.href = Href;
    task.calendarHref = CalendarHref;
    task.uid = QStringLiteral("plant");
    task.ics = calendarFile(Summary);
    task.summary = Summary;
    task.status = QStringLiteral("NEEDS-ACTION");
    task.due = QStringLiteral("20261220");
    task.dirty = true;
    return task;
}

QString databasePath()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
            + QStringLiteral("/askare.db");
}

void removeDatabase()
{
    QFile::remove(databasePath());
}

// The file every install has before accounts were marked: the schema of that
// version and a row in it, and no meta table at all - which is what makes the
// account that opens it the one it belongs to.
bool writeFileFromBeforeAccounts()
{
    removeDatabase();
    QDir().mkpath(QFileInfo(databasePath()).path());

    bool written = false;
    {
        QSqlDatabase older = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"),
                                                        QStringLiteral("older"));
        older.setDatabaseName(databasePath());
        if (older.open()) {
            QSqlQuery query(older);
            const bool calendars = query.exec(QStringLiteral(
                    "CREATE TABLE calendars (href TEXT PRIMARY KEY, display_name TEXT,"
                    " color TEXT, ctag TEXT, sync_token TEXT)"));
            const bool tasks = query.exec(QStringLiteral(
                    "CREATE TABLE tasks (href TEXT PRIMARY KEY, calendar_href TEXT,"
                    " uid TEXT, etag TEXT, ics TEXT, summary TEXT, description TEXT,"
                    " status TEXT, completed TEXT, due TEXT, priority INTEGER,"
                    " reminder INTEGER DEFAULT -1, reminded_for TEXT, parent_uid TEXT,"
                    " location TEXT, url TEXT, tags TEXT, offered INTEGER DEFAULT 0,"
                    " dirty INTEGER DEFAULT 0, deleted INTEGER DEFAULT 0)"));

            QSqlQuery task(older);
            task.prepare(QStringLiteral(
                    "INSERT INTO tasks (href, calendar_href, uid, ics, summary,"
                    " status, due, dirty) VALUES (?, ?, ?, ?, ?, ?, ?, ?)"));
            task.addBindValue(Href);
            task.addBindValue(CalendarHref);
            task.addBindValue(QStringLiteral("plant"));
            task.addBindValue(calendarFile(Summary));
            task.addBindValue(Summary);
            task.addBindValue(QStringLiteral("NEEDS-ACTION"));
            task.addBindValue(QStringLiteral("20261220"));
            task.addBindValue(1);

            written = calendars && tasks && task.exec();
            older.close();
        }
    }
    QSqlDatabase::removeDatabase(QStringLiteral("older"));
    return written;
}

}

class TestStoreAccounts : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void accountKeyNamesTheSameAccountTheSameWay();
    void anotherAccountsRowsAreNotRead();
    void theSameAccountKeepsWhatItWrote();
    void aFileFromBeforeAccountsKeepsItsRows();
    void noAccountClaimsNothing();
};

void TestStoreAccounts::init()
{
    // Every test makes the file it wants, so none of them reads the rows of the
    // one before.
    removeDatabase();
}

void TestStoreAccounts::accountKeyNamesTheSameAccountTheSameWay()
{
    const QString key = Store::accountKey(Server, QStringLiteral("alice"));
    QVERIFY(!key.isEmpty());

    // The same server written another way is the same account.
    QCOMPARE(Store::accountKey(QStringLiteral("cloud.example.org/"),
                               QStringLiteral("alice")), key);
    QCOMPARE(Store::accountKey(QStringLiteral("HTTPS://Cloud.Example.ORG"),
                               QStringLiteral("alice")), key);

    // Another user or another server is another account, and no account at all
    // names nothing.
    QVERIFY(key != Store::accountKey(Server, QStringLiteral("bob")));
    QVERIFY(key != Store::accountKey(QStringLiteral("https://other.example.org"),
                                     QStringLiteral("alice")));
    QVERIFY(Store::accountKey(QString(), QStringLiteral("alice")).isEmpty());
    QVERIFY(Store::accountKey(Server, QString()).isEmpty());
}

void TestStoreAccounts::anotherAccountsRowsAreNotRead()
{
    {
        // A file that carries no mark is claimed by the first account that
        // opens it, and nothing of anyone's is let go of there.
        Store alice;
        QVERIFY(alice.open());
        QVERIFY(!alice.bindAccount(Server, QStringLiteral("alice")));
        QVERIFY(alice.upsertLocal(owedTask()));
        QCOMPARE(alice.dirtyCount(), 1);
    }

    // Another user on the same server signs in. What the first account had not
    // sent is neither shown nor offered to the second, and its own rows start
    // from nothing.
    Store bob;
    QVERIFY(bob.open());
    QVERIFY(bob.bindAccount(Server, QStringLiteral("bob")));
    QCOMPARE(bob.dirtyCount(), 0);
    QVERIFY(bob.tasks().isEmpty());
    QVERIFY(bob.task(Href).href.isEmpty());
    QVERIFY(bob.calendars().isEmpty());
}

void TestStoreAccounts::theSameAccountKeepsWhatItWrote()
{
    {
        Store first;
        QVERIFY(first.open());
        // Nothing of another account's is let go of: there is none here yet.
        QVERIFY(!first.bindAccount(Server, QStringLiteral("alice")));
        QVERIFY(first.upsertLocal(owedTask()));
    }

    // The app opens again on the account that wrote the row: nothing of it is
    // another's, so it is still owed and still here.
    Store again;
    QVERIFY(again.open());
    QVERIFY(!again.bindAccount(Server, QStringLiteral("alice")));
    QCOMPARE(again.dirtyCount(), 1);
    QCOMPARE(again.task(Href).summary, Summary);

    // The server written another way is the same account, and moves nothing.
    QVERIFY(!again.bindAccount(QStringLiteral("CLOUD.example.org/"),
                               QStringLiteral("alice")));
    QCOMPARE(again.dirtyCount(), 1);
}

void TestStoreAccounts::aFileFromBeforeAccountsKeepsItsRows()
{
    QVERIFY(writeFileFromBeforeAccounts());

    {
        // A build from before accounts were told apart left one file of rows
        // and no mark on it. The account that opens it keeps them, since they
        // are the rows it wrote, and nothing of another account is let go of.
        Store claimed;
        QVERIFY(claimed.open());
        QVERIFY(!claimed.bindAccount(Server, QStringLiteral("alice")));
        QCOMPARE(claimed.task(Href).summary, Summary);
        QCOMPARE(claimed.dirtyCount(), 1);
    }

    // And it was Alice's: the account that opens next and is not hers starts
    // with nothing rather than reading what she had not sent.
    Store bob;
    QVERIFY(bob.open());
    QVERIFY(bob.bindAccount(Server, QStringLiteral("bob")));
    QCOMPARE(bob.dirtyCount(), 0);
    QVERIFY(bob.task(Href).href.isEmpty());
}

void TestStoreAccounts::noAccountClaimsNothing()
{
    {
        // A file that carries no mark is claimed by the first account that
        // opens it, and nothing of anyone's is let go of there.
        Store alice;
        QVERIFY(alice.open());
        QVERIFY(!alice.bindAccount(Server, QStringLiteral("alice")));
        QVERIFY(alice.upsertLocal(owedTask()));
    }

    // Nobody signed in names no account, so no file is claimed and none is
    // emptied: the rows wait for the account that wrote them.
    Store nobody;
    QVERIFY(nobody.open());
    QVERIFY(!nobody.bindAccount(QString(), QStringLiteral("alice")));
    QVERIFY(!nobody.bindAccount(Server, QString()));
    QCOMPARE(nobody.dirtyCount(), 1);
    QCOMPARE(nobody.task(Href).summary, Summary);
}

int main(int argc, char *argv[])
{
    // The store keeps its database under the application's data directory, so
    // this run is given one of its own rather than the device's.
    QTemporaryDir data;
    qputenv("XDG_DATA_HOME", QFile::encodeName(data.path()));

    QCoreApplication app(argc, argv);
    app.setOrganizationName(QStringLiteral("org.frapps"));
    app.setApplicationName(QStringLiteral("askare-store-tests"));

    TestStoreAccounts test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_storeaccounts.moc"
