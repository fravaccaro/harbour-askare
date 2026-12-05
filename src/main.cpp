#ifdef QT_QML_DEBUG
#include <QtQuick>
#endif

#include <QDBusConnection>
#include <QGuiApplication>
#include <QLocale>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickView>
#include <QScopedPointer>
#include <QTranslator>

#include <sailfishapp.h>

#include "askare/calendarmodel.h"
#include "askare/config.h"
#include "askare/notificationhints.h"
#include "askare/reminders.h"
#include "askare/session.h"
#include "askare/smartlistmodel.h"
#include "askare/store.h"
#include "askare/taskmodel.h"

int main(int argc, char *argv[])
{
    QScopedPointer<QGuiApplication> app(SailfishApp::application(argc, argv));
    app->setOrganizationName(QStringLiteral("org.frapps"));
    app->setOrganizationDomain(QStringLiteral("frapps.org"));
    app->setApplicationName(QStringLiteral("harbour-askare"));
    app->setApplicationVersion(QStringLiteral(APP_VERSION));

    QScopedPointer<QTranslator> translator(new QTranslator);
    if (translator->load(QLocale(), QStringLiteral("harbour-askare"), QStringLiteral("-"),
                         SailfishApp::pathTo(QStringLiteral("translations")).toLocalFile())) {
        app->installTranslator(translator.data());
    }

    Config config;
    Store store;
    CalendarModel calendars(&store);
    TaskModel tasks(&store);
    SmartListModel smartLists(&config, &tasks, &store);
    Session session(&config, &store, &calendars, &tasks, &smartLists);
    Reminders reminders(&store);
    NotificationHints notificationHints;

    QScopedPointer<QQuickView> view(SailfishApp::createView());

    // The Opal modules are shipped with the application rather than installed
    // system-wide, so the engine has to be told where to look for them.
    view->engine()->addImportPath(SailfishApp::pathTo(QStringLiteral("qml/modules")).toString());

    QQmlContext *context = view->rootContext();
    context->setContextProperty(QStringLiteral("Askare"), &session);
    context->setContextProperty(QStringLiteral("Calendars"), &calendars);
    context->setContextProperty(QStringLiteral("Tasks"), &tasks);
    context->setContextProperty(QStringLiteral("SmartLists"), &smartLists);
    context->setContextProperty(QStringLiteral("Reminders"), &reminders);
    context->setContextProperty(QStringLiteral("NotificationHints"), &notificationHints);

    view->setSource(SailfishApp::pathTo(QStringLiteral("qml/harbour-askare.qml")));
    view->show();

    // The name a share and a tapped reminder are delivered to, which is the
    // organisation and application names of the desktop file joined by a dot.
    // It is claimed here rather than from QML, and only once the window has
    // loaded, so that the objects QML puts on the bus are in place before
    // anything can call them. The Share documentation asks for exactly this.
    QDBusConnection::sessionBus().registerService(QStringLiteral("org.frapps.harbour-askare"));

    return app->exec();
}
