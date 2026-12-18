// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "FritzSOAP.h"
#include "WanMonitor.h"
#include <QObject>
#include <QQmlEngine>
#include <QTimer>
#include <QVariantMap>
#include <memory>

class StatusBar : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(int internetState READ internetState NOTIFY internetStateChanged)
    Q_PROPERTY(QVariantMap internetDetails READ internetDetails NOTIFY internetDetailsChanged)
    Q_PROPERTY(bool internetDetailsBusy READ internetDetailsBusy NOTIFY internetDetailsChanged)
    Q_PROPERTY(int guestState READ guestState NOTIFY guestStateChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString qrContent READ qrContent NOTIFY qrContentChanged)
    Q_PROPERTY(bool operationFailed READ operationFailed NOTIFY operationFailedChanged)
public:
    explicit StatusBar(QObject *parent = nullptr);
    ~StatusBar() override;
    int internetState() const;
    QVariantMap internetDetails() const { return m_internetDetails; }
    bool internetDetailsBusy() const { return m_detailsBusy; }
    int guestState() const { return m_guestState; }
    bool busy() const { return m_busy; }
    QString qrContent() const { return m_qrContent; }
    bool operationFailed() const { return m_operationFailed; }
    Q_INVOKABLE void configure(bool enabled, const QString &host, int port, const QString &user, const QString &password);
    Q_INVOKABLE void setInternetDetailsVisible(bool visible);
    Q_INVOKABLE void setGuestEnabled(bool enabled);
    Q_INVOKABLE void requestQr();
    Q_INVOKABLE void clearQr();
Q_SIGNALS:
    void internetStateChanged();
    void internetDetailsChanged();
    void guestStateChanged();
    void busyChanged();
    void qrContentChanged();
    void operationFailedChanged();
private:
    void refresh();
    void refreshInternetDetails();
    void runGuestOperation(int operation);
    void setBusy(bool busy);
    void setOperationFailed(bool failed);
    QTimer m_timer;
    QTimer m_detailsTimer;
    QVariantMap m_internetDetails;
    bool m_detailsBusy = false;
    bool m_detailsVisible = false;
    std::unique_ptr<WanMonitor> m_wan;
    FritzSOAP m_soap;
    QString m_host, m_user, m_password;
    int m_port = 49000;
    int m_guestService = 0;
    int m_guestState = -1;
    bool m_busy = false;
    bool m_operationFailed = false;
    bool m_enabled = false;
    quint64 m_generation = 0;
    QString m_qrContent;
};
