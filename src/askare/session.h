#ifndef ASKARE_SESSION_H
#define ASKARE_SESSION_H

#include <QObject>
#include <QPair>
#include <QSet>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>

#include "config.h"
#include "davclient.h"
#include "ics.h"
#include "loginflow.h"
#include "store.h"
#include "types.h"

class CalendarModel;
class SmartListModel;
class TaskModel;

class Session : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool ready READ isReady NOTIFY readyChanged)
    Q_PROPERTY(bool configured READ isConfigured NOTIFY configuredChanged)
    Q_PROPERTY(bool busy READ isBusy NOTIFY busyChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)
    Q_PROPERTY(QString secretsError READ secretsError NOTIFY secretsErrorChanged)
    Q_PROPERTY(QString loginUrl READ loginUrl NOTIFY loginUrlChanged)
    Q_PROPERTY(QString serverUrl READ serverUrl NOTIFY serverUrlChanged)
    Q_PROPERTY(QString username READ username NOTIFY usernameChanged)
    Q_PROPERTY(bool ignoreSslErrors READ ignoreSslErrors WRITE setIgnoreSslErrors
               NOTIFY ignoreSslErrorsChanged)
    Q_PROPERTY(bool syncOnStart READ syncOnStart WRITE setSyncOnStart NOTIFY syncOnStartChanged)
    Q_PROPERTY(int syncInterval READ syncInterval WRITE setSyncInterval
               NOTIFY syncIntervalChanged)
    Q_PROPERTY(bool syncAfterPush READ syncAfterPush WRITE setSyncAfterPush
               NOTIFY syncAfterPushChanged)
    Q_PROPERTY(bool showCompletedTasks READ showCompletedTasks WRITE setShowCompletedTasks
               NOTIFY showCompletedTasksChanged)
    Q_PROPERTY(bool showCancelledTasks READ showCancelledTasks WRITE setShowCancelledTasks
               NOTIFY showCancelledTasksChanged)
    Q_PROPERTY(QString sortKey READ sortKey WRITE setSortKey NOTIFY sortKeyChanged)
    Q_PROPERTY(QString sortOrder READ sortOrder WRITE setSortOrder NOTIFY sortOrderChanged)
    Q_PROPERTY(QString defaultList READ defaultList WRITE setDefaultList
               NOTIFY defaultListChanged)
    Q_PROPERTY(QString newTaskList READ newTaskList WRITE setNewTaskList
               NOTIFY newTaskListChanged)
    Q_PROPERTY(QString newTaskDue READ newTaskDue WRITE setNewTaskDue NOTIFY newTaskDueChanged)
    Q_PROPERTY(QString newTaskTime READ newTaskTime WRITE setNewTaskTime
               NOTIFY newTaskTimeChanged)
    Q_PROPERTY(int newTaskReminder READ newTaskReminder WRITE setNewTaskReminder
               NOTIFY newTaskReminderChanged)
    Q_PROPERTY(int openCount READ openCount NOTIFY coverChanged)
    Q_PROPERTY(int currentCount READ currentCount NOTIFY coverChanged)
    Q_PROPERTY(int todayCount READ todayCount NOTIFY coverChanged)
    Q_PROPERTY(int importantCount READ importantCount NOTIFY coverChanged)
    Q_PROPERTY(int completedCount READ completedCount NOTIFY coverChanged)
    Q_PROPERTY(QString nextDueSummary READ nextDueSummary NOTIFY coverChanged)
    // One entry per tag in use, as { name, count }, for the lists page.
    Q_PROPERTY(QVariantList tags READ tags NOTIFY coverChanged)
    Q_PROPERTY(int conflictCount READ conflictCount NOTIFY conflictsChanged)
    // How many tasks here still owe the server a change or a delete. It is
    // what the page before signing out counts, since leaving empties the copy
    // of the lists the phone holds.
    Q_PROPERTY(int owedCount READ owedCount NOTIFY tasksChanged)

public:
    explicit Session(Config *config, Store *store, CalendarModel *calendars,
                     TaskModel *tasks, SmartListModel *smartLists,
                     QObject *parent = nullptr);

    bool isReady() const;
    bool isConfigured() const;
    bool isBusy() const { return m_busy; }
    QString errorMessage() const { return m_error; }
    QString secretsError() const;
    QString loginUrl() const { return m_loginUrl; }
    QString serverUrl() const;
    QString username() const;
    bool ignoreSslErrors() const;
    bool syncOnStart() const;
    int syncInterval() const;
    bool syncAfterPush() const;
    bool showCompletedTasks() const;
    bool showCancelledTasks() const;
    QString sortKey() const;
    QString sortOrder() const;
    QString defaultList() const;
    QString newTaskList() const;
    QString newTaskDue() const;
    QString newTaskTime() const;
    int newTaskReminder() const;
    int openCount() const;
    int currentCount() const;
    int todayCount() const;
    int importantCount() const;
    int completedCount() const;
    QString nextDueSummary() const;
    QVariantList tags() const;
    int conflictCount() const { return m_conflicts.size(); }
    // How many tasks here still owe the server a change or a delete. Read
    // before an account is left, which empties them all.
    int owedCount() const;

    Q_INVOKABLE void startLogin(const QString &serverUrl);
    Q_INVOKABLE void cancelLogin();
    Q_INVOKABLE void logout();
    Q_INVOKABLE void reloadSecrets();
    Q_INVOKABLE void sync();
    // Takes the same keys taskFields() hands out, so the two stay symmetric,
    // and two an editor alone has to give: version, the one its text was read
    // at, and file, the resource it was read from. Left out, the write is made
    // from the row as it stands and takes the version the row carries now,
    // which is right for a tick, a mark done or a delete.
    // Answers whether the device kept it. False is a change that was refused
    // and has been said: nothing was offered to the server, and the editor's
    // text is the caller's to keep, the dialog having already been accepted.
    Q_INVOKABLE bool saveTask(const QVariantMap &fields);
    Q_INVOKABLE void deleteTask(const QString &href);
    Q_INVOKABLE void toggleDone(const QString &href);
    // Completes a task without flipping it open again.
    Q_INVOKABLE void markDone(const QString &href);
    // Stops a repeating task at the occurrence it has reached, leaving the
    // occurrences already completed in the file.
    Q_INVOKABLE void completeSeries(const QString &href);
    Q_INVOKABLE QString renderNotes(const QString &markdown) const;
    Q_INVOKABLE QVariantMap taskFields(const QString &href) const;
    // What a new task is filled in with, keyed as taskFields() is, for the list
    // on show: empty where the view names none. Asked for as the editor opens
    // rather than kept, since "today" and the hours still ahead of it move on
    // while the app runs.
    Q_INVOKABLE QVariantMap newTaskFields(const QString &currentCalendar) const;
    // What an editor takes as it opens: the version its text reads at and the
    // file that text was read from. A pull can replace the task while the
    // dialog is held, so the save it makes is composed over this file and
    // offered against this version, and a task that moved under it is refused
    // rather than written over. Both are empty for a task that is not here.
    Q_INVOKABLE QString versionOfTask(const QString &href) const;
    Q_INVOKABLE QString taskFile(const QString &href) const;
    // The plain repeat object the editor and its dialog use, as words. An empty
    // object, or one naming no frequency, is a task that does not repeat.
    Q_INVOKABLE QString repeatText(const QVariantMap &repeat) const;
    // The task another app's share makes, keyed as taskFields() is, so the
    // editor is opened with it the way an existing task is. Neither writes
    // anything: the task is the editor's to save, as one typed by hand is. An
    // empty answer means the share held nothing worth writing down.
    Q_INVOKABLE QVariantMap sharedTextFields(const QString &text) const;
    Q_INVOKABLE QVariantMap sharedLinkFields(const QString &url,
                                             const QString &linkTitle) const;
    Q_INVOKABLE QVariantList subtasks(const QString &parentUid) const;
    Q_INVOKABLE int subtreeSize(const QString &href) const;
    // One entry per task waiting to be settled, as { href, summary, differences },
    // where differences names only the fields the two versions disagree on.
    Q_INVOKABLE QVariantList conflicts() const;
    Q_INVOKABLE void resolveKeepMine(const QString &href);
    Q_INVOKABLE void resolveKeepTheirs(const QString &href);
    // Files the filters as a view of its own, under the name given.
    Q_INVOKABLE int saveSmartList(const QString &name, const QVariantMap &filters);
    // Rewrites what a saved set holds, under the name it was filed under. The
    // task list on show follows when it is that set.
    Q_INVOKABLE void updateSmartList(int id, const QVariantMap &filters);
    // Deleting the set now on show leaves the task list on All.
    Q_INVOKABLE void deleteSmartList(int id);

signals:
    void readyChanged();
    void configuredChanged();
    void busyChanged();
    void errorMessageChanged();
    void secretsErrorChanged();
    void loginUrlChanged();
    void serverUrlChanged();
    void usernameChanged();
    void ignoreSslErrorsChanged();
    // A word about the edit the user just made, apart from the error line a
    // sync is answered with: a change the device refused belongs to that edit.
    void notice(const QString &text);
    void syncOnStartChanged();
    void syncIntervalChanged();
    void syncAfterPushChanged();
    void showCompletedTasksChanged();
    void showCancelledTasksChanged();
    void sortKeyChanged();
    void sortOrderChanged();
    void defaultListChanged();
    void newTaskListChanged();
    void newTaskDueChanged();
    void newTaskTimeChanged();
    void newTaskReminderChanged();
    void coverChanged();
    void tasksChanged();
    void conflictsChanged();
    void loginUrlReady(const QString &url);
    void loginSucceeded();
    void loginFailed(const QString &error);
    // A task carried to another list keeps its uid but not its href, so a page
    // holding the old one can follow it.
    void taskMoved(const QString &oldHref, const QString &newHref);

public slots:
    void setIgnoreSslErrors(bool ignore);
    void setSyncOnStart(bool enabled);
    void setSyncInterval(int minutes);
    void setSyncAfterPush(bool enabled);
    void setShowCompletedTasks(bool show);
    void setShowCancelledTasks(bool show);
    void setSortKey(const QString &key);
    void setSortOrder(const QString &order);
    void setDefaultList(const QString &view);
    void setNewTaskList(const QString &href);
    void setNewTaskDue(const QString &due);
    void setNewTaskTime(const QString &time);
    void setNewTaskReminder(int minutes);

private:
    void setBusy(bool busy);
    void setError(const QString &error);
    // A write the device refused, said as it happens rather than left to be
    // found missing later.
    void reportUnwritable();
    // Binds the store to the account the settings name before anything is read
    // from the rows or offered to the server. What belonged to another account
    // is let go of there, and the state held about it is let go of here.
    void adoptAccount(const QString &server, const QString &user);
    // Lets go of everything held about the account on the other side: the
    // request in flight, what waited on it, the questions a refusal asked and
    // the listing that was being read. The store's rows are not touched, so
    // what is owed stays owed to the account it belongs to.
    void forgetServerState();
    void applyCredentials();
    void applySyncTimer();
    void applyShowCompleted();
    void applyShowCancelled();
    void applySort();
    // Opens the view the settings name as the default. Called as the app comes
    // up and whenever the choice is changed; never by a sync, which must leave
    // the view the user is on alone.
    void applyDefaultList();
    void applySmartListDefault(int id);
    void applyCalendarDefault(const QString &href);
    // Lets go of a view, a default or a new-task list naming a task list the
    // server no longer lists, as the list is read.
    void settleGoneCalendar(const QVector<CalendarInfo> &calendars);
    void syncIfStartupWanted();
    void reloadModels();
    bool dropTask(const LocalTask &task);
    // Carries the subtree over in one write, and answers whether the device
    // took it: what it refused is still where it was.
    bool moveSubtree(const QString &href, const QString &calendarHref);
    void fetchNextCalendar();
    // Announces what the pull dropped and found again elsewhere, once every
    // calendar has been read: a task that moved is a task whose page has to
    // move with it, and one that is nowhere is a task deleted elsewhere.
    void followGone();
    void pushNext();
    void finishSync();
    void pushDirty();
    void applyPercent(const QString &href, int percent);
    // Reloads the views when the date turns, so Today empties at midnight
    // rather than on the next sync.
    void applyDayTimer();
    void onDayTurned();
    void onLoginUrl(const QString &url);
    void onLoggedIn(const QString &server, const QString &user,
                    const QString &password);
    void onLoginFailed(const QString &error);
    void onPrincipal(const QString &href);
    void onHome(const QString &href);
    void onCalendars(const QVector<CalendarInfo> &calendars);
    void onTodos(const QVector<RemoteTask> &tasks);
    void onUploaded(const QString &href, const QString &etag);
    void onRemoved(const QString &href);
    void onDavFailed(const QString &error);
    void onConflicted(const QString &href);
    void onConfiguredChanged();
    void noteConflict(const RemoteTask &remote);
    // Settles the tasks the server refused and then did not list, the pull
    // being the only thing that can say a refused task is gone rather than
    // merely changed.
    void settleVanished(const QVector<RemoteTask> &seen);
    void restartVanished(const LocalTask &mine);
    int indexOfConflict(const QString &href) const;
    bool takeConflict(const QString &href, QPair<LocalTask, RemoteTask> *pair);
    QVector<LocalTask> withoutConflicts(const QVector<LocalTask> &tasks) const;
    QVariantMap conflictRow(const QPair<LocalTask, RemoteTask> &pair) const;
    QVariantList differencesBetween(const TodoFields &mine, const TodoFields &theirs) const;
    QString taskName(const QString &uid) const;

    Config *m_config;
    Store *m_store;
    CalendarModel *m_calendars;
    TaskModel *m_tasks;
    SmartListModel *m_smartLists;
    LoginFlow m_login;
    DavClient m_dav;
    QTimer m_syncTimer;
    QTimer m_dayTimer;
    QVector<CalendarInfo> m_pendingCalendars;
    QVector<LocalTask> m_pendingUploads;
    // Tasks a pull no longer found in their list, kept until it has read every
    // calendar: a task another client carried to another list is gone from one
    // and found under the same uid in another, and a page holding it follows.
    // Kept across a run that failed half-way, since the list it went to may not
    // have been read yet.
    QVector<LocalTask> m_gone;
    // The task the write now on the wire was built from. The answer is taken
    // against this rather than against the row, which the user may have
    // edited again while that answer was on its way.
    LocalTask m_inFlight;
    // Tasks changed here and on the server at once, each the edit made here
    // beside the version the server holds. Kept only while the app runs: one
    // closed before the question is answered meets the task on the next sync.
    QVector<QPair<LocalTask, RemoteTask> > m_conflicts;
    // Tasks the server refused for their version, held back until a pull says
    // what to make of them, so a refusal is never answered by sending again.
    QSet<QString> m_refused;
    QString m_currentCalendarHref;
    QString m_loginUrl;
    QString m_error;
    bool m_busy;
    // True while a run only uploads, so it can be followed by a full sync.
    bool m_pushOnly;
    // A refused write earns the run a pull, which is what finds the conflict.
    bool m_pullAfterConflict;
    // An edit made while a run was on the wire, owed a push once it ends.
    bool m_pushDeferred;
    int m_uploaded;
    bool m_syncedOnStart;
};

#endif
