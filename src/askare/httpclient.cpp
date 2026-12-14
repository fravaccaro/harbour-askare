#include "httpclient.h"

#include <QBuffer>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSslError>
#include <QTimer>

namespace {

// Qt 5.6 has no transfer timeout of its own, and a reply that never arrives
// would leave the session busy for good, refusing every later sync. The
// watchdog is reset by every byte that moves, so a slow answer is left alone
// and only a stalled one is cut off.
const int StallTimeoutMs = 30000;

QString networkError(QNetworkReply *reply)
{
    switch (reply->error()) {
    case QNetworkReply::HostNotFoundError:
        return QObject::tr("The host was not found.");
    case QNetworkReply::ConnectionRefusedError:
        return QObject::tr("The server refused the connection.");
    case QNetworkReply::SslHandshakeFailedError:
        return QObject::tr("The certificate of the server was not accepted.");
    case QNetworkReply::TimeoutError:
    case QNetworkReply::TemporaryNetworkFailureError:
    case QNetworkReply::NetworkSessionFailedError:
        return QObject::tr("The network did not answer.");
    // Nothing else in the app aborts a reply, so a cancelled one is the
    // watchdog below having given up on a request that stopped moving.
    case QNetworkReply::OperationCanceledError:
        return QObject::tr("The server stopped answering.");
    default:
        return reply->errorString();
    }
}

}

HttpClient::HttpClient(QObject *parent)
    : QObject(parent)
    , m_userAgent(QStringLiteral("Askare"))
    , m_ignoreSsl(false)
{
}

void HttpClient::setUserAgent(const QString &agent)
{
    m_userAgent = agent;
}

void HttpClient::setBasicAuth(const QString &user, const QString &password)
{
    m_user = user;
    m_password = password;
}

void HttpClient::setIgnoreSslErrors(bool ignore)
{
    m_ignoreSsl = ignore;
}

void HttpClient::applyAuth(QNetworkRequest *request) const
{
    if (m_user.isEmpty())
        return;

    const QByteArray token = (m_user + QLatin1Char(':') + m_password).toUtf8().toBase64();
    request->setRawHeader("Authorization", "Basic " + token);
}

void HttpClient::send(const QByteArray &method, const QUrl &url,
                      const QByteArray &body, const Headers &headers)
{
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader, m_userAgent);
    applyAuth(&request);
    for (int i = 0; i < headers.size(); ++i) {
        request.setRawHeader(headers.at(i).first, headers.at(i).second);
        if (headers.at(i).first.toLower() == "content-type") {
            request.setHeader(QNetworkRequest::ContentTypeHeader,
                              QString::fromUtf8(headers.at(i).second));
        }
    }

    QNetworkReply *reply = 0;
    if (method == "PUT") {
        reply = m_manager.put(request, body);
    } else if (method == "DELETE") {
        reply = m_manager.deleteResource(request);
    } else {
        QBuffer *buffer = new QBuffer;
        buffer->setData(body);
        buffer->open(QIODevice::ReadOnly);
        reply = m_manager.sendCustomRequest(request, method, buffer);
        buffer->setParent(reply);
    }
    reply->setProperty("requestUrl", url);
    m_replies.append(reply);
    connect(reply, &QNetworkReply::finished, this, &HttpClient::onFinished);
    watchForStall(reply);
    if (m_ignoreSsl) {
        connect(reply, &QNetworkReply::sslErrors, this, [reply](const QList<QSslError> &) {
            reply->ignoreSslErrors();
        });
    }
}

void HttpClient::abandon()
{
    const QVector<QNetworkReply *> replies = m_replies;
    m_replies.clear();
    for (int i = 0; i < replies.size(); ++i) {
        QNetworkReply *reply = replies.at(i);
        // Cut first: aborting makes the reply finish, and this is the one
        // answer nobody is waiting for.
        disconnect(reply, nullptr, this, nullptr);
        reply->abort();
        reply->deleteLater();
    }
}

// The watchdog belongs to the reply, so it is taken down with it.
void HttpClient::watchForStall(QNetworkReply *reply)
{
    QTimer *watchdog = new QTimer(reply);
    watchdog->setSingleShot(true);
    watchdog->setInterval(StallTimeoutMs);
    connect(watchdog, &QTimer::timeout, reply, &QNetworkReply::abort);
    connect(reply, &QNetworkReply::finished, watchdog, &QTimer::stop);
    // A byte in either direction means the request is alive after all.
    connect(reply, &QNetworkReply::downloadProgress, watchdog, [watchdog]() {
        watchdog->start();
    });
    connect(reply, &QNetworkReply::uploadProgress, watchdog, [watchdog]() {
        watchdog->start();
    });
    watchdog->start();
}

void HttpClient::onFinished()
{
    QNetworkReply *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply)
        return;

    m_replies.removeAll(reply);
    reply->deleteLater();
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (reply->error() != QNetworkReply::NoError && status == 0) {
        emit failed(networkError(reply));
        return;
    }

    emit finished(status, reply->readAll(),
                  QString::fromLatin1(reply->rawHeader("ETag")),
                  reply->property("requestUrl").toUrl());
}
