#ifndef ASKARE_NOTIFICATIONHINTS_H
#define ASKARE_NOTIFICATIONHINTS_H

#include <QObject>
#include <QString>
#include <QVariant>

#include <nemonotifications-qt5/notification.h>

// Sets a lipstick hint, such as "x-nemo-display-on", on a QML Notification.
// Notification::setHintValue() is not invokable from QML, and without those
// hints a notice of no category neither turns the display on nor shows on the
// lock screen: it only lands in the events view.
class NotificationHints : public QObject
{
    Q_OBJECT

public:
    explicit NotificationHints(QObject *parent = nullptr)
        : QObject(parent)
    {
    }

    Q_INVOKABLE bool set(QObject *notification, const QString &hint, const QVariant &value) const
    {
        Notification *target = qobject_cast<Notification *>(notification);
        if (!target)
            return false;
        target->setHintValue(hint, value);
        return true;
    }
};

#endif // ASKARE_NOTIFICATIONHINTS_H
