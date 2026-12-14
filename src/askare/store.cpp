#include "store.h"

#include <QCryptographicHash>
#include <QDebug>
#include <QDir>
#include <QMap>
#include <QSet>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QStringList>
#include <QUrl>
#include <QVariant>

#include "ics.h"
#include "url.h"

namespace {

QString databasePath()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir);
    return dir + QStringLiteral("/askare.db");
}

QString displayNameFromHref(const QString &href)
{
    const QStringList parts = href.split(QLatin1Char('/'), QString::SkipEmptyParts);
    if (parts.isEmpty())
        return QObject::tr("Tasks");
    return QUrl::fromPercentEncoding(parts.last().toUtf8());
}

QVector<CalendarInfo> calendarsFromTasks(const QSqlDatabase &db)
{
    QVector<CalendarInfo> out;
    QSqlQuery query(db);
    query.exec(QStringLiteral("SELECT DISTINCT calendar_href FROM tasks"
                              " WHERE calendar_href != ''"
                              " ORDER BY calendar_href"));
    while (query.next()) {
        CalendarInfo info;
        info.href = query.value(0).toString();
        info.displayName = displayNameFromHref(info.href);
        out.append(info);
    }
    return out;
}

// Single source for the task columns, in the order read back by
// Store::readTask(), and for the ones the upgrade checks arrived: a column the
// select names but the database does not have would make every read fail with
// nothing said, so the two lists are one.
QStringList taskColumnNames()
{
    return QStringList()
            << QStringLiteral("href") << QStringLiteral("calendar_href")
            << QStringLiteral("uid") << QStringLiteral("etag")
            << QStringLiteral("ics") << QStringLiteral("summary")
            << QStringLiteral("description") << QStringLiteral("status")
            << QStringLiteral("completed") << QStringLiteral("due")
            << QStringLiteral("priority") << QStringLiteral("reminder")
            << QStringLiteral("reminded_for") << QStringLiteral("parent_uid")
            << QStringLiteral("dirty") << QStringLiteral("deleted")
            << QStringLiteral("location") << QStringLiteral("url")
            << QStringLiteral("tags") << QStringLiteral("offered");
}

QString taskColumns()
{
    return QStringLiteral("SELECT ")
            + taskColumnNames().join(QStringLiteral(", "))
            + QStringLiteral(" FROM tasks");
}

// The same for the lists, which the upgrade widens one column at a time too.
QStringList calendarColumnNames()
{
    return QStringList()
            << QStringLiteral("href") << QStringLiteral("display_name")
            << QStringLiteral("color") << QStringLiteral("ctag")
            << QStringLiteral("sync_token");
}

// The columns a table actually has, as the database itself reports them.
QSet<QString> columnsOf(const QSqlDatabase &db, const QString &table)
{
    QSet<QString> out;
    QSqlQuery query(db);
    if (!query.exec(QStringLiteral("PRAGMA table_info(%1)").arg(table)))
        return out;

    while (query.next())
        out.insert(query.value(1).toString());

    return out;
}

// Whether every column the reads and writes rely on is there. The ALTERs of the
// upgrade fail harmlessly when a column already exists, so they cannot say
// whether one arrived: a device that refused them would otherwise leave a
// schema every query fails against, and nothing anywhere would say why.
bool hasColumns(const QSqlDatabase &db, const QString &table,
                const QStringList &wanted)
{
    const QSet<QString> present = columnsOf(db, table);
    for (const QString &column : wanted) {
        if (!present.contains(column))
            return false;
    }

    return true;
}

// Open tasks come first, then completed ones, then cancelled: the task list
// groups by that rank, and a list view only draws a group header where the
// value differs from the row above, so an order that interleaves the three
// would scatter the headers. The comparison is case-insensitive to match
// Ics::isCompleted() and Ics::isCancelled(). Within a group a missing due date
// sorts last, so dated tasks lead and undated ones trail.
// A task sits at the top when it names no parent, or names one that is not
// here, so an orphan surfaces instead of vanishing with its missing parent.
QString topLevelClause()
{
    return QStringLiteral(" AND (parent_uid IS NULL OR parent_uid = ''"
                          " OR parent_uid NOT IN"
                          " (SELECT uid FROM tasks WHERE deleted = 0))");
}

QString taskOrder()
{
    return QStringLiteral(" ORDER BY CASE WHEN upper(status) = 'CANCELLED' THEN 2"
                          " WHEN upper(status) = 'COMPLETED' THEN 1 ELSE 0 END,"
                          " due IS NULL OR due = '', due, summary COLLATE NOCASE");
}

void bindTask(QSqlQuery *query, const LocalTask &task)
{
    query->bindValue(QStringLiteral(":href"), task.href);
    query->bindValue(QStringLiteral(":calendar"), task.calendarHref);
    query->bindValue(QStringLiteral(":uid"), task.uid);
    query->bindValue(QStringLiteral(":etag"), task.etag);
    query->bindValue(QStringLiteral(":ics"), task.ics);
    query->bindValue(QStringLiteral(":summary"), task.summary);
    query->bindValue(QStringLiteral(":description"), task.description);
    query->bindValue(QStringLiteral(":location"), task.location);
    query->bindValue(QStringLiteral(":url"), task.url);
    // Stored the way the server writes them, so a comma inside a tag survives.
    query->bindValue(QStringLiteral(":tags"), Ics::joinCategories(task.tags));
    query->bindValue(QStringLiteral(":status"), task.status);
    query->bindValue(QStringLiteral(":completed"), task.completed);
    query->bindValue(QStringLiteral(":due"), task.due);
    query->bindValue(QStringLiteral(":priority"), task.priority);
    query->bindValue(QStringLiteral(":reminder"), task.reminder);
    query->bindValue(QStringLiteral(":reminded"), task.remindedFor);
    query->bindValue(QStringLiteral(":parent"), task.parentUid);
    query->bindValue(QStringLiteral(":dirty"), task.dirty ? 1 : 0);
    query->bindValue(QStringLiteral(":deleted"), task.deleted ? 1 : 0);
    query->bindValue(QStringLiteral(":offered"), task.offered ? 1 : 0);
}

}

Store::Store(QObject *parent)
    : QObject(parent)
{
}

// The connection goes with the store: a database closed and opened again, or a
// second store in one process, must not find a name already in use.
Store::~Store()
{
    if (!m_db.isValid())
        return;

    m_db.close();
    const QString name = m_db.connectionName();
    m_db = QSqlDatabase();
    QSqlDatabase::removeDatabase(name);
}

bool Store::isOpen() const
{
    return m_db.isValid() && m_db.isOpen();
}

bool Store::open()
{
    if (isOpen())
        return true;

    // The connection is made once: a second open after a failed one, once the
    // device has room again, asks the same one rather than replacing it.
    if (!m_db.isValid()) {
        m_db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"),
                                         QStringLiteral("askare"));
        m_db.setDatabaseName(databasePath());
    }

    if (!m_db.open()) {
        qWarning() << "askare: cannot open" << m_db.databaseName() << m_db.lastError().text();
        return false;
    }

    // A file that cannot be brought to the schema this version reads is refused
    // as a whole: leaving it open with a column missing would have every query
    // fail on its own, and the app say nothing about why it is empty.
    if (!migrate()) {
        m_db.close();
        return false;
    }

    // The file says whose rows these are. One written before accounts were
    // told apart says nothing, and is claimed by the account that opens it.
    m_accountKey = accountKeyFromFile();
    return true;
}

// The server and the user together name the account: another server is another
// set of lists, and so is another user on the same one. Scheme and host are
// case-insensitive, so they are folded before the key is made; everything else
// is taken as it stands. No server or no user is no account, and names nothing.
QString Store::accountKey(const QString &server, const QString &user)
{
    const QString normalized = Url::normalizeServer(server);
    if (normalized.isEmpty() || user.isEmpty())
        return QString();

    QUrl url(normalized);
    QString canonical = normalized;
    if (url.isValid() && !url.host().isEmpty()) {
        url.setScheme(url.scheme().toLower());
        url.setHost(url.host().toLower());
        canonical = QString::fromUtf8(url.toEncoded());
    }

    const QByteArray material = canonical.toUtf8() + '\n' + user.toUtf8();
    return QString::fromLatin1(QCryptographicHash::hash(material,
                                                        QCryptographicHash::Sha256)
                                       .toHex());
}

bool Store::bindAccount(const QString &server, const QString &user)
{
    // Nothing is read from a file that is not open, so nothing is settled
    // here: the bind that matters is the one after open().
    if (!isOpen())
        return false;

    const QString key = accountKey(server, user);
    // No account at all - nobody signed in - claims nothing and drops nothing:
    // the rows here stay the ones of the account that wrote them.
    if (key.isEmpty() || key == m_accountKey)
        return false;

    return settleAccount(key);
}

QString Store::accountKeyFromFile() const
{
    QSqlQuery query(m_db);
    if (!query.exec(QStringLiteral("SELECT value FROM meta WHERE name = 'account'")))
        return QString();
    return query.next() ? query.value(0).toString() : QString();
}

bool Store::writeAccountKey(const QString &key)
{
    QSqlQuery query(m_db);
    query.prepare(QStringLiteral("INSERT OR REPLACE INTO meta (name, value)"
                                 " VALUES ('account', :key)"));
    query.bindValue(QStringLiteral(":key"), key);
    return query.exec();
}

// A file that carries no mark was written before accounts were told apart, and
// its rows are the ones of the account that opens it: it is marked, and nothing
// of it is let go of. Any other mark means the rows of the account before,
// which are dropped in the same write that marks the file as this one's - a
// device that took the mark but not the clearing would hand them to the account
// here.
bool Store::settleAccount(const QString &key)
{
    if (m_accountKey.isEmpty()) {
        if (writeAccountKey(key))
            m_accountKey = key;
        return false;
    }

    const bool taken = inTransaction([&]() {
        return dropRows() && writeAccountKey(key);
    });
    if (!taken)
        return false;

    m_accountKey = key;
    return true;
}

bool Store::clear()
{
    if (!isOpen())
        return false;

    return inTransaction([this]() { return dropRows(); });
}

bool Store::dropRows()
{
    QSqlQuery query(m_db);
    return query.exec(QStringLiteral("DELETE FROM tasks"))
            && query.exec(QStringLiteral("DELETE FROM calendars"));
}

// One group of writes at a time, so a device that refuses part of it leaves
// none of it: a file gone bad between two statements would otherwise settle an
// edit nobody has seen, or lose a note between the row written and the one
// dropped. The commit is part of it - a device with no room left can refuse
// there as well, and the rollback is what keeps the cache whole.
bool Store::inTransaction(const std::function<bool()> &writes)
{
    if (!isOpen() || !m_db.transaction())
        return false;

    if (!writes()) {
        m_db.rollback();
        return false;
    }

    if (!m_db.commit()) {
        m_db.rollback();
        return false;
    }

    return true;
}

bool Store::migrate()
{
    QSqlQuery query(m_db);
    const bool calendars = query.exec(
        QStringLiteral("CREATE TABLE IF NOT EXISTS calendars ("
                       "href TEXT PRIMARY KEY,"
                       "display_name TEXT,"
                       "ctag TEXT,"
                       "sync_token TEXT)"));
    const bool tasks = query.exec(
        QStringLiteral("CREATE TABLE IF NOT EXISTS tasks ("
                       "href TEXT PRIMARY KEY,"
                       "calendar_href TEXT,"
                       "uid TEXT,"
                       "etag TEXT,"
                       "ics TEXT,"
                       "summary TEXT,"
                       "description TEXT,"
                       "status TEXT,"
                       "completed TEXT,"
                       "due TEXT,"
                       "priority INTEGER,"
                       "reminder INTEGER DEFAULT -1,"
                       "reminded_for TEXT,"
                       "parent_uid TEXT,"
                       "dirty INTEGER DEFAULT 0,"
                       "deleted INTEGER DEFAULT 0)"));
    // Older databases predate these columns; adding one fails harmlessly when present.
    query.exec(QStringLiteral("ALTER TABLE calendars ADD COLUMN color TEXT"));
    query.exec(QStringLiteral("ALTER TABLE tasks ADD COLUMN reminder INTEGER DEFAULT -1"));
    query.exec(QStringLiteral("ALTER TABLE tasks ADD COLUMN reminded_for TEXT"));
    query.exec(QStringLiteral("ALTER TABLE tasks ADD COLUMN parent_uid TEXT"));
    query.exec(QStringLiteral("ALTER TABLE tasks ADD COLUMN location TEXT"));
    query.exec(QStringLiteral("ALTER TABLE tasks ADD COLUMN url TEXT"));
    query.exec(QStringLiteral("ALTER TABLE tasks ADD COLUMN tags TEXT"));
    query.exec(QStringLiteral("ALTER TABLE tasks ADD COLUMN offered INTEGER DEFAULT 0"));
    // What the rows belong to, marked once: the account that wrote them. A file
    // without the mark was written before accounts were told apart.
    const bool meta = query.exec(
        QStringLiteral("CREATE TABLE IF NOT EXISTS meta ("
                       "name TEXT PRIMARY KEY,"
                       "value TEXT)"));
    if (!calendars || !tasks || !meta)
        return false;

    // The ALTERs above fail harmlessly when a column is already there, so they
    // cannot say whether one arrived. A file that still lacks one - written by
    // hand, or a device that refused the upgrade - is refused whole rather than
    // opened with a column missing, where every query would fail on its own.
    const bool widened = hasColumns(m_db, QStringLiteral("tasks"), taskColumnNames())
            && hasColumns(m_db, QStringLiteral("calendars"), calendarColumnNames());
    if (!widened)
        qWarning() << "askare: the tables do not hold the columns this version reads"
                   << m_db.databaseName();

    return widened;
}

bool Store::replaceCalendars(const QVector<CalendarInfo> &calendars)
{
    if (!isOpen())
        return false;

    return inTransaction([this, &calendars]() {
        QSqlQuery drop(m_db);
        if (!drop.exec(QStringLiteral("DELETE FROM calendars")))
            return false;

        QSqlQuery query(m_db);
        query.prepare(QStringLiteral("INSERT INTO calendars"
                                     "(href, display_name, color, ctag, sync_token)"
                                     " VALUES (:href, :name, :color, :ctag, :token)"));
        for (const CalendarInfo &info : calendars) {
            query.bindValue(QStringLiteral(":href"), Url::pathWithSlash(info.href));
            query.bindValue(QStringLiteral(":name"),
                            info.displayName.isEmpty() ? tr("Tasks") : info.displayName);
            query.bindValue(QStringLiteral(":color"), info.color);
            query.bindValue(QStringLiteral(":ctag"), info.ctag);
            query.bindValue(QStringLiteral(":token"), info.syncToken);
            if (!query.exec())
                return false;
        }
        return true;
    });
}

QVector<CalendarInfo> Store::calendars() const
{
    QVector<CalendarInfo> out;
    if (!isOpen())
        return out;

    QSqlQuery query(m_db);
    query.exec(QStringLiteral("SELECT ")
               + calendarColumnNames().join(QStringLiteral(", "))
               + QStringLiteral(" FROM calendars ORDER BY display_name COLLATE NOCASE"));
    while (query.next()) {
        CalendarInfo info;
        info.href = query.value(0).toString();
        info.displayName = query.value(1).toString();
        info.color = query.value(2).toString();
        info.ctag = query.value(3).toString();
        info.syncToken = query.value(4).toString();
        info.allowsTodos = true;
        out.append(info);
    }
    if (out.isEmpty())
        return calendarsFromTasks(m_db);
    return out;
}

LocalTask Store::readTask(const QSqlQuery &query) const
{
    LocalTask task;
    task.href = query.value(0).toString();
    task.calendarHref = query.value(1).toString();
    task.uid = query.value(2).toString();
    task.etag = query.value(3).toString();
    task.ics = query.value(4).toString();
    task.summary = query.value(5).toString();
    task.description = query.value(6).toString();
    task.status = query.value(7).toString();
    task.completed = query.value(8).toString();
    task.due = query.value(9).toString();
    task.priority = query.value(10).toInt();
    task.reminder = query.value(11).isNull() ? -1 : query.value(11).toInt();
    task.remindedFor = query.value(12).toString();
    task.parentUid = query.value(13).toString();
    task.dirty = query.value(14).toInt() != 0;
    task.deleted = query.value(15).toInt() != 0;
    task.location = query.value(16).toString();
    task.url = query.value(17).toString();
    task.tags = Ics::splitCategories(query.value(18).toString());
    task.offered = query.value(19).toInt() != 0;
    return task;
}

QVector<LocalTask> Store::selectTasks(const QString &extra, const QString &calendarHref) const
{
    QVector<LocalTask> out;
    if (!isOpen())
        return out;

    QSqlQuery query(m_db);
    const QString head = taskColumns() + QStringLiteral(" WHERE deleted = 0") + extra;
    if (calendarHref.isEmpty()) {
        query.exec(head + taskOrder());
    } else {
        query.prepare(head + QStringLiteral(" AND calendar_href = :calendar") + taskOrder());
        query.bindValue(QStringLiteral(":calendar"), calendarHref);
        query.exec();
    }
    while (query.next())
        out.append(readTask(query));
    return out;
}

QVector<LocalTask> Store::tasks(const QString &calendarHref) const
{
    return selectTasks(QString(), calendarHref);
}

QVector<LocalTask> Store::topLevelTasks(const QString &calendarHref) const
{
    return selectTasks(topLevelClause(), calendarHref);
}

QVector<LocalTask> Store::children(const QString &parentUid) const
{
    if (parentUid.isEmpty())
        return QVector<LocalTask>();

    QVector<LocalTask> out;
    if (!isOpen())
        return out;

    QSqlQuery query(m_db);
    query.prepare(taskColumns() + QStringLiteral(" WHERE deleted = 0"
                                                 " AND parent_uid = :parent")
                  + taskOrder());
    query.bindValue(QStringLiteral(":parent"), parentUid);
    query.exec();
    while (query.next())
        out.append(readTask(query));
    return out;
}

QVector<LocalTask> Store::descendants(const QString &href) const
{
    QVector<LocalTask> out;
    const LocalTask root = task(href);
    if (root.uid.isEmpty())
        return out;

    QStringList seen;
    QStringList pending;
    seen.append(root.uid);
    pending.append(root.uid);
    while (!pending.isEmpty()) {
        const QVector<LocalTask> next = children(pending.takeFirst());
        for (const LocalTask &child : next) {
            // A malformed cycle must not spin here.
            if (child.uid.isEmpty() || seen.contains(child.uid))
                continue;
            seen.append(child.uid);
            pending.append(child.uid);
            out.append(child);
        }
    }
    return out;
}

int Store::dirtyCount() const
{
    if (!isOpen())
        return 0;

    QSqlQuery query(m_db);
    if (!query.exec(QStringLiteral("SELECT COUNT(*) FROM tasks WHERE dirty = 1"))
            || !query.next()) {
        return 0;
    }

    return query.value(0).toInt();
}

QVector<LocalTask> Store::dirtyTasks() const
{
    QVector<LocalTask> out;
    if (!isOpen())
        return out;

    QSqlQuery query(m_db);
    // Writes before deletes: a task carried to another list is both at once,
    // and taking it away first would leave it on no server until the write
    // that puts it in its new list goes through.
    query.exec(taskColumns() + QStringLiteral(" WHERE dirty = 1 ORDER BY deleted"));
    while (query.next())
        out.append(readTask(query));
    return out;
}

LocalTask Store::task(const QString &href) const
{
    if (!isOpen())
        return LocalTask();

    QSqlQuery query(m_db);
    query.prepare(taskColumns() + QStringLiteral(" WHERE href = :href"));
    query.bindValue(QStringLiteral(":href"), href);
    if (!query.exec() || !query.next())
        return LocalTask();

    return readTask(query);
}

// A task carried to another list keeps its uid, so the row it was carried to
// is the task the href no longer names. A row the server has is preferred to
// one still owed here, and the address breaks the tie, so the answer does not
// depend on the order the rows were written in.
LocalTask Store::taskOfUid(const QString &uid) const
{
    if (!isOpen() || uid.isEmpty())
        return LocalTask();

    QSqlQuery query(m_db);
    query.prepare(taskColumns() + QStringLiteral(" WHERE uid = :uid AND deleted = 0"
                                                 " ORDER BY dirty, href LIMIT 1"));
    query.bindValue(QStringLiteral(":uid"), uid);
    if (!query.exec() || !query.next())
        return LocalTask();

    return readTask(query);
}

LocalTask Store::taskForEdit(const QString &href, const QString &uid) const
{
    const LocalTask atHref = task(href);
    if (!atHref.href.isEmpty() || uid.isEmpty())
        return atHref;
    return taskOfUid(uid);
}

int Store::openCount() const
{
    if (!isOpen())
        return 0;

    QSqlQuery query(m_db);
    query.exec(QStringLiteral("SELECT COUNT(*) FROM tasks WHERE deleted = 0"
                              " AND upper(status) != 'COMPLETED'"
                              " AND upper(status) != 'CANCELLED'"));
    return query.next() ? query.value(0).toInt() : 0;
}

int Store::completedCount() const
{
    if (!isOpen())
        return 0;

    QSqlQuery query(m_db);
    query.exec(QStringLiteral("SELECT COUNT(*) FROM tasks WHERE deleted = 0"
                              " AND (upper(status) = 'COMPLETED'"
                              " OR upper(status) = 'CANCELLED')"));
    return query.next() ? query.value(0).toInt() : 0;
}

// Every tag in use, with the number of open tasks carrying it. Spellings that
// differ only by case name one tag, and the first one seen gives it its name.
QVector<TagInfo> Store::tagInfos() const
{
    QMap<QString, TagInfo> seen;
    if (!isOpen())
        return QVector<TagInfo>();

    const QVector<LocalTask> items = tasks();
    for (const LocalTask &task : items) {
        const bool open = !Ics::isCompleted(task.status) && !Ics::isCancelled(task.status);
        for (const QString &tag : task.tags) {
            TagInfo &info = seen[tag.toCaseFolded()];
            if (info.name.isEmpty())
                info.name = tag;
            if (open)
                ++info.openCount;
        }
    }
    return QVector<TagInfo>::fromList(seen.values());
}

int Store::currentCount() const
{
    if (!isOpen())
        return 0;

    int count = 0;
    const QDate today = QDate::currentDate();
    const QVector<LocalTask> items = tasks();
    for (const LocalTask &task : items) {
        if (Ics::isCurrent(task, today))
            ++count;
    }
    return count;
}

int Store::todayCount() const
{
    if (!isOpen())
        return 0;

    int count = 0;
    const QDate today = QDate::currentDate();
    const QVector<LocalTask> items = tasks();
    for (const LocalTask &task : items) {
        if (Ics::isToday(task, today))
            ++count;
    }
    return count;
}

int Store::importantCount() const
{
    if (!isOpen())
        return 0;

    int count = 0;
    const QVector<LocalTask> items = tasks();
    for (const LocalTask &task : items) {
        if (Ics::isImportant(task.status, task.priority))
            ++count;
    }
    return count;
}

LocalTask Store::nextOpen() const
{
    if (!isOpen())
        return LocalTask();

    QSqlQuery query(m_db);
    query.exec(taskColumns() + QStringLiteral(" WHERE deleted = 0"
                                              " AND upper(status) != 'COMPLETED'"
                                              " AND upper(status) != 'CANCELLED'"
                                              " AND due != ''"
                                              " ORDER BY due LIMIT 1"));
    return query.next() ? readTask(query) : LocalTask();
}

// The task was changed here and on the server at once: the edit is still owed,
// and the version it was made against is not the one the server holds any more.
// An equal version is the ordinary case of a local edit the server has not seen.
bool Store::clashesWith(const RemoteTask &remote) const
{
    const LocalTask existing = task(remote.href);
    return existing.dirty && existing.etag != remote.etag;
}

bool Store::upsertRemoteTask(const QString &calendarHref, const RemoteTask &remote)
{
    const LocalTask existing = task(remote.href);
    if (existing.dirty)
        return true;

    const TodoFields fields = Ics::parse(remote.ics);
    LocalTask next;
    next.href = remote.href;
    next.calendarHref = calendarHref;
    next.uid = fields.uid;
    next.etag = remote.etag;
    next.ics = remote.ics;
    next.summary = fields.summary;
    next.description = fields.description;
    next.location = fields.location;
    next.url = fields.url;
    next.tags = fields.tags;
    next.status = fields.status;
    next.completed = fields.completed;
    next.due = fields.due;
    next.priority = fields.priority;
    next.reminder = fields.reminder;
    next.parentUid = fields.parentUid;
    // Keep the notified stamp so a sync does not replay a reminder.
    next.remindedFor = existing.remindedFor;
    next.dirty = false;
    next.deleted = false;
    return upsertLocal(next);
}

// The rows the listing no longer carries, dropped from the cache. One still
// owed here is not among them: the server has not been told about it, so its
// absence says nothing. `gone` collects what went, with the uid it names, so
// that a pull can tell a task carried to another list from one deleted here.
bool Store::dropMissing(const QString &calendarHref, const QStringList &keep,
                        QVector<LocalTask> *gone)
{
    if (!isOpen())
        return false;

    QSqlQuery query(m_db);
    query.prepare(taskColumns() + QStringLiteral(" WHERE calendar_href = :calendar"
                                                 " AND deleted = 0"));
    query.bindValue(QStringLiteral(":calendar"), calendarHref);
    if (!query.exec())
        return false;

    QSqlQuery drop(m_db);
    drop.prepare(QStringLiteral("DELETE FROM tasks WHERE href = :href"));
    while (query.next()) {
        const LocalTask task = readTask(query);
        if (task.dirty || keep.contains(task.href))
            continue;
        drop.bindValue(QStringLiteral(":href"), task.href);
        if (!drop.exec())
            return false;
        if (gone)
            gone->append(task);
    }

    return true;
}

QVector<RemoteTask> Store::mergeRemote(const QString &calendarHref,
                                       const QVector<RemoteTask> &tasks,
                                       QVector<LocalTask> *gone)
{
    QVector<RemoteTask> clashes;
    if (!isOpen())
        return clashes;

    QStringList keep;
    for (const RemoteTask &task : tasks)
        keep.append(task.href);

    // Collected as the pull goes, and handed over only once it has landed: a
    // device that refused the whole of it dropped nothing, and saying that it
    // had would have the pull follow a task to a row it never wrote.
    QVector<LocalTask> dropped;
    const bool applied = inTransaction([&]() {
        for (const RemoteTask &task : tasks) {
            if (clashesWith(task))
                clashes.append(task);
            else if (!upsertRemoteTask(calendarHref, task))
                return false;
        }
        return dropMissing(calendarHref, keep, &dropped);
    });

    // A pull the device would not take is left for the next one rather than
    // said here: it is the server's own listing, the cache it rolled back to is
    // what was there before, and a device with no room would make a message of
    // every refresh. What the user's own writes meet is said at the edit.
    if (!applied)
        return QVector<RemoteTask>();

    if (gone)
        gone->append(dropped);

    return clashes;
}

bool Store::upsertLocal(const LocalTask &task)
{
    if (!isOpen())
        return false;

    QSqlQuery query(m_db);
    query.prepare(QStringLiteral("INSERT OR REPLACE INTO tasks"
                                 "(href, calendar_href, uid, etag, ics, summary,"
                                 " description, status, completed, due, priority,"
                                 " reminder, reminded_for, parent_uid,"
                                 " dirty, deleted, location, url, tags, offered)"
                                 " VALUES (:href, :calendar, :uid, :etag, :ics,"
                                 " :summary, :description, :status, :completed,"
                                 " :due, :priority, :reminder, :reminded, :parent,"
                                 " :dirty, :deleted, :location, :url, :tags,"
                                 " :offered)"));
    bindTask(&query, task);
    return query.exec();
}

void Store::markReminded(const QString &href, const QString &stamp)
{
    if (!isOpen())
        return;

    QSqlQuery query(m_db);
    query.prepare(QStringLiteral("UPDATE tasks SET reminded_for = :stamp"
                                 " WHERE href = :href"));
    query.bindValue(QStringLiteral(":stamp"), stamp);
    query.bindValue(QStringLiteral(":href"), href);
    query.exec();
}

// The answer has come home, so whatever create was in doubt has been settled:
// the mark is cleared with the rest of it.
bool Store::markClean(const QString &href, const QString &etag)
{
    if (!isOpen())
        return false;

    QSqlQuery query(m_db);
    query.prepare(QStringLiteral("UPDATE tasks SET dirty = 0, deleted = 0, etag = :etag,"
                                 " offered = 0 WHERE href = :href"));
    query.bindValue(QStringLiteral(":etag"), etag);
    query.bindValue(QStringLiteral(":href"), href);
    return query.exec();
}

bool Store::markOffered(const QString &href)
{
    if (!isOpen())
        return false;

    QSqlQuery query(m_db);
    query.prepare(QStringLiteral("UPDATE tasks SET offered = 1 WHERE href = :href"));
    query.bindValue(QStringLiteral(":href"), href);
    return query.exec();
}

// Unlike markClean(), the task stays owed: the edit made here still has to go
// out, but it now carries the version the server asked for, so what goes out
// is a conditional write again rather than one that overwrites blindly. The
// version can only come from an answer, so whatever create was in doubt has
// been settled by it and the mark goes with the rest.
bool Store::setEtag(const QString &href, const QString &etag)
{
    if (!isOpen())
        return false;

    QSqlQuery query(m_db);
    query.prepare(QStringLiteral("UPDATE tasks SET etag = :etag, offered = 0"
                                 " WHERE href = :href"));
    query.bindValue(QStringLiteral(":etag"), etag);
    query.bindValue(QStringLiteral(":href"), href);
    return query.exec();
}

// Taking the server's version is the one write that goes over an edit made
// here, so the flag that holds upsertRemoteTask() back is cleared first.
bool Store::acceptRemote(const QString &calendarHref, const RemoteTask &remote)
{
    return inTransaction([&]() {
        return markClean(remote.href, remote.etag)
                && upsertRemoteTask(calendarHref, remote);
    });
}

bool Store::markDeleted(const QString &href)
{
    if (!isOpen())
        return false;

    QSqlQuery query(m_db);
    query.prepare(QStringLiteral("UPDATE tasks SET deleted = 1, dirty = 1"
                                 " WHERE href = :href"));
    query.bindValue(QStringLiteral(":href"), href);
    return query.exec();
}

bool Store::remove(const QString &href)
{
    if (!isOpen())
        return false;

    QSqlQuery query(m_db);
    query.prepare(QStringLiteral("DELETE FROM tasks WHERE href = :href"));
    query.bindValue(QStringLiteral(":href"), href);
    return query.exec();
}

bool Store::retire(const LocalTask &task)
{
    // A task the server never saw, and was never offered to, has nothing there
    // to delete. One that was offered has an answer outstanding: a create whose
    // reply never came home may have been made, so the delete is asked of the
    // server rather than assumed - a DELETE naming an href it does not hold is
    // answered 404, which is a success.
    if (task.etag.isEmpty() && !task.offered)
        return remove(task.href);
    return markDeleted(task.href);
}

bool Store::carryOver(const QVector<LocalTask> &written,
                      const QVector<LocalTask> &retired)
{
    return inTransaction([&]() {
        for (const LocalTask &task : written) {
            if (!upsertLocal(task))
                return false;
        }
        for (const LocalTask &task : retired) {
            if (!retire(task))
                return false;
        }
        return true;
    });
}
