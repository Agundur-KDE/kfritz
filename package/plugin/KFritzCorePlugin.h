/*
 * SPDX-FileCopyrightText: 2025 Agundur <info@agundur.de>
 *
 * SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
 *
 */

#pragma once

#include "FritzCallMonitor.h"
#include "FritzPhonebookFetcher.h"
#include "PhonebookCache.h"
#include "RecentCallsModel.h"
#include <QHash>
#include <QObject>
#include <QQmlEngine>
#include <QStringList>
#include <QVariantList>

class KFritzCorePlugin : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QObject *callMonitor READ callMonitor CONSTANT)
    Q_PROPERTY(bool callMonitorConnected READ callMonitorConnected NOTIFY callMonitorConnectedChanged)
    Q_PROPERTY(QString currentCaller READ currentCaller NOTIFY currentCallerChanged)
    Q_PROPERTY(QString callerInfo READ callerInfo NOTIFY callerInfoChanged)
    Q_PROPERTY(QString currentCallerNumber READ currentCallerNumber NOTIFY callerInfoChanged)
    Q_PROPERTY(bool callerBlocked READ callerBlocked NOTIFY callerInfoChanged)
    Q_PROPERTY(bool callerUnknown READ callerUnknown NOTIFY callerInfoChanged)
    Q_PROPERTY(QAbstractListModel *recentCallsModel READ recentCallsModel NOTIFY recentCallsChanged)
    Q_PROPERTY(int missedCount READ missedCount NOTIFY missedCountChanged)

    QML_ELEMENT

public:
    explicit KFritzCorePlugin(QObject *parent = nullptr);
    QObject *callMonitor();
    bool callMonitorConnected() const;
    QString currentCaller() const;
    QString callerInfo() const;
    QString currentCallerNumber() const;
    bool callerBlocked() const;
    bool callerUnknown() const;
    QAbstractListModel *recentCallsModel() const;
    int missedCount() const;

    // Fire-and-forget: downloads the phonebook list on a background thread
    // (SOAP + phonebook XML downloads are blocking network I/O — running
    // them on the QML/UI thread visibly freezes the panel). Result arrives
    // via phonebookListFetched().
    Q_INVOKABLE void getPhonebookList(const QString &host, int port, const QString &user, const QString &password);
    Q_INVOKABLE QVariantList listLocalPhonebooks();
    Q_INVOKABLE void connectToFritzBox();
    Q_INVOKABLE void setHost(const QString &host);
    Q_INVOKABLE QString resolveName(const QString &number) const;

    // Configures the SOAP client used by checkMissedCalls()/dialNumber() —
    // previously only getPhonebookList() (called from the Settings "Get
    // Phonebook" button) set these, so a fresh session without ever opening
    // Settings had checkMissedCalls() silently fail ("Host konnte nicht
    // gefunden werden"). Call once at startup with the same config values.
    Q_INVOKABLE void setCredentials(const QString &host, int port, const QString &user, const QString &password);

    Q_INVOKABLE void handleMobileCall(const QString &id, const QString &name, const QString &number, const QString &label);
    Q_INVOKABLE void updateMobileCall(const QString &id, const QString &name, const QString &number, const QString &label);
    Q_INVOKABLE void showMobileTest(const QString &label);
    Q_INVOKABLE void showMobileCallerId(const QString &id, const QString &name, const QString &number, const QString &label);
    Q_INVOKABLE void clearMissedBadge();

    // Wipes the visible call history only — the FritzBox's own call list
    // and LastSeenCallId are untouched, so already-shown entries won't
    // reappear from the next checkMissedCalls() catch-up (their id is
    // already <= LastSeenCallId); live incoming calls keep getting added
    // normally afterwards.
    Q_INVOKABLE void clearRecentCalls();

    // ids assigned to each role (Settings), used to check an incoming number
    // against every phonebook in that role, not just one.
    Q_INVOKABLE void setContactsPhonebooks(const QVariantList &ids, int countryCode);
    Q_INVOKABLE void setBlocklistPhonebooks(const QVariantList &ids, int countryCode);

    // Adds `number` to phonebook `phonebookId` — the caller (QML) decides
    // which id that is (ContactsWriteTarget/BlocklistWriteTarget). Runs on a
    // background thread; result (success/failure) arrives via
    // addPhonebookEntryFinished() instead of a direct return value, so the
    // SOAP round-trip can't freeze the panel.
    Q_INVOKABLE void addPhonebookEntry(int phonebookId, const QString &name, const QString &number, const QString &type);

    // Fetches missed calls (Type 2) from the box's own call list since
    // `lastSeenId` (0 = everything the box still has), adds them to
    // recentCallsModel same as a live call would. Runs on a background
    // thread; the new highest id seen (for QML to persist as
    // Plasmoid.configuration.LastSeenCallId) arrives via missedCallsChecked().
    Q_INVOKABLE void checkMissedCalls(int lastSeenId);

public Q_SLOTS:
    void loadPhonebook(int phonebookId, int countryCode);
    void handleIncomingCall(const QString &number);

Q_SIGNALS:
    void mobileCallSuppressed(const QString &id);
    void mobileIncomingCall(const QString &id, const QString &name, const QString &number);
    void mobileCallerUpdated(const QString &id, const QString &name, const QString &number);
    void incomingCall(const QString &name, const QString &number);
    void phonebookDownloaded(int id, const QString &path);
    void callMonitorConnectedChanged();
    void currentCallerChanged();
    void callerInfoChanged();
    void recentCallsChanged();
    void missedCountChanged();
    void phonebookListFetched(const QStringList &ids, bool ok);
    void addPhonebookEntryFinished(bool ok);
    void missedCallsChecked(int newLastSeenId);

private:
    bool isBlocked(const QString &number) const;

    FritzPhonebookFetcher m_fetcher;
    FritzCallMonitor *m_callMonitor = nullptr;
    QString m_host;
    QString m_callerInfo;
    QString m_currentCallerNumber;
    bool m_callerBlocked = false;
    bool m_callerUnknown = false;
    QHash<int, PhonebookLookup> m_lookups;
    QList<int> m_contactsIds;
    QList<int> m_blocklistIds;
    RecentCallsModel *m_recentCallsModel = nullptr;
    int m_missedCount = 0;

private Q_SLOTS:

    void handleConnectionChanged();
    void handleCallerInfoChanged();
};
