// SPDX-License-Identifier: GPL-3.0-or-later
#include "WanMonitor.h"

#include <QNetworkReply>
#include <QRegularExpression>
#include <QTcpSocket>
#include <QtTest>

class WanMonitorTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void reportConnectionChangesFromRouterEvents()
    {
        QTcpServer router;
        QVERIFY(router.listen(QHostAddress::LocalHost));
        QUrl callback;
        connect(&router, &QTcpServer::newConnection, this, [&] {
            auto *socket = router.nextPendingConnection();
            connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
            connect(socket, &QTcpSocket::readyRead, this, [&, socket] {
                const QByteArray request = socket->peek(65536);
                if (!request.contains("\r\n\r\n"))
                    return;
                if (request.startsWith("SUBSCRIBE ")) {
                    const auto match = QRegularExpression(QStringLiteral("(?im)^CALLBACK: <([^>]+)>"))
                                           .match(QString::fromLatin1(request));
                    callback = QUrl(match.captured(1));
                    socket->write("HTTP/1.1 200 OK\r\nSID: uuid:test-wan\r\nTIMEOUT: Second-180\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
                } else {
                    const QByteArray body = "<response><NewConnectionStatus>Connected</NewConnectionStatus></response>";
                    socket->write(QByteArray("HTTP/1.1 200 OK\r\nContent-Length: ") + QByteArray::number(body.size())
                                  + "\r\nConnection: close\r\n\r\n" + body);
                }
                socket->readAll();
                socket->disconnectFromHost();
            });
        });
        WanMonitor monitor(QStringLiteral("127.0.0.1"), router.serverPort());
        QTRY_COMPARE_WITH_TIMEOUT(monitor.state(), 1, 2000);
        QTRY_VERIFY_WITH_TIMEOUT(callback.isValid(), 2000);
        QNetworkAccessManager sender;
        QNetworkRequest request(callback);
        request.setRawHeader("SID", "uuid:test-wan");
        request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("text/xml"));
        const QByteArray event = "<e:propertyset xmlns:e=\"urn:schemas-upnp-org:event-1-0\"><e:property>"
                                 "<ConnectionStatus>Disconnected</ConnectionStatus></e:property></e:propertyset>";
        auto *reply = sender.sendCustomRequest(request, "NOTIFY", event);
        QTRY_COMPARE_WITH_TIMEOUT(monitor.state(), 0, 1000);
        QTRY_VERIFY_WITH_TIMEOUT(reply->isFinished(), 1000);
        QCOMPARE(reply->error(), QNetworkReply::NoError);
        reply->deleteLater();
    }
};

QTEST_GUILESS_MAIN(WanMonitorTest)
#include "WanMonitorTest.moc"
