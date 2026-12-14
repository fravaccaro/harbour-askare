#include <QtTest>

#include <QElapsedTimer>
#include <QHostAddress>
#include <QScopedPointer>
#include <QTcpServer>
#include <QTcpSocket>

#include "httpclient.h"

namespace {

// A server on the loopback that takes a request and either answers it or keeps
// it. Nothing about the app is involved: a request in flight is the one thing
// an account being left has to let go of.
class LocalServer
{
public:
    LocalServer()
    {
        m_server.listen(QHostAddress::LocalHost, 0);
    }

    bool isListening() const
    {
        return m_server.isListening();
    }

    quint16 port() const
    {
        return m_server.serverPort();
    }

    bool hasRequest() const
    {
        return m_server.hasPendingConnections();
    }

    // The request is read to its empty line, so the reply is known to be
    // travelling rather than still being written.
    QTcpSocket *takeRequest()
    {
        m_socket.reset(m_server.nextPendingConnection());
        QElapsedTimer waited;
        waited.start();
        while (!m_socket->canReadLine() && waited.elapsed() < 2000)
            m_socket->waitForReadyRead(50);
        while (m_socket->canReadLine()) {
            if (m_socket->readLine().trimmed().isEmpty())
                break;
        }
        return m_socket.data();
    }

private:
    QTcpServer m_server;
    QScopedPointer<QTcpSocket> m_socket;
};

}

class TestHttp : public QObject
{
    Q_OBJECT

private slots:
    void answersWhatItIsAsked();
    void abandonDropsWhatIsTravelling();
    void abandonCutsTheRequestOff();
};

// The ordinary answer, so the tests below are about abandoning a client that
// works rather than one that was never able to answer.
void TestHttp::answersWhatItIsAsked()
{
    LocalServer server;
    QVERIFY(server.isListening());

    HttpClient client;
    QSignalSpy finished(&client, &HttpClient::finished);
    QSignalSpy failed(&client, &HttpClient::failed);

    client.send("GET", QUrl(QStringLiteral("http://127.0.0.1:%1/notes")
                            .arg(server.port())));

    QTRY_VERIFY(server.hasRequest());
    QTcpSocket *socket = server.takeRequest();
    QVERIFY(socket);
    socket->write("HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\nok");
    socket->flush();

    QTRY_COMPARE(finished.count(), 1);
    QCOMPARE(finished.first().at(0).toInt(), 200);
    QCOMPARE(finished.first().at(1).toByteArray(), QByteArray("ok"));
    QVERIFY(failed.isEmpty());
}

// What a signed-out account does with the request it no longer wants: the
// answer is dropped rather than reported, so nothing can be written into a
// store emptied for the account that comes next.
void TestHttp::abandonDropsWhatIsTravelling()
{
    LocalServer server;
    QVERIFY(server.isListening());

    HttpClient client;
    QSignalSpy finished(&client, &HttpClient::finished);
    QSignalSpy failed(&client, &HttpClient::failed);

    client.send("GET", QUrl(QStringLiteral("http://127.0.0.1:%1/notes")
                            .arg(server.port())));
    QTRY_VERIFY(server.hasRequest());
    QTcpSocket *socket = server.takeRequest();
    QVERIFY(socket);

    client.abandon();
    // A server that answers anyway finds nobody listening.
    socket->write("HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\nok");
    socket->flush();
    QTest::qWait(200);

    QVERIFY(finished.isEmpty());
    QVERIFY(failed.isEmpty());
}

// Cut, not merely ignored: leaving the request travelling would keep the
// connection, and the account's credentials with it, open for as long as the
// server cared to hold them.
void TestHttp::abandonCutsTheRequestOff()
{
    LocalServer server;
    QVERIFY(server.isListening());

    HttpClient client;
    client.send("GET", QUrl(QStringLiteral("http://127.0.0.1:%1/notes")
                            .arg(server.port())));
    QTRY_VERIFY(server.hasRequest());
    QTcpSocket *socket = server.takeRequest();
    QVERIFY(socket);
    QCOMPARE(socket->state(), QAbstractSocket::ConnectedState);

    client.abandon();

    QTRY_COMPARE(socket->state(), QAbstractSocket::UnconnectedState);
}

QTEST_GUILESS_MAIN(TestHttp)

#include "tst_http.moc"
