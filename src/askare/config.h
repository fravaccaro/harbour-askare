#ifndef ASKARE_CONFIG_H
#define ASKARE_CONFIG_H

#include <QObject>
#include <QSettings>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

#include "newtaskdefaults.h"
#include "secretsstore.h"

class Config : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString serverUrl READ serverUrl WRITE setServerUrl NOTIFY serverUrlChanged)
    Q_PROPERTY(QString username READ username WRITE setUsername NOTIFY usernameChanged)
    Q_PROPERTY(bool ignoreSslErrors READ ignoreSslErrors WRITE setIgnoreSslErrors
               NOTIFY ignoreSslErrorsChanged)
    Q_PROPERTY(bool syncOnStart READ syncOnStart WRITE setSyncOnStart NOTIFY syncOnStartChanged)
    Q_PROPERTY(int syncInterval READ syncInterval WRITE setSyncInterval
               NOTIFY syncIntervalChanged)
    Q_PROPERTY(bool syncAfterPush READ syncAfterPush WRITE setSyncAfterPush
               NOTIFY syncAfterPushChanged)
    Q_PROPERTY(bool showCompleted READ showCompleted WRITE setShowCompleted
               NOTIFY showCompletedChanged)
    Q_PROPERTY(bool showCancelled READ showCancelled WRITE setShowCancelled
               NOTIFY showCancelledChanged)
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
    Q_PROPERTY(bool configured READ isConfigured NOTIFY configuredChanged)
    Q_PROPERTY(bool ready READ isReady NOTIFY readyChanged)
    Q_PROPERTY(QString secretsError READ secretsError NOTIFY secretsErrorChanged)

public:
    explicit Config(QObject *parent = nullptr);

    QString serverUrl() const { return m_serverUrl; }
    void setServerUrl(const QString &url);

    QString username() const { return m_username; }
    void setUsername(const QString &username);

    QString password() const { return m_password; }
    void setPassword(const QString &password);

    bool ignoreSslErrors() const { return m_ignoreSslErrors; }
    void setIgnoreSslErrors(bool ignore);

    bool syncOnStart() const { return m_syncOnStart; }
    void setSyncOnStart(bool enabled);

    // Minutes between automatic syncs; 0 turns the timer off.
    int syncInterval() const { return m_syncInterval; }
    void setSyncInterval(int minutes);

    bool syncAfterPush() const { return m_syncAfterPush; }
    void setSyncAfterPush(bool enabled);

    // Whether the mixed task views keep completed tasks in sight.
    bool showCompleted() const { return m_showCompleted; }
    void setShowCompleted(bool show);

    // The same for cancelled tasks, which stay out of sight unless asked for.
    bool showCancelled() const { return m_showCancelled; }
    void setShowCancelled(bool show);

    // The order normal task views use. A smart list may carry its own in the
    // filter set; this is the fallback.
    QString sortKey() const { return m_sortKey; }
    void setSortKey(const QString &key);
    QString sortOrder() const { return m_sortOrder; }
    void setSortOrder(const QString &order);

    // The view Askare opens on: empty for All, a built-in view's own name, a
    // saved search as "smart:<id>", or the href of a task list.
    QString defaultList() const { return m_defaultList; }
    void setDefaultList(const QString &view);

    // What a new task is filled in with: a list's href or empty for the one on
    // show, "today", "tomorrow" or empty for no due date, the time of day as
    // "HH:mm", and the minutes a reminder comes before it, -1 for none. The
    // time and the reminder are kept while no due date is asked for, and only
    // go unused. A value the settings cannot hold becomes the default.
    NewTaskDefaults::Preferences newTaskPreferences() const { return m_newTask; }
    QString newTaskList() const { return m_newTask.list; }
    void setNewTaskList(const QString &href);
    QString newTaskDue() const { return m_newTask.due; }
    void setNewTaskDue(const QString &due);
    QString newTaskTime() const { return m_newTask.time; }
    void setNewTaskTime(const QString &time);
    int newTaskReminder() const { return m_newTask.reminder; }
    void setNewTaskReminder(int minutes);

    // The saved search filter sets, each as { id, name, filters }, in the order
    // they were saved. They are a preference of this device, not server data,
    // so they outlive a sign-out the way the list settings above do.
    QVariantList smartLists() const { return m_smartLists; }
    // Answers the id the new set was filed under.
    int addSmartList(const QString &name, const QVariantMap &filters);
    void removeSmartList(int id);
    // Rewrites what the set holds, keeping the name it was filed under. An id
    // naming no set is ignored, as removeSmartList() ignores one.
    void setSmartListFilters(int id, const QVariantMap &filters);
    QVariantMap smartListFilters(int id) const;
    QString smartListName(int id) const;

    bool isConfigured() const;
    bool isReady() const { return m_ready; }
    QString secretsError() const { return m_secretsError; }

    Q_INVOKABLE void clearCredentials();
    Q_INVOKABLE void reloadSecrets();
    Q_INVOKABLE static QString normalizeServerUrl(const QString &input);

signals:
    void serverUrlChanged();
    void usernameChanged();
    void passwordChanged();
    void ignoreSslErrorsChanged();
    void syncOnStartChanged();
    void syncIntervalChanged();
    void syncAfterPushChanged();
    void showCompletedChanged();
    void showCancelledChanged();
    void sortKeyChanged();
    void sortOrderChanged();
    void defaultListChanged();
    void newTaskListChanged();
    void newTaskDueChanged();
    void newTaskTimeChanged();
    void newTaskReminderChanged();
    void smartListsChanged();
    void configuredChanged();
    void readyChanged();
    void secretsErrorChanged();

private:
    void store(const QString &key, const QVariant &value);
    void applyStoredPassword(const QString &password);
    void loadNewTaskPreferences();
    void loadSmartLists();
    void storeSmartLists();
    int indexOfSmartList(int id) const;
    int unusedSmartListId() const;

    QSettings m_settings;
    SecretsStore m_secrets;
    QString m_serverUrl;
    QString m_username;
    QString m_password;
    QString m_secretsError;
    QVariantList m_smartLists;
    bool m_ignoreSslErrors;
    bool m_syncOnStart;
    int m_syncInterval;
    bool m_syncAfterPush;
    bool m_showCompleted;
    bool m_showCancelled;
    QString m_sortKey;
    QString m_sortOrder;
    QString m_defaultList;
    NewTaskDefaults::Preferences m_newTask;
    bool m_ready;
};

#endif
