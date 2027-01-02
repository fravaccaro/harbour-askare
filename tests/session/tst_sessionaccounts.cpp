#include <QDir>
#include <ctime>
#include <QHash>
#include <QHostAddress>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkProxyFactory>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTcpSocket>
#include <QtTest>

#include "calendarmodel.h"
#include "config.h"
#include "ics.h"
#include "smartlistmodel.h"
#include "store.h"
#include "taskmodel.h"
#include "session.h"

// Just enough of a Nextcloud server for the login flow, the discovery of the
// task lists, a pull and a write. It records every write to the tasks, so a
// test can say what was offered and to which account's list.
class FakeServer : public QObject
{
    Q_OBJECT

public:
    ~FakeServer() override
    {
        // The connections outlive the members they read, so they are cut
        // before the socket children are taken down with the server.
        const QList<QTcpSocket *> sockets = m_server.findChildren<QTcpSocket *>();
        for (int i = 0; i < sockets.size(); ++i)
            disconnect(sockets.at(i), nullptr, this, nullptr);
        m_server.close();
    }

    bool start()
    {
        connect(&m_server, &QTcpServer::newConnection, this, &FakeServer::onNewConnection);
        return m_server.listen(QHostAddress::LocalHost, 0);
    }

    QString baseUrl() const
    {
        return QStringLiteral("http://127.0.0.1:%1").arg(m_server.serverPort());
    }

    void setLoginName(const QString &name) { m_loginName = name; }

    QVector<QByteArray> writes;
    int tasksRead = 0;

private slots:
    void onNewConnection()
    {
        while (m_server.hasPendingConnections())
        {
            QTcpSocket *socket = m_server.nextPendingConnection();
            connect(socket, &QTcpSocket::readyRead, this, [this, socket]() {
                handleAvailable(socket);
            });
            connect(socket, &QTcpSocket::disconnected, this, [this, socket]() {
                m_buffers.remove(socket);
                socket->deleteLater();
            });
        }
    }

private:
    static QByteArray json(const QJsonObject &object)
    {
        return QJsonDocument(object).toJson(QJsonDocument::Compact);
    }

    static QByteArray replyBytes(int status, const QByteArray &body,
                                 const QByteArray &extra = QByteArray())
    {
        const QByteArray reason = status == 207 ? QByteArray("Multi-Status")
                                  : status == 201 ? QByteArray("Created")
                                                  : QByteArray("OK");
        return "HTTP/1.1 " + QByteArray::number(status) + ' ' + reason
                + "\r\nContent-Type: application/xml; charset=utf-8\r\n"
                + extra
                + "Content-Length: " + QByteArray::number(body.size())
                + "\r\nConnection: keep-alive\r\n\r\n" + body;
    }

    static QByteArray principalAnswer(const QString &user)
    {
        return "<?xml version=\"1.0\"?>"
               "<d:multistatus xmlns:d=\"DAV:\"><d:response>"
               "<d:href>/remote.php/dav/</d:href><d:propstat><d:prop>"
               "<d:current-user-principal><d:href>/remote.php/dav/principals/users/"
                + user.toUtf8() + "/</d:href></d:current-user-principal>"
               "</d:prop><d:status>HTTP/1.1 200 OK</d:status></d:propstat>"
               "</d:response></d:multistatus>";
    }

    static QByteArray homeAnswer(const QString &user)
    {
        return "<?xml version=\"1.0\"?>"
               "<d:multistatus xmlns:d=\"DAV:\""
               " xmlns:c=\"urn:ietf:params:xml:ns:caldav\"><d:response>"
               "<d:href>/remote.php/dav/principals/users/" + user.toUtf8() + "/</d:href>"
               "<d:propstat><d:prop>"
               "<c:calendar-home-set><d:href>/remote.php/dav/calendars/"
                + user.toUtf8() + "/</d:href></c:calendar-home-set>"
               "</d:prop><d:status>HTTP/1.1 200 OK</d:status></d:propstat>"
               "</d:response></d:multistatus>";
    }

    // One task list, named after the account it hangs under: the same server
    // serving two accounts serves them under paths of their own.
    static QByteArray calendarsAnswer(const QString &user)
    {
        return "<?xml version=\"1.0\"?>"
               "<d:multistatus xmlns:d=\"DAV:\""
               " xmlns:c=\"urn:ietf:params:xml:ns:caldav\">"
               "<d:response><d:href>/remote.php/dav/calendars/" + user.toUtf8() + "/</d:href>"
               "<d:propstat><d:prop><d:resourcetype><d:collection/></d:resourcetype>"
               "<d:displayname>Calendars</d:displayname></d:prop>"
               "<d:status>HTTP/1.1 200 OK</d:status></d:propstat></d:response>"
               "<d:response><d:href>/remote.php/dav/calendars/" + user.toUtf8()
                + "/tasks/</d:href>"
               "<d:propstat><d:prop><d:resourcetype><d:collection/><c:calendar/>"
               "</d:resourcetype><d:displayname>Tasks</d:displayname>"
               "<c:supported-calendar-component-set><c:comp name=\"VTODO\"/>"
               "</c:supported-calendar-component-set></d:prop>"
               "<d:status>HTTP/1.1 200 OK</d:status></d:propstat></d:response>"
               "</d:multistatus>";
    }

    void handleAvailable(QTcpSocket *socket)
    {
        QByteArray &buffer = m_buffers[socket];
        buffer.append(socket->readAll());
        forever
        {
            const int end = buffer.indexOf("\r\n\r\n");
            if (end < 0)
                return;

            const QList<QByteArray> lines = buffer.left(end).split('\n');
            int length = 0;
            for (int i = 1; i < lines.size(); ++i)
            {
                const QByteArray line = lines.at(i).trimmed();
                const int colon = line.indexOf(':');
                if (colon > 0
                        && line.left(colon).trimmed().toLower() == "content-length")
                {
                    length = line.mid(colon + 1).trimmed().toInt();
                }
            }

            const int total = end + 4 + length;
            if (buffer.size() < total)
                return;

            const QByteArray requestLine = lines.value(0).trimmed();
            const QByteArray body = buffer.mid(end + 4, length);
            buffer.remove(0, total);
            answer(socket, requestLine, body);
        }
    }

    void answer(QTcpSocket *socket, const QByteArray &requestLine, const QByteArray &body)
    {
        const QList<QByteArray> parts = requestLine.split(' ');
        const QByteArray method = parts.value(0);
        QByteArray path = parts.value(1);
        const int query = path.indexOf('?');
        if (query >= 0)
            path = path.left(query);

        if (path == "/index.php/login/v2" && method == "POST")
        {
            QJsonObject poll;
            poll.insert(QStringLiteral("token"), QStringLiteral("test-token"));
            poll.insert(QStringLiteral("endpoint"),
                        baseUrl() + QStringLiteral("/index.php/login/v2/poll"));
            QJsonObject answer;
            answer.insert(QStringLiteral("poll"), poll);
            answer.insert(QStringLiteral("login"), baseUrl() + QStringLiteral("/login"));
            socket->write(replyBytes(200, json(answer)));
            return;
        }

        if (path == "/index.php/login/v2/poll" && method == "POST")
        {
            QJsonObject answer;
            answer.insert(QStringLiteral("server"), baseUrl());
            answer.insert(QStringLiteral("loginName"), m_loginName);
            answer.insert(QStringLiteral("appPassword"),
                          QStringLiteral("app-password-") + m_loginName);
            socket->write(replyBytes(200, json(answer)));
            return;
        }

        if (path == "/remote.php/dav/" && method == "PROPFIND")
        {
            socket->write(replyBytes(207, principalAnswer(m_loginName)));
            return;
        }

        if (path.startsWith("/remote.php/dav/principals/users/"))
        {
            socket->write(replyBytes(207, homeAnswer(m_loginName)));
            return;
        }

        if (path.startsWith("/remote.php/dav/calendars/") && method == "PROPFIND")
        {
            socket->write(replyBytes(207, calendarsAnswer(m_loginName)));
            return;
        }

        if (path.endsWith("/") && method == "REPORT")
        {
            ++tasksRead;
            socket->write(replyBytes(207, "<?xml version=\"1.0\"?>"
                                          "<d:multistatus xmlns:d=\"DAV:\""
                                          " xmlns:c=\"urn:ietf:params:xml:ns:caldav\"/>"));
            return;
        }

        if (method == "PUT")
        {
            writes.append(body);
            socket->write(replyBytes(201, QByteArray(), "ETag: \"v2\"\r\n"));
            return;
        }

        socket->write(replyBytes(200, QByteArray("{}")));
    }

    QTcpServer m_server;
    QHash<QTcpSocket *, QByteArray> m_buffers;
    QString m_loginName;
};

namespace {

const QString AliceServer = QStringLiteral("https://cloud.example.org");
const QString AliceCalendar = QStringLiteral("/remote.php/dav/calendars/alice/tasks/");
const QString AliceHref = AliceCalendar + QStringLiteral("secret.ics");
const QString Secret = QStringLiteral("Alice secret");

// A task whose start and due carry UTC stamps, as a client writing UTC leaves
// it: the moment is read in the device's zone for display, editing and filters.
LocalTask utcTask(const QString &href, const QString &calendarHref,
                  const QString &due, const QString &start = QString())
{
    LocalTask task;
    task.href = href;
    task.calendarHref = calendarHref;
    task.uid = QStringLiteral("plant");
    task.ics = QStringLiteral("BEGIN:VCALENDAR\r\n"
                              "VERSION:2.0\r\n"
                              "PRODID:-//Askare//Askare//EN\r\n"
                              "BEGIN:VTODO\r\n"
                              "UID:plant\r\n"
                              "SUMMARY:Water the plants\r\n"
                              "DTSTAMP:20261214T090000Z\r\n")
            + (start.isEmpty() ? QString()
                               : QStringLiteral("DTSTART:") + start + QStringLiteral("\r\n"))
            + QStringLiteral("DUE:") + due + QStringLiteral("\r\n"
                              "END:VTODO\r\n"
                              "END:VCALENDAR\r\n");
    task.summary = QStringLiteral("Water the plants");
    task.status = QStringLiteral("NEEDS-ACTION");
    task.due = due;
    task.dirty = true;
    return task;
}

// The row a run that the server refused leaves behind: written here, owed to
// the server, in a list of the account that wrote it.
LocalTask owedToAlice()
{
    LocalTask task;
    task.href = AliceHref;
    task.calendarHref = AliceCalendar;
    task.uid = QStringLiteral("secret");
    task.ics = QStringLiteral("BEGIN:VCALENDAR\r\n"
                              "VERSION:2.0\r\n"
                              "PRODID:-//Askare//Askare//EN\r\n"
                              "BEGIN:VTODO\r\n"
                              "UID:secret\r\n"
                              "SUMMARY:") + Secret + QStringLiteral("\r\n"
                              "DTSTAMP:20261214T090000Z\r\n"
                              "END:VTODO\r\n"
                              "END:VCALENDAR\r\n");
    task.summary = Secret;
    task.status = QStringLiteral("NEEDS-ACTION");
    task.dirty = true;
    return task;
}

QString dataDirectory()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
}

void removeStoredData()
{
    QDir(dataDirectory()).removeRecursively();
    QDir(QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation))
            .removeRecursively();
}

}

class TestSessionAccounts : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QNetworkProxyFactory::setUseSystemConfiguration(false);
        // Pin the zone the UTC stamps below are read in, so the local moments
        // they name do not depend on the host's.
        qputenv("TZ", "Europe/Berlin");
        tzset();
    }

    void aTaskOwedToAnotherAccountIsNotOfferedToThisOne();
    void theAccountSigningBackInStillSendsWhatItOwed();
    void theEditorSeesLocalTimesForAUtcTask();
    void theListShowsAndFiltersByTheLocalDay();
    void theNewTaskSettingsHoldOnlyWhatTheyOffer();
    void anotherAccountLetsGoOfTheNewTaskList();
    void aListGoneFromTheServerIsLetGoOfForNewTasks();
};

// The app password goes - a device lock reset, a restore from a backup, a
// secret store that has lost the entry - and the sign-in that follows names
// another account. What the first account had not sent is not the second's to
// carry: it is neither shown nor offered to the server that answers now.
void TestSessionAccounts::aTaskOwedToAnotherAccountIsNotOfferedToThisOne()
{
    removeStoredData();

    FakeServer bobServer;
    QVERIFY(bobServer.start());

    Store store;
    Config config;
    CalendarModel calendars(&store);
    TaskModel tasks(&store);
    SmartListModel smartLists(&config, &tasks, &store);
    config.setSyncOnStart(false);
    config.setServerUrl(AliceServer);
    config.setUsername(QStringLiteral("alice"));
    config.setPassword(QStringLiteral("alice-password"));
    Session session(&config, &store, &calendars, &tasks, &smartLists);
    QVERIFY(store.isOpen());
    QVERIFY(store.upsertLocal(owedToAlice()));
    QCOMPARE(session.owedCount(), 1);

    // Nothing pulls on its own here, so the row is still owed when the password
    // is let go of, as a refusal on the wire would have left it.
    config.setPassword(QString());
    QVERIFY(!session.isConfigured());

    bobServer.setLoginName(QStringLiteral("bob"));
    session.startLogin(bobServer.baseUrl());
    QTRY_COMPARE_WITH_TIMEOUT(config.username(), QStringLiteral("bob"), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(bobServer.tasksRead > 0, 20000);
    QTRY_VERIFY_WITH_TIMEOUT(!session.isBusy(), 20000);
    QTest::qWait(300);

    // Bob's server was never told about Alice's task, and the copy here is his
    // own: nothing of hers is left to be shown or sent under his account.
    QVERIFY(bobServer.writes.isEmpty());
    QVERIFY(store.task(AliceHref).href.isEmpty());
    QCOMPARE(session.owedCount(), 0);
}

// The account that signs in again is the one that owed the task, so nothing of
// it is a stranger's: the same server and the same user name the row was
// written under keep what is waiting, and the run that follows sends it.
void TestSessionAccounts::theAccountSigningBackInStillSendsWhatItOwed()
{
    removeStoredData();

    FakeServer server;
    QVERIFY(server.start());

    Store store;
    Config config;
    CalendarModel calendars(&store);
    TaskModel tasks(&store);
    SmartListModel smartLists(&config, &tasks, &store);
    config.setSyncOnStart(false);
    config.setServerUrl(server.baseUrl());
    config.setUsername(QStringLiteral("alice"));
    config.setPassword(QStringLiteral("alice-password"));
    Session session(&config, &store, &calendars, &tasks, &smartLists);
    QVERIFY(store.upsertLocal(owedToAlice()));
    QCOMPARE(session.owedCount(), 1);

    // The password was lost and asked for again, and the account is the same
    // one: what was owed is still owed, and goes out.
    config.setPassword(QString());
    server.setLoginName(QStringLiteral("alice"));
    session.startLogin(server.baseUrl());
    QTRY_COMPARE_WITH_TIMEOUT(config.username(), QStringLiteral("alice"), 20000);
    QTRY_COMPARE_WITH_TIMEOUT(server.writes.size(), 1, 20000);
    QVERIFY(server.writes.first().contains(Secret.toUtf8()));
    QTRY_COMPARE_WITH_TIMEOUT(session.owedCount(), 0, 20000);
}

// The fields the editor opens on show a UTC task in local time: 09:00Z is
// 10:00 in Berlin, for both the start and the due moment.
void TestSessionAccounts::theEditorSeesLocalTimesForAUtcTask()
{
    removeStoredData();

    Store store;
    Config config;
    CalendarModel calendars(&store);
    TaskModel tasks(&store);
    SmartListModel smartLists(&config, &tasks, &store);
    config.setSyncOnStart(false);
    config.setServerUrl(AliceServer);
    config.setUsername(QStringLiteral("alice"));
    config.setPassword(QStringLiteral("alice-password"));
    Session session(&config, &store, &calendars, &tasks, &smartLists);
    QVERIFY(store.isOpen());
    QVERIFY(store.upsertLocal(utcTask(AliceHref, AliceCalendar,
                                      QStringLiteral("20261221T090000Z"),
                                      QStringLiteral("20261221T090000Z"))));

    const QVariantMap fields = session.taskFields(AliceHref);
    QCOMPARE(fields.value(QStringLiteral("startDate")).toString(), QStringLiteral("2026-12-21"));
    QCOMPARE(fields.value(QStringLiteral("startTime")).toString(), QStringLiteral("10:00"));
    QCOMPARE(fields.value(QStringLiteral("dueDate")).toString(), QStringLiteral("2026-12-21"));
    QCOMPARE(fields.value(QStringLiteral("dueTime")).toString(), QStringLiteral("10:00"));
}

// The list shows the local moment too, and its due-date filter matches the day
// the task falls on locally rather than the UTC day.
void TestSessionAccounts::theListShowsAndFiltersByTheLocalDay()
{
    removeStoredData();

    Store store;
    Config config;
    CalendarModel calendars(&store);
    TaskModel tasks(&store);
    SmartListModel smartLists(&config, &tasks, &store);
    config.setSyncOnStart(false);
    config.setServerUrl(AliceServer);
    config.setUsername(QStringLiteral("alice"));
    config.setPassword(QStringLiteral("alice-password"));
    Session session(&config, &store, &calendars, &tasks, &smartLists);
    QVERIFY(store.isOpen());

    // 23:30 UTC on the 21st is already the 22nd in Berlin.
    QVERIFY(store.upsertLocal(utcTask(AliceHref, AliceCalendar,
                                      QStringLiteral("20261221T233000Z"))));

    tasks.showAll();
    QCOMPARE(tasks.rowCount(), 1);
    const QModelIndex row = tasks.index(0, 0);
    QCOMPARE(tasks.data(row, TaskModel::DueDateRole).toString(), QStringLiteral("2026-12-22"));
    QCOMPARE(tasks.data(row, TaskModel::DueTimeRole).toString(), QStringLiteral("00:30"));

    QVariantMap utcDay;
    utcDay.insert(QStringLiteral("dueDate"), QStringLiteral("2026-12-21"));
    QCOMPARE(tasks.countMatching(utcDay), 0);
    QVariantMap localDay;
    localDay.insert(QStringLiteral("dueDate"), QStringLiteral("2026-12-22"));
    QCOMPARE(tasks.countMatching(localDay), 1);
}

// The settings of a new task start out as the editor always opened, refuse what
// the page does not offer, and are read back by the next run as they were left.
void TestSessionAccounts::theNewTaskSettingsHoldOnlyWhatTheyOffer()
{
    removeStoredData();
    {
        Config config;
        QCOMPARE(config.newTaskList(), QString());
        QCOMPARE(config.newTaskDue(), QString());
        QCOMPARE(config.newTaskTime(), QStringLiteral("09:00"));
        QCOMPARE(config.newTaskReminder(), -1);

        config.setNewTaskList(AliceCalendar);
        config.setNewTaskDue(QStringLiteral("tomorrow"));
        config.setNewTaskTime(QStringLiteral("17:30"));
        config.setNewTaskReminder(0);
    }

    Config config;
    QCOMPARE(config.newTaskList(), AliceCalendar);
    QCOMPARE(config.newTaskDue(), QStringLiteral("tomorrow"));
    QCOMPARE(config.newTaskTime(), QStringLiteral("17:30"));
    QCOMPARE(config.newTaskReminder(), 0);

    config.setNewTaskDue(QStringLiteral("someday"));
    config.setNewTaskTime(QStringLiteral("25:00"));
    config.setNewTaskReminder(7);
    QCOMPARE(config.newTaskDue(), QString());
    QCOMPARE(config.newTaskTime(), QStringLiteral("09:00"));
    QCOMPARE(config.newTaskReminder(), -1);
}

// A list of the account that has left is no list of the one signing in, while
// the day, the time and the reminder belong to the device and stay.
void TestSessionAccounts::anotherAccountLetsGoOfTheNewTaskList()
{
    removeStoredData();

    Store store;
    Config config;
    CalendarModel calendars(&store);
    TaskModel tasks(&store);
    SmartListModel smartLists(&config, &tasks, &store);
    config.setSyncOnStart(false);
    config.setServerUrl(AliceServer);
    config.setUsername(QStringLiteral("alice"));
    config.setPassword(QStringLiteral("alice-password"));
    Session session(&config, &store, &calendars, &tasks, &smartLists);
    session.setNewTaskList(AliceCalendar);
    session.setNewTaskDue(QStringLiteral("tomorrow"));
    session.setNewTaskTime(QStringLiteral("17:30"));
    session.setNewTaskReminder(15);

    // The same account again keeps its list.
    config.setPassword(QString());
    config.setPassword(QStringLiteral("alice-password"));
    QCOMPARE(session.newTaskList(), AliceCalendar);

    // Nothing is pulled here, so it is the change of account alone that lets go.
    QSignalSpy changed(&session, &Session::newTaskListChanged);
    config.setPassword(QString());
    config.setUsername(QStringLiteral("bob"));
    config.setPassword(QStringLiteral("bob-password"));
    QCOMPARE(session.newTaskList(), QString());
    QCOMPARE(changed.count(), 1);
    QCOMPARE(session.newTaskDue(), QStringLiteral("tomorrow"));
    QCOMPARE(session.newTaskTime(), QStringLiteral("17:30"));
    QCOMPARE(session.newTaskReminder(), 15);
}

// A pull that still finds the list leaves the choice of it alone, and the
// editor is handed it; one that no longer does lets go of it.
void TestSessionAccounts::aListGoneFromTheServerIsLetGoOfForNewTasks()
{
    removeStoredData();

    FakeServer server;
    QVERIFY(server.start());
    server.setLoginName(QStringLiteral("alice"));

    Store store;
    Config config;
    CalendarModel calendars(&store);
    TaskModel tasks(&store);
    SmartListModel smartLists(&config, &tasks, &store);
    config.setSyncOnStart(false);
    config.setServerUrl(server.baseUrl());
    config.setUsername(QStringLiteral("alice"));
    config.setPassword(QStringLiteral("alice-password"));
    Session session(&config, &store, &calendars, &tasks, &smartLists);
    session.setNewTaskDue(QStringLiteral("tomorrow"));

    session.setNewTaskList(AliceCalendar);
    session.sync();
    QTRY_VERIFY_WITH_TIMEOUT(!session.isBusy(), 20000);
    QCOMPARE(server.tasksRead, 1);
    QCOMPARE(session.newTaskList(), AliceCalendar);
    const QVariantMap fields = session.newTaskFields(QString());
    QCOMPARE(fields.value(QStringLiteral("calendarHref")).toString(), AliceCalendar);
    QCOMPARE(fields.value(QStringLiteral("dueTime")).toString(), QStringLiteral("09:00"));

    session.setNewTaskList(QStringLiteral("/remote.php/dav/calendars/alice/gone/"));
    session.sync();
    QTRY_VERIFY_WITH_TIMEOUT(!session.isBusy(), 20000);
    QCOMPARE(server.tasksRead, 2);
    QCOMPARE(session.newTaskList(), QString());
    QCOMPARE(session.newTaskDue(), QStringLiteral("tomorrow"));
}

int main(int argc, char *argv[])
{
    // The store keeps its database, and the config its settings, under the
    // application's own directories, so this run is given some of its own.
    QTemporaryDir home;
    qputenv("XDG_DATA_HOME", QFile::encodeName(home.path()));
    qputenv("XDG_CONFIG_HOME", QFile::encodeName(home.path()));

    QCoreApplication app(argc, argv);
    app.setOrganizationName(QStringLiteral("org.frapps"));
    app.setApplicationName(QStringLiteral("askare-session-tests"));

    TestSessionAccounts test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_sessionaccounts.moc"
