#ifndef ASKARE_URL_H
#define ASKARE_URL_H

#include <QString>
#include <QUrl>

namespace Url {

QString normalizeServer(const QString &input);
QUrl join(const QUrl &base, const QString &href);
QString serverBase(const QUrl &url);
QString pathWithSlash(const QString &path);
// Where a task of this uid lives inside a collection.
QString taskHref(const QString &calendarHref, const QString &uid);
// The collection an href sits in, trailing slash kept, which is the list a
// task is read from and written to.
QString calendarOf(const QString &href);

}

#endif
