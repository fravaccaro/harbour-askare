#ifndef ASKARE_STORE_H
#define ASKARE_STORE_H

#include <functional>

#include <QObject>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QString>
#include <QVector>

#include "types.h"

class Store : public QObject
{
    Q_OBJECT

public:
    explicit Store(QObject *parent = nullptr);
    ~Store();

    // Every write below answers whether the device took it. A disk with no
    // room left, or a database gone bad, refuses silently otherwise, and an
    // edit believed kept but never written is one the next sync cannot send
    // either. A write that does not require the answer may ignore it; the ones
    // the user made, and the ones that have to land together, may not.
    bool open();
    bool isOpen() const;
    bool clear();

    // The rows here are one account's copy, marked with the account that wrote
    // them: the server, named as Url::normalizeServer() names it, and the user
    // the server authenticated. A file marked with another account is emptied
    // rather than read, so what one account has not sent is never shown to
    // another nor offered to its server, while the same account signing in
    // again finds it and sends it. A file written before accounts were marked
    // carries no mark, and keeps its rows for the account that opens it, since
    // they are that account's own. Answers whether the rows of another account
    // were let go of, which is the one change the caller has to speak of.
    bool bindAccount(const QString &server, const QString &user);
    // The mark that names the account, kept in the file itself.
    static QString accountKey(const QString &server, const QString &user);

    bool replaceCalendars(const QVector<CalendarInfo> &calendars);
    QVector<CalendarInfo> calendars() const;

    // Returns the remote versions it would not write because the task carries
    // an edit of its own made against a version the server no longer holds.
    // The pull is one write: where the device refuses any of it, nothing of it
    // is kept and no clash is reported, the cache being as it was before.
    // `gone` is given the rows the listing no longer carried and that were
    // therefore dropped, with their identity, so the pull can tell a task
    // another client carried to another list from one deleted there.
    QVector<RemoteTask> mergeRemote(const QString &calendarHref,
                                    const QVector<RemoteTask> &tasks,
                                    QVector<LocalTask> *gone = 0);
    // Every task, whatever its place in the tree. Reminders and the cover
    // counts rely on this staying flat.
    QVector<LocalTask> tasks(const QString &calendarHref = QString()) const;
    // Tasks with no parent, plus any whose parent is no longer here.
    QVector<LocalTask> topLevelTasks(const QString &calendarHref = QString()) const;
    QVector<LocalTask> children(const QString &parentUid) const;
    QVector<LocalTask> descendants(const QString &href) const;
    QVector<LocalTask> dirtyTasks() const;
    // How many of them there are: a change or a delete the server has not been
    // told about. Counted in the database rather than by reading every row,
    // since the page that offers the way out of an account asks it of a list
    // that may be long.
    int dirtyCount() const;
    LocalTask task(const QString &href) const;
    // The row an edit named by this href is written to: the task at the href,
    // or the one that task was carried to when another client moved it, found
    // by the uid it kept. A task deleted elsewhere has neither, and the answer
    // is empty, which is an edit to a task the store has lost.
    LocalTask taskForEdit(const QString &href, const QString &uid) const;
    QVector<TagInfo> tagInfos() const;
    int openCount() const;
    int currentCount() const;
    int todayCount() const;
    int importantCount() const;
    int completedCount() const;
    LocalTask nextOpen() const;

    bool upsertLocal(const LocalTask &task);
    // A stamp rather than a change: a device that will not take it replays one
    // reminder, and the next tick writes it again. Nothing is lost by it, so it
    // is the one write that does not answer.
    void markReminded(const QString &href, const QString &stamp);
    bool markClean(const QString &href, const QString &etag);
    // Says that a create has been offered, before it is offered: the request
    // names a resource the server may already hold, and only the answer tells
    // the two apart, so a row whose answer never came home is one that has to
    // be asked about rather than let go of.
    bool markOffered(const QString &href);
    // Leaves the task owed, carrying the version the server asked for.
    bool setEtag(const QString &href, const QString &etag);
    // Writes the server's version over a task changed here, as one write: a
    // device that takes the version but not the text would settle an edit
    // nobody has seen and let the next pull drop it.
    bool acceptRemote(const QString &calendarHref, const RemoteTask &remote);
    bool markDeleted(const QString &href);
    bool remove(const QString &href);
    // Lets go of a task as its resource stands: one the server never saw goes,
    // the rest is only marked, to be deleted there first.
    bool retire(const LocalTask &task);
    // Carries what travels together to where it now belongs: the rows written
    // take the place of the rows retired, all in one write. A device that will
    // not take the whole of it leaves the tasks where they were, rather than in
    // both lists or in neither.
    bool carryOver(const QVector<LocalTask> &written,
                   const QVector<LocalTask> &retired);

private:
    bool migrate();
    // The mark the file carries, or empty when it was written before accounts
    // were told apart.
    QString accountKeyFromFile() const;
    // Writes the mark the rows belong to.
    bool writeAccountKey(const QString &key);
    // Empties the rows of an account that is not this one, or marks a file
    // that predates the mark as this account's - the first answering true, the
    // second false - in the one write that keeps a version from landing
    // without its text.
    bool settleAccount(const QString &key);
    bool dropRows();
    QVector<LocalTask> selectTasks(const QString &extra, const QString &calendarHref) const;
    LocalTask readTask(const QSqlQuery &query) const;
    LocalTask taskOfUid(const QString &uid) const;
    bool clashesWith(const RemoteTask &remote) const;
    bool upsertRemoteTask(const QString &calendarHref, const RemoteTask &task);
    bool dropMissing(const QString &calendarHref, const QStringList &keep,
                     QVector<LocalTask> *gone);
    // Runs a group of writes as one: answers whether the device took all of
    // them, and leaves the database as it was when it did not.
    bool inTransaction(const std::function<bool()> &writes);

    QSqlDatabase m_db;
    // The account the file says the rows belong to, as accountKey() names it.
    // Empty for a file written before accounts were told apart, which the
    // account opening it then claims.
    QString m_accountKey;
};

#endif
