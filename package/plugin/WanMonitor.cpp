// SPDX-License-Identifier: GPL-3.0-or-later
#include "WanMonitor.h"

#include <QDomDocument>
#include <QDebug>
#include <QNetworkReply>
#include <QNetworkProxy>
#include <QNetworkRequest>
#include <QTcpSocket>
#include <QUuid>

using namespace Qt::StringLiterals;

WanMonitor::WanMonitor(const QString &host, int port, QObject *parent)
    : QObject(parent)
{
    m_url.setScheme(u"http"_s);
    m_url.setHost(host);
    m_url.setPort(port);
    m_url.setPath(u"/igdupnp/control/WANIPConn1"_s);
    m_network.setProxy(QNetworkProxy::NoProxy);
    m_callbackPath = "/" + QUuid::createUuid().toByteArray(QUuid::WithoutBraces);
    m_pollTimer.setInterval(5000);
    m_subscriptionTimer.setSingleShot(true);
    connect(&m_pollTimer, &QTimer::timeout, this, &WanMonitor::refresh);
    connect(&m_subscriptionTimer, &QTimer::timeout, this, &WanMonitor::subscribe);
    connect(&m_server, &QTcpServer::newConnection, this, &WanMonitor::acceptConnection);
    m_pollTimer.start();
    QTimer::singleShot(0, this, &WanMonitor::refresh);
    QTimer::singleShot(0, this, &WanMonitor::subscribe);
}

WanMonitor::~WanMonitor() = default;

QNetworkRequest WanMonitor::request() const
{
    QNetworkRequest req(m_url);
    req.setTransferTimeout(3000);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    return req;
}

void WanMonitor::refresh()
{
    if (m_polling)
        return;
    m_polling = true;
    auto req = request();
    req.setHeader(QNetworkRequest::ContentTypeHeader, u"text/xml; charset=utf-8"_s);
    req.setRawHeader("SOAPACTION", "\"urn:schemas-upnp-org:service:WANIPConnection:1#GetStatusInfo\"");
    auto *reply = m_network.post(req, QByteArrayLiteral("<s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\"><s:Body><u:GetStatusInfo xmlns:u=\"urn:schemas-upnp-org:service:WANIPConnection:1\"/></s:Body></s:Envelope>"));
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        m_polling = false;
        QDomDocument doc;
        QString status;
        if (reply->error() == QNetworkReply::NoError && doc.setContent(reply->readAll()))
            status = doc.elementsByTagName(u"NewConnectionStatus"_s).item(0).toElement().text();
        setState(status);
        reply->deleteLater();
    });
}

void WanMonitor::setState(const QString &status)
{
    const int state = status.isEmpty() ? -1 : status == u"Connected" ? 1 : 0;
    if (m_state == state)
        return;
    m_state = state;
    Q_EMIT stateChanged();
}

void WanMonitor::scheduleSubscription(int delay)
{
    m_subscribing = false;
    m_subscriptionTimer.start(delay);
}

void WanMonitor::subscribe()
{
    if (m_subscribing)
        return;
    m_subscribing = true;
    // Use the address chosen by the routing stack for this router, so the
    // callback works with multiple network interfaces and no wildcard listener.
    if (!m_server.isListening()) {
        auto *probe = new QTcpSocket(this);
        connect(probe, &QTcpSocket::connected, this, [this, probe] {
            m_routerAddress = probe->peerAddress();
            const bool listening = m_server.listen(probe->localAddress(), 0);
            probe->deleteLater();
            m_subscribing = false;
            if (listening)
                subscribe();
            else
                scheduleSubscription(60000);
        });
        connect(probe, &QTcpSocket::errorOccurred, this, [this, probe] {
            probe->deleteLater();
            scheduleSubscription(60000);
        });
        QTimer::singleShot(3000, probe, [this, probe] {
            if (probe->state() != QAbstractSocket::ConnectedState) {
                probe->abort();
                probe->deleteLater();
                scheduleSubscription(60000);
            }
        });
        probe->connectToHost(m_url.host(), m_url.port());
        return;
    }
    auto req = request();
    req.setRawHeader("TIMEOUT", "Second-180");
    if (m_sid.isEmpty()) {
        QUrl callback;
        callback.setScheme(u"http"_s);
        callback.setHost(m_server.serverAddress().toString());
        callback.setPort(m_server.serverPort());
        callback.setPath(QString::fromLatin1(m_callbackPath));
        req.setRawHeader("CALLBACK", '<' + callback.toEncoded() + '>');
        req.setRawHeader("NT", "upnp:event");
    } else {
        req.setRawHeader("SID", m_sid);
    }
    auto *reply = m_network.sendCustomRequest(req, "SUBSCRIBE");
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        const QByteArray sid = reply->rawHeader("SID");
        if (reply->error() == QNetworkReply::NoError && !sid.isEmpty()) {
            m_sid = sid;
            qDebug() << "KFritz WAN event subscription active";
            m_pollTimer.setInterval(m_receivedEvent ? 30000 : 5000);
            scheduleSubscription(90000);
        } else {
            m_sid.clear();
            m_receivedEvent = false;
            m_server.close();
            m_pollTimer.setInterval(5000);
            scheduleSubscription(60000);
        }
        reply->deleteLater();
    });
}

void WanMonitor::acceptConnection()
{
    auto *socket = m_server.nextPendingConnection();
    connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
    QTimer::singleShot(3000, socket, &QTcpSocket::abort);
    if (socket->peerAddress() != m_routerAddress) {
        socket->disconnectFromHost();
        return;
    }
    connect(socket, &QTcpSocket::readyRead, this, [this, socket] {
        const QByteArray data = socket->peek(65537);
        if (data.size() > 65536) {
            socket->abort();
            return;
        }
        const qsizetype end = data.indexOf("\r\n\r\n");
        if (end < 0)
            return;
        const auto headers = data.left(end).split('\n');
        int length = -1;
        QByteArray sid;
        for (const auto &header : headers) {
            const auto lower = header.toLower();
            if (lower.startsWith("content-length:"))
                length = header.mid(15).trimmed().toInt();
            if (lower.startsWith("sid:"))
                sid = header.mid(4).trimmed();
        }
        if (!headers.first().startsWith(QByteArray("NOTIFY " + m_callbackPath + " ")) || length < 0 || length > 65536
            || sid.isEmpty() || (!m_sid.isEmpty() && sid != m_sid)) {
            socket->abort();
            return;
        }
        if (data.size() < end + 4 + length)
            return;
        QDomDocument doc;
        if (doc.setContent(data.mid(end + 4, length))) {
            const QString status = doc.elementsByTagName(u"ConnectionStatus"_s).item(0).toElement().text();
            if (!status.isEmpty()) {
                if (!m_receivedEvent)
                    qDebug() << "KFritz received WAN status event";
                m_receivedEvent = true;
                m_pollTimer.setInterval(30000);
                setState(status);
            }
        }
        socket->readAll();
        socket->write("HTTP/1.1 200 OK\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
        socket->disconnectFromHost();
    });
}
