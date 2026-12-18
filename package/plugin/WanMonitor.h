// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QNetworkAccessManager>
#include <QTcpServer>
#include <QTimer>
#include <QUrl>

class WanMonitor : public QObject
{
    Q_OBJECT
public:
    explicit WanMonitor(const QString &host, int port, QObject *parent = nullptr);
    ~WanMonitor() override;
    int state() const { return m_state; }
    void refresh();
Q_SIGNALS:
    void stateChanged();
private:
    void subscribe();
    void acceptConnection();
    void setState(const QString &status);
    void scheduleSubscription(int delay);
    QNetworkRequest request() const;
    QNetworkAccessManager m_network;
    QTcpServer m_server;
    QTimer m_pollTimer, m_subscriptionTimer;
    QUrl m_url;
    QHostAddress m_routerAddress;
    QByteArray m_callbackPath, m_sid;
    bool m_subscribing = false;
    bool m_polling = false;
    bool m_receivedEvent = false;
    int m_state = -1;
};
