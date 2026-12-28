#include "config.h"

#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QStringList>

#include "url.h"

namespace {

QString settingsFilePath()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    QDir().mkpath(dir);
    return dir + QStringLiteral("/settings.conf");
}

// A filter set is written as one JSON line, which an ini file carries whole
// where a nested QVariantMap would arrive back as an unreadable blob.
QString filtersToText(const QVariantMap &filters)
{
    const QJsonDocument document(QJsonObject::fromVariantMap(filters));
    return QString::fromUtf8(document.toJson(QJsonDocument::Compact));
}

QVariantMap filtersFromText(const QString &text)
{
    return QJsonDocument::fromJson(text.toUtf8()).object().toVariantMap();
}

QString smartListGroup(int id)
{
    return QStringLiteral("smartLists/") + QString::number(id);
}

}

Config::Config(QObject *parent)
    : QObject(parent)
    , m_settings(settingsFilePath(), QSettings::IniFormat)
    , m_ignoreSslErrors(false)
    , m_syncOnStart(true)
    , m_syncInterval(0)
    , m_syncAfterPush(true)
    , m_showCompleted(true)
    , m_showCancelled(false)
    , m_sortKey(QStringLiteral("due"))
    , m_sortOrder(QStringLiteral("asc"))
    , m_ready(false)
{
    m_serverUrl = m_settings.value(QStringLiteral("server/url")).toString();
    m_username = m_settings.value(QStringLiteral("server/username")).toString();
    m_ignoreSslErrors = m_settings.value(QStringLiteral("server/ignoreSslErrors"), false).toBool();
    m_syncOnStart = m_settings.value(QStringLiteral("sync/onStart"), true).toBool();
    m_syncInterval = m_settings.value(QStringLiteral("sync/intervalMinutes"), 0).toInt();
    m_syncAfterPush = m_settings.value(QStringLiteral("sync/afterPush"), true).toBool();
    m_showCompleted = m_settings.value(QStringLiteral("lists/showCompleted"), true).toBool();
    m_showCancelled = m_settings.value(QStringLiteral("lists/showCancelled"), false).toBool();
    const QString sortKey = m_settings.value(QStringLiteral("lists/sortKey")).toString();
    m_sortKey = (sortKey == QLatin1String("start") || sortKey == QLatin1String("priority")
                 || sortKey == QLatin1String("name")) ? sortKey : QStringLiteral("due");
    m_sortOrder = m_settings.value(QStringLiteral("lists/sortOrder")).toString()
            == QLatin1String("desc") ? QStringLiteral("desc") : QStringLiteral("asc");
    m_defaultList = m_settings.value(QStringLiteral("lists/defaultList")).toString();
    loadNewTaskPreferences();
    loadSmartLists();
    connect(&m_secrets, &SecretsStore::loaded, this, &Config::applyStoredPassword);
    connect(&m_secrets, &SecretsStore::failed, this, [this](const QString &error) {
        m_secretsError = error;
        emit secretsErrorChanged();
    });
    m_secrets.load();
}

bool Config::isConfigured() const
{
    return !m_serverUrl.isEmpty() && !m_username.isEmpty() && !m_password.isEmpty();
}

void Config::reloadSecrets()
{
    if (!m_secretsError.isEmpty()) {
        m_secretsError.clear();
        emit secretsErrorChanged();
    }
    m_secrets.load();
}

void Config::applyStoredPassword(const QString &password)
{
    const bool wasConfigured = isConfigured();
    m_password = password;
    emit passwordChanged();
    if (wasConfigured != isConfigured())
        emit configuredChanged();
    m_ready = true;
    emit readyChanged();
}

void Config::store(const QString &key, const QVariant &value)
{
    m_settings.setValue(key, value);
    m_settings.sync();
}

void Config::setServerUrl(const QString &url)
{
    const QString normalized = Url::normalizeServer(url);
    if (normalized == m_serverUrl)
        return;

    const bool wasConfigured = isConfigured();
    m_serverUrl = normalized;
    store(QStringLiteral("server/url"), m_serverUrl);
    emit serverUrlChanged();
    if (wasConfigured != isConfigured())
        emit configuredChanged();
}

void Config::setUsername(const QString &username)
{
    if (username == m_username)
        return;

    const bool wasConfigured = isConfigured();
    m_username = username;
    store(QStringLiteral("server/username"), m_username);
    emit usernameChanged();
    if (wasConfigured != isConfigured())
        emit configuredChanged();
}

void Config::setPassword(const QString &password)
{
    if (password == m_password)
        return;

    const bool wasConfigured = isConfigured();
    m_password = password;
    if (m_password.isEmpty())
        m_secrets.remove();
    else
        m_secrets.save(m_password);
    emit passwordChanged();
    if (wasConfigured != isConfigured())
        emit configuredChanged();
}

void Config::setIgnoreSslErrors(bool ignore)
{
    if (ignore == m_ignoreSslErrors)
        return;

    m_ignoreSslErrors = ignore;
    store(QStringLiteral("server/ignoreSslErrors"), m_ignoreSslErrors);
    emit ignoreSslErrorsChanged();
}

void Config::setSyncOnStart(bool enabled)
{
    if (enabled == m_syncOnStart)
        return;

    m_syncOnStart = enabled;
    store(QStringLiteral("sync/onStart"), m_syncOnStart);
    emit syncOnStartChanged();
}

void Config::setSyncInterval(int minutes)
{
    const int safe = minutes < 0 ? 0 : minutes;
    if (safe == m_syncInterval)
        return;

    m_syncInterval = safe;
    store(QStringLiteral("sync/intervalMinutes"), m_syncInterval);
    emit syncIntervalChanged();
}

void Config::setSyncAfterPush(bool enabled)
{
    if (enabled == m_syncAfterPush)
        return;

    m_syncAfterPush = enabled;
    store(QStringLiteral("sync/afterPush"), m_syncAfterPush);
    emit syncAfterPushChanged();
}

void Config::setShowCompleted(bool show)
{
    if (show == m_showCompleted)
        return;

    m_showCompleted = show;
    store(QStringLiteral("lists/showCompleted"), m_showCompleted);
    emit showCompletedChanged();
}

void Config::setShowCancelled(bool show)
{
    if (show == m_showCancelled)
        return;

    m_showCancelled = show;
    store(QStringLiteral("lists/showCancelled"), m_showCancelled);
    emit showCancelledChanged();
}

void Config::setSortKey(const QString &key)
{
    const QString next = (key == QLatin1String("start") || key == QLatin1String("priority")
                          || key == QLatin1String("name")) ? key : QStringLiteral("due");
    if (next == m_sortKey)
        return;

    m_sortKey = next;
    store(QStringLiteral("lists/sortKey"), m_sortKey);
    emit sortKeyChanged();
}

void Config::setSortOrder(const QString &order)
{
    const QString next = order == QLatin1String("desc") ? QStringLiteral("desc")
                                                       : QStringLiteral("asc");
    if (next == m_sortOrder)
        return;

    m_sortOrder = next;
    store(QStringLiteral("lists/sortOrder"), m_sortOrder);
    emit sortOrderChanged();
}

// The value is a view the session knows how to open rather than a setting it
// validates here: one naming a list the device no longer has falls back to All
// when it is applied.
void Config::setDefaultList(const QString &view)
{
    if (view == m_defaultList)
        return;

    m_defaultList = view;
    store(QStringLiteral("lists/defaultList"), m_defaultList);
    emit defaultListChanged();
}

// Read through the same checks the setters make, since the file can be edited by
// hand.
void Config::loadNewTaskPreferences()
{
    const NewTaskDefaults::Preferences untouched;
    m_newTask.list = m_settings.value(QStringLiteral("newTask/list")).toString();
    m_newTask.due = NewTaskDefaults::validDue(
                m_settings.value(QStringLiteral("newTask/due")).toString());
    m_newTask.time = NewTaskDefaults::validTime(
                m_settings.value(QStringLiteral("newTask/time"), untouched.time).toString());
    m_newTask.reminder = NewTaskDefaults::validReminder(
                m_settings.value(QStringLiteral("newTask/reminder"),
                                 untouched.reminder).toInt());
}

// Not checked here, as the default list is not: one naming a list the server no
// longer has gives way to the list on show when a task is made.
void Config::setNewTaskList(const QString &href)
{
    if (href == m_newTask.list)
        return;

    m_newTask.list = href;
    store(QStringLiteral("newTask/list"), m_newTask.list);
    emit newTaskListChanged();
}

void Config::setNewTaskDue(const QString &due)
{
    const QString next = NewTaskDefaults::validDue(due);
    if (next == m_newTask.due)
        return;

    m_newTask.due = next;
    store(QStringLiteral("newTask/due"), m_newTask.due);
    emit newTaskDueChanged();
}

void Config::setNewTaskTime(const QString &time)
{
    const QString next = NewTaskDefaults::validTime(time);
    if (next == m_newTask.time)
        return;

    m_newTask.time = next;
    store(QStringLiteral("newTask/time"), m_newTask.time);
    emit newTaskTimeChanged();
}

void Config::setNewTaskReminder(int minutes)
{
    const int next = NewTaskDefaults::validReminder(minutes);
    if (next == m_newTask.reminder)
        return;

    m_newTask.reminder = next;
    store(QStringLiteral("newTask/reminder"), m_newTask.reminder);
    emit newTaskReminderChanged();
}

void Config::loadSmartLists()
{
    m_smartLists.clear();
    const QStringList ids = m_settings.value(QStringLiteral("smartLists/ids")).toStringList();
    for (int i = 0; i < ids.size(); ++i) {
        const QString group = smartListGroup(ids.at(i).toInt()) + QLatin1Char('/');
        QVariantMap entry;
        entry.insert(QStringLiteral("id"), ids.at(i).toInt());
        entry.insert(QStringLiteral("name"),
                     m_settings.value(group + QStringLiteral("name")).toString());
        entry.insert(QStringLiteral("filters"),
                     filtersFromText(m_settings.value(group + QStringLiteral("filters")).toString()));
        m_smartLists.append(entry);
    }
}

void Config::storeSmartLists()
{
    QStringList ids;
    for (int i = 0; i < m_smartLists.size(); ++i) {
        const QVariantMap entry = m_smartLists.at(i).toMap();
        const int id = entry.value(QStringLiteral("id")).toInt();
        const QString group = smartListGroup(id) + QLatin1Char('/');
        ids.append(QString::number(id));
        m_settings.setValue(group + QStringLiteral("name"),
                            entry.value(QStringLiteral("name")).toString());
        m_settings.setValue(group + QStringLiteral("filters"),
                            filtersToText(entry.value(QStringLiteral("filters")).toMap()));
    }
    m_settings.setValue(QStringLiteral("smartLists/ids"), ids);
    m_settings.sync();
}

int Config::indexOfSmartList(int id) const
{
    for (int i = 0; i < m_smartLists.size(); ++i) {
        if (m_smartLists.at(i).toMap().value(QStringLiteral("id")).toInt() == id)
            return i;
    }
    return -1;
}

// Ids are never reused, so a page still holding a deleted one finds nothing
// rather than the set that took its place.
int Config::unusedSmartListId() const
{
    int highest = 0;
    for (int i = 0; i < m_smartLists.size(); ++i)
        highest = qMax(highest, m_smartLists.at(i).toMap().value(QStringLiteral("id")).toInt());
    return highest + 1;
}

int Config::addSmartList(const QString &name, const QVariantMap &filters)
{
    const int id = unusedSmartListId();
    QVariantMap entry;
    entry.insert(QStringLiteral("id"), id);
    entry.insert(QStringLiteral("name"), name);
    entry.insert(QStringLiteral("filters"), filters);
    m_smartLists.append(entry);
    storeSmartLists();
    emit smartListsChanged();
    return id;
}

void Config::removeSmartList(int id)
{
    const int index = indexOfSmartList(id);
    if (index < 0)
        return;

    m_smartLists.removeAt(index);
    // The group goes as well, or its name and filters would be read back the
    // next time an id climbed to the same number.
    m_settings.remove(smartListGroup(id));
    storeSmartLists();
    emit smartListsChanged();
}

void Config::setSmartListFilters(int id, const QVariantMap &filters)
{
    const int index = indexOfSmartList(id);
    if (index < 0)
        return;

    QVariantMap entry = m_smartLists.at(index).toMap();
    if (entry.value(QStringLiteral("filters")).toMap() == filters)
        return;

    entry.insert(QStringLiteral("filters"), filters);
    m_smartLists[index] = entry;
    storeSmartLists();
    emit smartListsChanged();
}

QVariantMap Config::smartListFilters(int id) const
{
    const int index = indexOfSmartList(id);
    if (index < 0)
        return QVariantMap();
    return m_smartLists.at(index).toMap().value(QStringLiteral("filters")).toMap();
}

QString Config::smartListName(int id) const
{
    const int index = indexOfSmartList(id);
    if (index < 0)
        return QString();
    return m_smartLists.at(index).toMap().value(QStringLiteral("name")).toString();
}

void Config::clearCredentials()
{
    setPassword(QString());
    setUsername(QString());
}

QString Config::normalizeServerUrl(const QString &input)
{
    return Url::normalizeServer(input);
}
