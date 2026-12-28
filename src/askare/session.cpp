#include "session.h"

#include <QDateTime>
#include <QTime>

#include "calendarmodel.h"
#include "defaultlist.h"
#include "ics.h"
#include "markdown.h"
#include "recurrence.h"
#include "sharedtext.h"
#include "smartlistmodel.h"
#include "taskedit.h"
#include "taskmodel.h"
#include "url.h"

namespace {

// Only a field the two versions disagree on is worth putting to the user.
// Priority, status and reminder travel as they are stored, since the words for
// them live in the QML objects that already hold that mapping.
void appendDifference(QVariantList *rows, const QString &field, const QString &label,
                      const QVariant &mine, const QVariant &theirs)
{
    if (mine == theirs)
        return;

    QVariantMap row;
    row.insert(QStringLiteral("field"), field);
    row.insert(QStringLiteral("label"), label);
    row.insert(QStringLiteral("mine"), mine);
    row.insert(QStringLiteral("theirs"), theirs);
    rows->append(row);
}

// A moment as the pages word it: the date, and the time when there is one.
QString momentText(const QString &due)
{
    const QString date = Ics::dateFromDue(due);
    if (date.isEmpty())
        return QString();

    const QString time = Ics::timeFromDue(due);
    return time.isEmpty() ? date : date + QLatin1Char(' ') + time;
}

// A rule as the two sides hold it: the same schedule written another way, with
// INTERVAL=1 spelled out or the parts in another order, is no difference at all.
QString ruleText(const QString &value)
{
    const Recurrence::Rule rule = Recurrence::parse(value);
    return Recurrence::isValid(rule) ? Recurrence::serialise(rule) : value;
}

bool hasSeries(const TodoFields &fields)
{
    return !fields.rrule.isEmpty() || !fields.rdate.isEmpty();
}

bool supportedRule(const QString &value)
{
    return !value.isEmpty() && Recurrence::isEditable(Recurrence::parse(value));
}

// The same task under another collection: a resource the server has not seen,
// so it is uploaded rather than updated. The uid stays, which keeps the
// RELATED-TO links inside a moved subtree pointing at the right parent, and so
// does the reminded stamp, so carrying a task over does not replay a reminder.
LocalTask relocated(const LocalTask &task, const QString &calendarHref)
{
    LocalTask next = task;
    next.calendarHref = Url::pathWithSlash(calendarHref);
    next.href = Url::taskHref(calendarHref, task.uid);
    next.etag = QString();
    next.dirty = true;
    next.deleted = false;
    return next;
}

// A task carried out of its collection cannot keep a parent it leaves behind:
// RELATED-TO resolves by uid only within one collection. So it becomes a task
// in its own right, in the row and in the ICS alike.
LocalTask detached(const LocalTask &task)
{
    LocalTask next = task;
    next.parentUid = QString();
    TodoFields fields = Ics::parse(next.ics);
    fields.parentUid = QString();
    next.ics = Ics::rewrite(next.ics, fields);
    return next;
}

}

Session::Session(Config *config, Store *store, CalendarModel *calendars,
                 TaskModel *tasks, SmartListModel *smartLists, QObject *parent)
    : QObject(parent)
    , m_config(config)
    , m_store(store)
    , m_calendars(calendars)
    , m_tasks(tasks)
    , m_smartLists(smartLists)
    , m_busy(false)
    , m_pushOnly(false)
    , m_pullAfterConflict(false)
    , m_pushDeferred(false)
    , m_uploaded(0)
    , m_syncedOnStart(false)
{
    m_syncTimer.setSingleShot(false);
    connect(&m_syncTimer, &QTimer::timeout, this, &Session::sync);
    m_dayTimer.setSingleShot(true);
    connect(&m_dayTimer, &QTimer::timeout, this, &Session::onDayTurned);
    connect(&m_login, &LoginFlow::loginUrlReady, this, &Session::onLoginUrl);
    connect(&m_login, &LoginFlow::finished, this, &Session::onLoggedIn);
    connect(&m_login, &LoginFlow::failed, this, &Session::onLoginFailed);
    connect(&m_dav, &DavClient::principalReady, this, &Session::onPrincipal);
    connect(&m_dav, &DavClient::homeReady, this, &Session::onHome);
    connect(&m_dav, &DavClient::calendarsReady, this, &Session::onCalendars);
    connect(&m_dav, &DavClient::todosReady, this, &Session::onTodos);
    connect(&m_dav, &DavClient::uploaded, this, &Session::onUploaded);
    connect(&m_dav, &DavClient::removed, this, &Session::onRemoved);
    connect(&m_dav, &DavClient::failed, this, &Session::onDavFailed);
    connect(&m_dav, &DavClient::conflicted, this, &Session::onConflicted);
    connect(m_config, &Config::readyChanged, this, &Session::readyChanged);
    connect(m_config, &Config::configuredChanged, this, &Session::onConfiguredChanged);
    connect(m_config, &Config::secretsErrorChanged, this, &Session::secretsErrorChanged);
    connect(m_config, &Config::serverUrlChanged, this, &Session::serverUrlChanged);
    connect(m_config, &Config::usernameChanged, this, &Session::usernameChanged);
    connect(m_config, &Config::ignoreSslErrorsChanged, this, &Session::ignoreSslErrorsChanged);
    connect(m_config, &Config::syncOnStartChanged, this, &Session::syncOnStartChanged);
    connect(m_config, &Config::syncAfterPushChanged, this, &Session::syncAfterPushChanged);
    connect(m_config, &Config::syncIntervalChanged, this, &Session::syncIntervalChanged);
    connect(m_config, &Config::syncIntervalChanged, this, &Session::applySyncTimer);
    connect(m_config, &Config::showCompletedChanged, this,
            &Session::showCompletedTasksChanged);
    connect(m_config, &Config::showCompletedChanged, this, &Session::applyShowCompleted);
    connect(m_config, &Config::showCancelledChanged, this,
            &Session::showCancelledTasksChanged);
    connect(m_config, &Config::showCancelledChanged, this, &Session::applyShowCancelled);
    connect(m_config, &Config::sortKeyChanged, this, &Session::sortKeyChanged);
    connect(m_config, &Config::sortOrderChanged, this, &Session::sortOrderChanged);
    connect(m_config, &Config::sortKeyChanged, this, &Session::applySort);
    connect(m_config, &Config::sortOrderChanged, this, &Session::applySort);
    connect(m_config, &Config::defaultListChanged, this, &Session::defaultListChanged);
    connect(m_config, &Config::newTaskListChanged, this, &Session::newTaskListChanged);
    connect(m_config, &Config::newTaskDueChanged, this, &Session::newTaskDueChanged);
    connect(m_config, &Config::newTaskTimeChanged, this, &Session::newTaskTimeChanged);
    connect(m_config, &Config::newTaskReminderChanged, this,
            &Session::newTaskReminderChanged);
    connect(m_config, &Config::smartListsChanged, m_smartLists, &SmartListModel::reload);
    connect(m_config, &Config::readyChanged, this, &Session::syncIfStartupWanted);
    // A file that cannot be brought to the schema this version reads leaves the
    // app with nothing to show and nothing to write; it is said here, since the
    // window is not there to be told yet, and said again once it is.
    if (!m_store->open())
        setError(tr("The tasks on this device could not be read."));
    else
        // The rows are one account's copy, and the settings name the account
        // they were written under. A file that predates the mark keeps them for
        // it, which is the account that wrote them.
        adoptAccount(m_config->serverUrl(), m_config->username());
    // The saved sets are a preference of this device and outlive a sign-out, so
    // their rows stand before any sync and whether or not anyone is signed in.
    m_smartLists->reload();
    applyShowCompleted();
    applyShowCancelled();
    applySort();
    if (m_config->isReady() && m_config->isConfigured()) {
        applyCredentials();
        applyDefaultList();
    }
    applySyncTimer();
    applyDayTimer();
    syncIfStartupWanted();
}

bool Session::isReady() const
{
    return m_config->isReady();
}

bool Session::isConfigured() const
{
    return m_config->isConfigured();
}

QString Session::secretsError() const
{
    return m_config->secretsError();
}

QString Session::serverUrl() const
{
    return m_config->serverUrl();
}

QString Session::username() const
{
    return m_config->username();
}

bool Session::ignoreSslErrors() const
{
    return m_config->ignoreSslErrors();
}

void Session::setIgnoreSslErrors(bool ignore)
{
    m_config->setIgnoreSslErrors(ignore);
}

bool Session::syncOnStart() const
{
    return m_config->syncOnStart();
}

void Session::setSyncOnStart(bool enabled)
{
    m_config->setSyncOnStart(enabled);
}

int Session::syncInterval() const
{
    return m_config->syncInterval();
}

void Session::setSyncInterval(int minutes)
{
    m_config->setSyncInterval(minutes);
}

bool Session::syncAfterPush() const
{
    return m_config->syncAfterPush();
}

void Session::setSyncAfterPush(bool enabled)
{
    m_config->setSyncAfterPush(enabled);
}

bool Session::showCompletedTasks() const
{
    return m_config->showCompleted();
}

void Session::setShowCompletedTasks(bool show)
{
    m_config->setShowCompleted(show);
}

void Session::applyShowCompleted()
{
    m_tasks->setShowCompleted(m_config->showCompleted());
}

bool Session::showCancelledTasks() const
{
    return m_config->showCancelled();
}

void Session::setShowCancelledTasks(bool show)
{
    m_config->setShowCancelled(show);
}

void Session::applyShowCancelled()
{
    m_tasks->setShowCancelled(m_config->showCancelled());
}

QString Session::sortKey() const
{
    return m_config->sortKey();
}

void Session::setSortKey(const QString &key)
{
    m_config->setSortKey(key);
}

QString Session::sortOrder() const
{
    return m_config->sortOrder();
}

void Session::setSortOrder(const QString &order)
{
    m_config->setSortOrder(order);
}

QString Session::defaultList() const
{
    return m_config->defaultList();
}

// Chosen from the settings page, so the view follows at once. A value already
// in force is left be, lest re-picking it pulls a view the user has since moved.
void Session::setDefaultList(const QString &view)
{
    if (view == m_config->defaultList())
        return;

    m_config->setDefaultList(view);
    applyDefaultList();
}

QString Session::newTaskList() const
{
    return m_config->newTaskList();
}

void Session::setNewTaskList(const QString &href)
{
    m_config->setNewTaskList(href);
}

QString Session::newTaskDue() const
{
    return m_config->newTaskDue();
}

void Session::setNewTaskDue(const QString &due)
{
    m_config->setNewTaskDue(due);
}

QString Session::newTaskTime() const
{
    return m_config->newTaskTime();
}

void Session::setNewTaskTime(const QString &time)
{
    m_config->setNewTaskTime(time);
}

int Session::newTaskReminder() const
{
    return m_config->newTaskReminder();
}

void Session::setNewTaskReminder(int minutes)
{
    m_config->setNewTaskReminder(minutes);
}

void Session::applySort()
{
    m_tasks->setDefaultSort(m_config->sortKey(), m_config->sortOrder());
}

void Session::applyDefaultList()
{
    const QString view = m_config->defaultList();
    if (view.isEmpty())
        m_tasks->showAll();
    else if (view == QLatin1String("current"))
        m_tasks->showCurrent();
    else if (view == QLatin1String("today"))
        m_tasks->showToday();
    else if (view == QLatin1String("important"))
        m_tasks->showImportant();
    else if (view == QLatin1String("completed"))
        m_tasks->showCompleted();
    else if (view.startsWith(QLatin1String("smart:")))
        applySmartListDefault(view.mid(6).toInt());
    else
        applyCalendarDefault(view);
}

// A saved search the view opens on, by the id it was filed under, so a rename
// does not lose it. A set deleted since leaves the list on All.
void Session::applySmartListDefault(int id)
{
    const QString name = m_config->smartListName(id);
    if (name.isEmpty()) {
        m_tasks->showAll();
        return;
    }
    m_tasks->showSmart(id, name, m_config->smartListFilters(id));
}

// A task list the view opens on, by href. One the device does not hold - a list
// gone since, or a fresh sign-in before the first sync has read them - leaves
// the list on All.
void Session::applyCalendarDefault(const QString &href)
{
    const QString name = m_calendars->nameOfHref(href);
    if (name.isEmpty())
        m_tasks->showAll();
    else
        m_tasks->showCalendar(href, name);
}

void Session::applySyncTimer()
{
    const int minutes = m_config->syncInterval();
    if (minutes <= 0 || !m_config->isConfigured()) {
        m_syncTimer.stop();
        return;
    }

    m_syncTimer.setInterval(minutes * 60 * 1000);
    m_syncTimer.start();
}

// Today is a date rather than a sync, so the views turn over by themselves at
// midnight: an app left open shows the new day without waiting for a run. The
// timer is armed again each time, since a day is not always 24 hours long.
void Session::applyDayTimer()
{
    const QDateTime now = QDateTime::currentDateTime();
    const QDateTime midnight(now.date().addDays(1), QTime(0, 0));
    m_dayTimer.start(now.msecsTo(midnight) + 1000);
}

void Session::onDayTurned()
{
    reloadModels();
    applyDayTimer();
}

void Session::syncIfStartupWanted()
{
    if (m_syncedOnStart || !m_config->isReady() || !m_config->isConfigured())
        return;
    if (!m_config->syncOnStart())
        return;

    m_syncedOnStart = true;
    sync();
}

int Session::openCount() const
{
    return m_store->isOpen() ? m_store->openCount() : 0;
}

int Session::currentCount() const
{
    return m_store->isOpen() ? m_store->currentCount() : 0;
}

int Session::todayCount() const
{
    return m_store->isOpen() ? m_store->todayCount() : 0;
}

int Session::importantCount() const
{
    return m_store->isOpen() ? m_store->importantCount() : 0;
}

int Session::saveSmartList(const QString &name, const QVariantMap &filters)
{
    return m_config->addSmartList(name, filters);
}

void Session::updateSmartList(int id, const QVariantMap &filters)
{
    m_config->setSmartListFilters(id, filters);
    // A task list showing the set reads the copy it took when the view was
    // chosen, not the config, so that copy is what has to move.
    if (m_tasks->smartListId() == id)
        m_tasks->showSmart(id, m_config->smartListName(id), filters);
}

void Session::deleteSmartList(int id)
{
    // The view would otherwise go on showing a set that no longer exists.
    if (m_tasks->smartListId() == id)
        m_tasks->showAll();
    // A default naming the set goes with it, rather than pointing at whatever
    // set next climbs to its id. Written straight to the config, so a view the
    // user is on rather than the one being deleted is not pulled to All.
    if (m_config->defaultList() == QStringLiteral("smart:") + QString::number(id))
        m_config->setDefaultList(QString());
    m_config->removeSmartList(id);
}

QVariantList Session::tags() const
{
    QVariantList out;
    const QVector<TagInfo> infos = m_store->tagInfos();
    for (const TagInfo &info : infos) {
        QVariantMap entry;
        entry.insert(QStringLiteral("name"), info.name);
        entry.insert(QStringLiteral("count"), info.openCount);
        out.append(entry);
    }
    return out;
}

int Session::completedCount() const
{
    return m_store->isOpen() ? m_store->completedCount() : 0;
}

QString Session::nextDueSummary() const
{
    return m_store->isOpen() ? m_store->nextOpen().summary : QString();
}

void Session::setBusy(bool busy)
{
    if (busy == m_busy)
        return;

    m_busy = busy;
    emit busyChanged();
}

void Session::setError(const QString &error)
{
    if (error == m_error)
        return;

    m_error = error;
    emit errorMessageChanged();
}

// A write the device refused: a disk with no room left, or a database gone
// bad. A change believed kept but never written is one the next sync cannot
// send either, so it is always said - as a notice, since it belongs to the
// edit rather than to a sync, and the error line is the sync's own.
void Session::reportUnwritable()
{
    emit notice(tr("Couldn't save changes on this device. Storage may be full."));
}

void Session::reloadModels()
{
    m_calendars->reload();
    m_tasks->reload();
    // The counts beside the saved sets are read from the store, so they follow
    // the same beat as the counts beside the built-in views.
    m_smartLists->reload();
    emit coverChanged();
    emit tasksChanged();
}

void Session::applyCredentials()
{
    m_store->open();
    // The rows on this device are one account's copy. A sign-in, or a server or
    // user set without one, that names another account leaves none of the
    // account before behind: not to be shown, and not to be offered to the
    // server that answers now.
    adoptAccount(m_config->serverUrl(), m_config->username());
    m_dav.setServer(m_config->serverUrl());
    m_dav.setCredentials(m_config->username(), m_config->password());
    m_dav.setIgnoreSslErrors(m_config->ignoreSslErrors());
    reloadModels();
}

void Session::onConfiguredChanged()
{
    emit configuredChanged();
    if (m_config->isConfigured()) {
        applyCredentials();
        applyDefaultList();
    }
    applySyncTimer();
    syncIfStartupWanted();
}

void Session::startLogin(const QString &serverUrl)
{
    setError(QString());
    setBusy(true);
    m_config->setServerUrl(serverUrl);
    m_login.start(serverUrl, m_config->ignoreSslErrors());
}

void Session::cancelLogin()
{
    m_login.cancel();
    setBusy(false);
    if (!m_loginUrl.isEmpty()) {
        m_loginUrl.clear();
        emit loginUrlChanged();
    }
}

// How much there is to lose by leaving: every task the server has not been
// told about, a change and a delete alike. Asked by the page that offers the
// way out of an account, since the account and its tasks go together.
int Session::owedCount() const
{
    return m_store->dirtyCount();
}

void Session::logout()
{
    // Everything the phone is holding goes with the account, including the
    // changes and the questions the server has never seen: the page before
    // this one is where that is said, and owedCount() is what it counts.
    cancelLogin();
    // Whatever the server was being asked is no longer wanted, and an answer
    // arriving afterwards would write about the account that has just left
    // into a store emptied for the next one: a create settling a row nobody
    // has any more, a whole listing filling the store again. So it is let go
    // of before anything is cleared, and the run it belonged to with it.
    m_dav.abandon();
    forgetServerState();
    if (!m_store->clear())
        setError(tr("The tasks on this device could not be removed."));

    m_config->clearCredentials();
    m_tasks->showAll();
    reloadModels();
}

// Everything held here that is the server's rather than the device's: the
// request in flight, what was waiting on it, the questions a refusal asked and
// the listing that was being read. Leaving an account and another one signing
// in are the two ways the account on the other side stops being the one these
// belong to. The store is not emptied here: what it owes stays owed to the
// account that made it, which is for those two to decide about.
void Session::forgetServerState()
{
    m_pendingUploads.clear();
    m_pendingCalendars.clear();
    m_gone.clear();
    m_inFlight = LocalTask();
    m_currentCalendarHref.clear();
    m_pushOnly = false;
    m_pullAfterConflict = false;
    m_pushDeferred = false;
    m_uploaded = 0;
    // The run that would have cleared this was the one just let go of, so the
    // app must not be left looking busy for good.
    setBusy(false);
    m_syncTimer.stop();
    m_syncedOnStart = false;
    m_refused.clear();
    m_conflicts.clear();
    emit conflictsChanged();
}

// The rows here are one account's copy, and a sign-in may name another one. The
// account before keeps nothing on this device: what it had not sent is dropped
// with it rather than shown to the account here or offered to its server, since
// a file of one account's is not another's to read. What is said before it is
// dropped is how much there was, because losing it is never silent.
void Session::adoptAccount(const QString &server, const QString &user)
{
    const int owed = m_store->dirtyCount();
    if (!m_store->bindAccount(server, user))
        return;

    // Nothing the account that has left asked for is wanted any more: an answer
    // arriving now would write about it into a copy that is another's.
    m_dav.abandon();
    forgetServerState();
    // The view on show may name a task list of the account that has left, as
    // may the one the app opens on and the one new tasks go to. The rest of
    // what a new task is filled in with is no account's, and stays.
    m_tasks->showAll();
    if (DefaultList::namesCalendar(m_config->defaultList()))
        m_config->setDefaultList(QString());
    m_config->setNewTaskList(QString());
    if (owed > 0) {
        emit notice(tr("%n task(s) of the account before had not been uploaded and"
                       " were removed.", "", owed));
    }
}

void Session::reloadSecrets()
{
    m_config->reloadSecrets();
}

void Session::onLoginUrl(const QString &url)
{
    setBusy(false);
    m_loginUrl = url;
    emit loginUrlChanged();
    emit loginUrlReady(url);
}

void Session::onLoggedIn(const QString &server, const QString &user,
                         const QString &password)
{
    m_config->setServerUrl(server);
    m_config->setUsername(user);
    m_config->setPassword(password);
    applyCredentials();
    emit loginSucceeded();
    m_syncedOnStart = true;
    sync();
}

// The sign-in pages show the reason themselves, so it does not also become a
// notice over whatever the user is looking at.
void Session::onLoginFailed(const QString &error)
{
    setBusy(false);
    emit loginFailed(error);
}

void Session::sync()
{
    if (!m_config->isConfigured() || m_busy)
        return;

    m_pushOnly = false;
    m_uploaded = 0;
    setError(QString());
    setBusy(true);
    applyCredentials();
    m_dav.discoverPrincipal();
}

void Session::onPrincipal(const QString &href)
{
    m_dav.discoverHome(href);
}

void Session::onHome(const QString &href)
{
    m_dav.listCalendars(href);
}

void Session::onCalendars(const QVector<CalendarInfo> &calendars)
{
    m_store->replaceCalendars(calendars);
    settleGoneCalendar(calendars);
    m_pendingCalendars = calendars;
    fetchNextCalendar();
}

// A task list the server no longer lists - removed in Nextcloud, say - takes
// with it the view showing it, a default naming it and the choice of it for new
// tasks: the view falls back to All and the other two are let go of, rather
// than left naming nothing. Read as the list is, before the calendars and their
// tasks are pulled.
void Session::settleGoneCalendar(const QVector<CalendarInfo> &calendars)
{
    if (m_tasks->filter() == QLatin1String("calendar")
            && !DefaultList::listsCalendar(calendars, m_tasks->calendarHref()))
        m_tasks->showAll();

    const QString view = m_config->defaultList();
    if (DefaultList::namesCalendar(view) && !DefaultList::listsCalendar(calendars, view))
        m_config->setDefaultList(QString());
    if (!DefaultList::listsCalendar(calendars, m_config->newTaskList()))
        m_config->setNewTaskList(QString());
}

void Session::fetchNextCalendar()
{
    if (m_pendingCalendars.isEmpty()) {
        followGone();
        m_pendingUploads = withoutConflicts(m_store->dirtyTasks());
        pushNext();
        return;
    }

    const CalendarInfo info = m_pendingCalendars.takeFirst();
    m_currentCalendarHref = Url::pathWithSlash(info.href);
    m_dav.fetchTodos(m_currentCalendarHref);
}

void Session::onTodos(const QVector<RemoteTask> &tasks)
{
    const QVector<RemoteTask> clashes =
            m_store->mergeRemote(m_currentCalendarHref, tasks, &m_gone);
    for (const RemoteTask &remote : clashes)
        noteConflict(remote);

    settleVanished(tasks);
    fetchNextCalendar();
}

// A task the server refused and then did not list is one it no longer has:
// the refusal was an If-Match naming a resource deleted elsewhere since, and
// the pull it earned is what says so. The REPORT is read as the whole of the
// calendar, which is what dropMissing() already takes it for.
void Session::settleVanished(const QVector<RemoteTask> &seen)
{
    if (m_refused.isEmpty())
        return;

    QSet<QString> present;
    for (const RemoteTask &task : seen)
        present.insert(task.href);

    const QSet<QString> refused = m_refused;
    for (const QString &href : refused) {
        const LocalTask mine = m_store->task(href);
        const bool readHere = !mine.href.isEmpty()
                && Url::pathWithSlash(mine.calendarHref) == m_currentCalendarHref;
        if (!readHere || present.contains(href))
            continue;

        m_refused.remove(href);
        restartVanished(mine);
    }
}

// The delete such a task was waiting to make has already happened elsewhere,
// so it is simply let go of. Anything else is an edit nobody has seen, which
// is kept: dropping the ETag turns the next write into the If-None-Match: *
// that puts the task back where it was, under the href and uid it already
// has, so a subtask still names its parent. Without this the task would stay
// owed and held in m_refused for as long as the app ran, offering an edit
// that could never go out and saying nothing about it.
void Session::restartVanished(const LocalTask &mine)
{
    if (mine.deleted) {
        if (!m_store->remove(mine.href))
            reportUnwritable();
        return;
    }

    // The version the refusal named goes only if the device lets go of it: the
    // task stays owed either way, and what is said here is about the server.
    if (!m_store->setEtag(mine.href, QString())) {
        reportUnwritable();
        return;
    }

    setError(tr("%1 was deleted on the server. The change made here is kept "
                "and sent again.").arg(mine.summary));
}

// A task changed on both sides. The merge left the edit made here alone, so
// the two versions are still whole and the user can be asked which to keep.
void Session::noteConflict(const RemoteTask &remote)
{
    // Whatever becomes of the task now supersedes any earlier refusal of it.
    m_refused.remove(remote.href);
    const LocalTask mine = m_store->task(remote.href);
    const TodoFields theirs = Ics::parse(remote.ics);
    // Both sides arrived at the same task: nothing to choose between, and
    // nothing worth saying about it either.
    if (differencesBetween(Ics::parse(mine.ics), theirs).isEmpty()) {
        if (!m_store->markClean(remote.href, remote.etag))
            reportUnwritable();
        return;
    }

    // Deleted here. The delete is the answer the user has already given; it
    // only wants the version the server asks for to go through.
    if (mine.deleted) {
        if (!m_store->setEtag(remote.href, remote.etag))
            reportUnwritable();
        return;
    }

    const int at = indexOfConflict(remote.href);
    // Asked already and still unanswered: the pair is kept current rather than
    // the same question put twice.
    if (at >= 0) {
        m_conflicts[at] = qMakePair(mine, remote);
        return;
    }

    m_conflicts.append(qMakePair(mine, remote));
    emit conflictsChanged();
    setError(tr("%1 changed on the server as well. Choose which version to keep.")
             .arg(mine.summary));
}

int Session::indexOfConflict(const QString &href) const
{
    for (int i = 0; i < m_conflicts.size(); ++i) {
        if (m_conflicts.at(i).first.href == href)
            return i;
    }

    return -1;
}

// Takes the pair out, so an answer settles a task once and the next sync is
// free to raise it again.
bool Session::takeConflict(const QString &href, QPair<LocalTask, RemoteTask> *pair)
{
    const int at = indexOfConflict(href);
    if (at < 0)
        return false;

    *pair = m_conflicts.at(at);
    m_conflicts.remove(at);
    return true;
}

// A task waiting to be settled must not go out: the version it carries is the
// one the server has already refused, and sending it only earns another 412.
QVector<LocalTask> Session::withoutConflicts(const QVector<LocalTask> &tasks) const
{
    if (m_conflicts.isEmpty() && m_refused.isEmpty())
        return tasks;

    QVector<LocalTask> out;
    for (const LocalTask &task : tasks) {
        if (indexOfConflict(task.href) < 0 && !m_refused.contains(task.href))
            out.append(task);
    }
    return out;
}

// A parent is named by uid, which is no answer to put to the user. A parent
// this device has not got stays named by its uid rather than by nothing.
QString Session::taskName(const QString &uid) const
{
    if (uid.isEmpty())
        return QString();

    const QVector<LocalTask> tasks = m_store->tasks();
    for (const LocalTask &task : tasks) {
        if (task.uid == uid)
            return task.summary;
    }

    return uid;
}

// Every field a task carries that the user set, so a version differing only in
// something not listed here is taken for identical and settled without asking.
// The completion stamp and the uid are left out: both follow from the rest.
QVariantList Session::differencesBetween(const TodoFields &mine,
                                         const TodoFields &theirs) const
{
    QVariantList rows;
    appendDifference(&rows, QStringLiteral("summary"), tr("Name"),
                     mine.summary, theirs.summary);
    appendDifference(&rows, QStringLiteral("status"), tr("Status"),
                     mine.status, theirs.status);
    appendDifference(&rows, QStringLiteral("priority"), tr("Priority"),
                     mine.priority, theirs.priority);
    appendDifference(&rows, QStringLiteral("percent"), tr("Completion"),
                     mine.percent, theirs.percent);
    appendDifference(&rows, QStringLiteral("start"), tr("Start"),
                     momentText(mine.start), momentText(theirs.start));
    appendDifference(&rows, QStringLiteral("due"), tr("Due"),
                     momentText(mine.due), momentText(theirs.due));
    appendDifference(&rows, QStringLiteral("rrule"), tr("Repeats"),
                     ruleText(mine.rrule), ruleText(theirs.rrule));
    appendDifference(&rows, QStringLiteral("reminder"), tr("Reminder"),
                     mine.reminder, theirs.reminder);
    appendDifference(&rows, QStringLiteral("tags"), tr("Tags"),
                     mine.tags.join(QStringLiteral(", ")),
                     theirs.tags.join(QStringLiteral(", ")));
    appendDifference(&rows, QStringLiteral("location"), tr("Location"),
                     mine.location, theirs.location);
    appendDifference(&rows, QStringLiteral("url"), tr("Address"), mine.url, theirs.url);
    appendDifference(&rows, QStringLiteral("description"), tr("Notes"),
                     mine.description, theirs.description);
    appendDifference(&rows, QStringLiteral("parent"), tr("Subtask of"),
                     taskName(mine.parentUid), taskName(theirs.parentUid));
    return rows;
}

QVariantMap Session::conflictRow(const QPair<LocalTask, RemoteTask> &pair) const
{
    QVariantMap row;
    row.insert(QStringLiteral("href"), pair.first.href);
    row.insert(QStringLiteral("summary"), pair.first.summary);
    row.insert(QStringLiteral("differences"),
               differencesBetween(Ics::parse(pair.first.ics), Ics::parse(pair.second.ics)));
    return row;
}

QVariantList Session::conflicts() const
{
    QVariantList list;
    list.reserve(m_conflicts.size());
    for (int i = 0; i < m_conflicts.size(); ++i)
        list.append(conflictRow(m_conflicts.at(i)));

    return list;
}

// The task stays owed and takes on the version the server answered with, so
// what goes out is a conditional write again rather than one that overwrites
// whatever is there by then.
void Session::resolveKeepMine(const QString &href)
{
    QPair<LocalTask, RemoteTask> pair;
    if (!takeConflict(href, &pair))
        return;

    // A device that will not take the version leaves the row as it was and the
    // answer standing: the next refusal asks the same question again.
    emit conflictsChanged();
    if (!m_store->setEtag(href, pair.second.etag)) {
        reportUnwritable();
        return;
    }

    pushDirty();
}

void Session::resolveKeepTheirs(const QString &href)
{
    QPair<LocalTask, RemoteTask> pair;
    if (!takeConflict(href, &pair))
        return;

    // A row the device would not write stays owed, with the text written here
    // still on it, so the next run earns the same refusal and asks again.
    emit conflictsChanged();
    if (!m_store->acceptRemote(pair.first.calendarHref, pair.second)) {
        reportUnwritable();
        return;
    }

    reloadModels();
}

void Session::pushNext()
{
    if (m_pendingUploads.isEmpty()) {
        finishSync();
        return;
    }

    const LocalTask task = m_pendingUploads.takeFirst();
    // A create is the one write that cannot be asked for twice: it names a
    // resource the server may already hold, and it is the answer - not the
    // request - that says whether the server made it. So the row is stamped
    // before it goes out, and a delete that arrives while the answer is still
    // owed waits for the server rather than dropping a task that may be there.
    // The stamp is written now or not at all: an unstamped create in doubt is
    // one a delete would let go of, so the row is left owed for the next run.
    if (!task.deleted && task.etag.isEmpty() && !m_store->markOffered(task.href)) {
        reportUnwritable();
        pushNext();
        return;
    }

    // Kept so the answer can be told from the row it was built from: the user
    // may edit that row again before the answer arrives.
    m_inFlight = task;
    if (task.deleted)
        m_dav.remove(task.href, task.etag);
    else
        m_dav.upload(task.href, Ics::normalize(task.ics), task.etag);
}

void Session::finishSync()
{
    // Only a run that uploaded something may pull afterwards: a task the server
    // keeps rejecting stays dirty, and pushDirty() below would re-queue it.
    const bool pullAfterPush = m_pushOnly && m_uploaded > 0 && m_config->syncAfterPush();
    // A refused write earns a pull whatever the settings say: the pull is what
    // reads the version the server holds, and so what raises the question.
    const bool pull = pullAfterPush || m_pullAfterConflict;
    m_pullAfterConflict = false;
    setBusy(false);
    reloadModels();
    if (m_syncTimer.isActive())
        m_syncTimer.start();
    pushDirty();
    if (pull && !m_busy)
        QTimer::singleShot(0, this, &Session::sync);
}

// A write refused for the version it names. The task keeps its edit and stays
// owed; the pull this earns reads what the server holds and puts the two side
// by side. Until then the task is held back, so a refusal the pull turns out
// not to explain is offered once and not again in a circle. The rest of what
// is owed is still worth sending, so the run carries on.
void Session::onConflicted(const QString &href)
{
    m_refused.insert(href);
    m_pullAfterConflict = true;
    if (!m_pendingUploads.isEmpty()) {
        pushNext();
        return;
    }

    finishSync();
}

// The write landed, but the row may have been edited again while its answer
// travelled: saveTask() writes to the store whatever is on the wire. Calling
// markClean() then would clear the mark that was to send that newer edit -
// and the edit itself would go unnoticed until the next pull wrote the
// server's older copy over it. The version alone is taken instead, leaving
// the task owed so what goes out next is a conditional write of the edit.
void Session::onUploaded(const QString &href, const QString &etag)
{
    ++m_uploaded;
    const LocalTask now = m_store->task(href);
    // A delete made meanwhile counts the same: markClean() would unmark it.
    const bool editedAgain = !now.href.isEmpty()
            && (now.deleted || now.ics != m_inFlight.ics);
    // A row the device would not settle stays owed, so the next run offers it
    // once more; it is said rather than left to be found missing later.
    const bool recorded = editedAgain ? m_store->setEtag(href, etag)
                                      : m_store->markClean(href, etag);
    if (!recorded)
        reportUnwritable();

    pushNext();
}

void Session::onRemoved(const QString &href)
{
    ++m_uploaded;
    if (!m_store->remove(href))
        reportUnwritable();
    pushNext();
}

void Session::onDavFailed(const QString &error)
{
    if (!m_pendingUploads.isEmpty() || !m_pendingCalendars.isEmpty()) {
        setError(error);
        m_pendingCalendars.clear();
        pushNext();
        return;
    }

    setBusy(false);
    setError(error);
    reloadModels();
    // Only an edit sets the flag, and pushDirty() clears it before sending, so
    // a run that keeps failing is retried once rather than over and over.
    if (m_pushDeferred)
        pushDirty();
}

// A task the pull no longer found in its list is not always gone: another
// client may have carried it to another list, where the same uid names it, and
// the row it went to is the task. A page showing it follows, which is what
// keeps some other client's move from leaving a page on a task that is not
// there any more. A uid the store does not hold anywhere is a task deleted
// elsewhere: there is no page to follow it to, and nothing is said of it here.
void Session::followGone()
{
    const QVector<LocalTask> gone = m_gone;
    m_gone.clear();
    for (const LocalTask &task : gone) {
        const LocalTask moved = m_store->taskForEdit(task.href, task.uid);
        if (!moved.href.isEmpty() && moved.href != task.href)
            emit taskMoved(task.href, moved.href);
    }
}

void Session::pushDirty()
{
    if (!m_config->isConfigured())
        return;

    // A run is already on the wire. The edit is owed a push of its own once
    // that run ends, which a run ending in failure would otherwise not give.
    if (m_busy) {
        m_pushDeferred = true;
        return;
    }

    m_pushDeferred = false;
    m_pendingUploads = withoutConflicts(m_store->dirtyTasks());
    if (m_pendingUploads.isEmpty())
        return;

    m_pushOnly = true;
    m_uploaded = 0;
    setBusy(true);
    pushNext();
}

// A task carried to another list is written under its new collection and
// deleted from the old one; the subtree follows, since RELATED-TO resolves by
// uid only within one collection.
bool Session::moveSubtree(const QString &href, const QString &calendarHref)
{
    const LocalTask root = m_store->task(href);
    if (root.href.isEmpty())
        return true;

    const QVector<LocalTask> following = m_store->descendants(href);
    // Only the root leaves a parent behind; the subtree keeps its own links.
    QVector<LocalTask> written;
    written.append(detached(relocated(root, calendarHref)));
    QVector<LocalTask> retired;
    retired.append(root);
    for (const LocalTask &task : following) {
        written.append(relocated(task, calendarHref));
        retired.append(task);
    }

    // Written before the originals are retired, and all in one write: a device
    // that will not take the whole of it leaves the task in the list it was in
    // rather than in both or in neither.
    if (!m_store->carryOver(written, retired))
        return false;

    emit taskMoved(root.href, Url::taskHref(calendarHref, root.uid));
    return true;
}

bool Session::saveTask(const QVariantMap &fields)
{
    const QString target = fields.value(QStringLiteral("calendarHref")).toString();
    if (target.isEmpty()) {
        setError(tr("Choose a list for the task."));
        return false;
    }

    // The task the save is written to. The href names it, unless another
    // client has carried it to another list since: then the task is the row it
    // went to, and writing this text back where it was would leave two of them.
    const QString href = fields.value(QStringLiteral("href")).toString();
    const LocalTask row = m_store->taskForEdit(
                href, fields.value(QStringLiteral("uid")).toString());

    // compose() leaves the task in the collection it already sits in, so the
    // edit lands there first and a move carries it over after. A device that
    // will not keep the text answers here, before anything is offered to the
    // server: the queue is read out of the store, so there would be nothing to
    // send, and the dialog's text would be lost with the dialog.
    if (!m_store->upsertLocal(TaskEdit::compose(
                                  row, fields.value(QStringLiteral("file")).toString(),
                                  fields))) {
        reportUnwritable();
        reloadModels();
        return false;
    }

    // Pages holding the href the dialog was opened on follow the task to the
    // row the edit was written to, before any move takes it further. A task the
    // store has lost has no row to follow: it is written back at this href.
    if (!row.href.isEmpty() && row.href != href)
        emit taskMoved(href, row.href);

    // A move the device would not take leaves the text kept in the list the
    // task was in, and the save unfinished: the editor is opened with it again,
    // so trying again is what carries it over.
    if (TaskEdit::movesList(href, row, target) && !moveSubtree(row.href, target)) {
        reportUnwritable();
        reloadModels();
        return false;
    }

    reloadModels();
    pushDirty();
    return true;
}

bool Session::dropTask(const LocalTask &task)
{
    return m_store->retire(task);
}

void Session::deleteTask(const QString &href)
{
    // A subtree is let go of one row at a time rather than as one write: what a
    // device refuses to take is still there and still listed, which is the
    // honest answer to a delete it did not keep.
    const QVector<LocalTask> children = m_store->descendants(href);
    bool kept = true;
    for (const LocalTask &child : children)
        kept = dropTask(child) && kept;
    kept = dropTask(m_store->task(href)) && kept;
    if (!kept)
        reportUnwritable();

    reloadModels();
    pushDirty();
}

void Session::applyPercent(const QString &href, int percent)
{
    QVariantMap fields = taskFields(href);
    if (fields.isEmpty())
        return;

    // The quick toggle works the status out from the percentage, so it must
    // override the stored status the snapshot carried along.
    fields.insert(QStringLiteral("percent"), percent);
    fields.insert(QStringLiteral("status"), Ics::statusFromPercent(percent));
    saveTask(fields);
}

void Session::toggleDone(const QString &href)
{
    const QVariantMap fields = taskFields(href);
    if (fields.isEmpty())
        return;

    const bool done = fields.value(QStringLiteral("percent")).toInt() >= 100;
    applyPercent(href, done ? 0 : 100);
}

void Session::markDone(const QString &href)
{
    const QVariantMap fields = taskFields(href);
    if (fields.isEmpty())
        return;
    if (fields.value(QStringLiteral("percent")).toInt() >= 100)
        return;

    applyPercent(href, 100);
}

void Session::completeSeries(const QString &href)
{
    const LocalTask task = m_store->task(href);
    if (task.href.isEmpty())
        return;

    const Ics::Revision closed = Ics::seriesCompletion(task.ics);
    if (!closed.valid)
        return;

    if (!m_store->upsertLocal(TaskEdit::carried(task, closed.ics, closed.fields))) {
        reportUnwritable();
        return;
    }

    reloadModels();
    pushDirty();
}

QString Session::renderNotes(const QString &markdown) const
{
    return Markdown::toHtml(markdown);
}

// The snapshot TaskDetailPage expects, so a reminder tap can open a task from
// its href alone. An unknown href yields an empty map.
QVariantMap Session::taskFields(const QString &href) const
{
    const LocalTask task = m_store->task(href);
    if (task.href.isEmpty())
        return QVariantMap();

    // The start date is only kept in the ICS, and a repeating task is shown at
    // the occurrence the series has reached, so both are read from there.
    const Ics::Standing now = Ics::standing(task.ics);
    const QString start = now.occurrence.valid ? now.occurrence.start : now.fields.start;
    const QString due = now.occurrence.valid ? now.occurrence.due : task.due;

    QVariantMap fields;
    fields.insert(QStringLiteral("href"), task.href);
    fields.insert(QStringLiteral("calendarHref"), task.calendarHref);
    fields.insert(QStringLiteral("uid"), task.uid);
    fields.insert(QStringLiteral("parentUid"), task.parentUid);
    fields.insert(QStringLiteral("summary"), task.summary);
    fields.insert(QStringLiteral("description"), task.description);
    fields.insert(QStringLiteral("location"), task.location);
    fields.insert(QStringLiteral("url"), task.url);
    fields.insert(QStringLiteral("tags"), toVariantList(task.tags));
    fields.insert(QStringLiteral("status"), task.status);
    fields.insert(QStringLiteral("startDate"), Ics::dateFromDue(start));
    fields.insert(QStringLiteral("startTime"), Ics::timeFromDue(start));
    fields.insert(QStringLiteral("dueDate"), Ics::dateFromDue(due));
    fields.insert(QStringLiteral("dueTime"), Ics::timeFromDue(due));
    fields.insert(QStringLiteral("priority"), task.priority);
    fields.insert(QStringLiteral("percent"),
                  Ics::percentFromStatus(task.status, now.fields.percent));
    fields.insert(QStringLiteral("reminder"), task.reminder);
    const bool repeats = hasSeries(now.fields);
    QDate anchor = Recurrence::dayOf(now.fields.start);
    if (!anchor.isValid())
        anchor = Recurrence::dayOf(now.fields.due);
    const bool supported = supportedRule(now.fields.rrule) && anchor.isValid();
    fields.insert(QStringLiteral("recurring"), now.repeating);
    fields.insert(QStringLiteral("hasRecurrence"), repeats);
    fields.insert(QStringLiteral("recurrenceSupported"), supported);
    fields.insert(QStringLiteral("seriesOpen"), now.occurrence.valid);
    fields.insert(QStringLiteral("recurrence"),
                  supported ? Ics::recurrenceText(now.fields)
                            : (repeats ? tr("Custom repeat rule") : QString()));
    fields.insert(QStringLiteral("repeat"),
                  supported ? TaskEdit::repeatObject(Recurrence::parse(now.fields.rrule), anchor)
                            : QVariantMap());
    return fields;
}

QString Session::repeatText(const QVariantMap &repeat) const
{
    return Recurrence::describe(TaskEdit::ruleFromRepeat(repeat, QDate()));
}

// What an editor is handed as it opens, and what it hands back when it saves:
// the version its text reads at and the file that text was read from. A pull
// can replace the task while the dialog is held, and a write made from the
// text on show has to be offered against the version it was made from, and
// composed over the file it was made on, rather than over what has arrived
// since.
QString Session::versionOfTask(const QString &href) const
{
    return m_store->task(href).etag;
}

QString Session::taskFile(const QString &href) const
{
    return m_store->task(href).ics;
}

QVariantMap Session::newTaskFields(const QString &currentCalendar) const
{
    return NewTaskDefaults::fields(m_config->newTaskPreferences(), currentCalendar,
                                   m_store->calendars(), QDateTime::currentDateTime());
}

QVariantMap Session::sharedTextFields(const QString &text) const
{
    const QString body = SharedText::body(text);
    if (body.isEmpty())
        return QVariantMap();

    const QString name = SharedText::firstLine(body);
    QVariantMap fields;
    fields.insert(QStringLiteral("summary"), name);
    // Text of one line is written down once: the name already holds all of it.
    if (name != body)
        fields.insert(QStringLiteral("description"), body);
    return fields;
}

QVariantMap Session::sharedLinkFields(const QString &url, const QString &linkTitle) const
{
    const QString address = SharedText::address(url);
    if (address.isEmpty())
        return QVariantMap();

    // Named by whatever the sender was showing it under, and by the address
    // itself when the sender named nothing, since a task needs a name to be
    // saved at all. The notes are left for the writer.
    const QString name = Ics::singleLine(SharedText::body(linkTitle));
    QVariantMap fields;
    fields.insert(QStringLiteral("summary"), name.isEmpty() ? address : name);
    fields.insert(QStringLiteral("url"), address);
    return fields;
}

QVariantList Session::subtasks(const QString &parentUid) const
{
    QVariantList out;
    const QVector<LocalTask> children = m_store->children(parentUid);
    for (const LocalTask &child : children) {
        // A subtask row draws a toggle, which the detail page itself has no
        // property for because it works the state out from the percentage, and
        // drops it altogether once the task is cancelled.
        QVariantMap fields = taskFields(child.href);
        fields.insert(QStringLiteral("done"), Ics::isCompleted(child.status));
        fields.insert(QStringLiteral("cancelled"), Ics::isCancelled(child.status));
        out.append(fields);
    }
    return out;
}

// How many tasks a delete would take with it, the parent included.
int Session::subtreeSize(const QString &href) const
{
    return m_store->descendants(href).size() + 1;
}
