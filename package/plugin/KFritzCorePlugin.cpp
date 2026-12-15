/*
 * SPDX-FileCopyrightText: 2025 Agundur <info@agundur.de>
 *
 * SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
 *
 */

#include "KFritzCorePlugin.h"
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QString>
#include <QStringList>
#include <QStringLiteral>
#include <QTextStream>
#include <QVariantList>
#include <QtConcurrent>
// #include <QXmlStreamReader>
#include <KLocalizedString>
#include <KNotification>
#include <QDomDocument>

using namespace Qt::StringLiterals;

KFritzCorePlugin::KFritzCorePlugin(QObject *parent)
    : QObject(parent)

{
    m_callMonitor = new FritzCallMonitor(this);
    m_callMonitor->setCorePlugin(this);
    m_recentCallsModel = new RecentCallsModel(this);

    connect(&m_fetcher, &FritzPhonebookFetcher::phonebookDownloaded, this, &KFritzCorePlugin::phonebookDownloaded);
    connect(m_callMonitor, &FritzCallMonitor::connectedChanged, this, &KFritzCorePlugin::handleConnectionChanged);
    connect(m_callMonitor, &FritzCallMonitor::callerInfoChanged, this, &KFritzCorePlugin::handleCallerInfoChanged);
    connect(m_callMonitor, &FritzCallMonitor::connectedChanged, this, [this](bool) {
        Q_EMIT callMonitorConnectedChanged();
    });
}

/************************* Phonebook *******************************/

void KFritzCorePlugin::getPhonebookList(const QString &host, int port, const QString &user, const QString &password)
{
    // setHost/setPort/setUsername/setPassword are cheap (no network I/O) —
    // fine to call synchronously before dispatching the actual SOAP round
    // trip (getPhonebookList(), which also downloads each phonebook's XML)
    // to a worker thread, so it never blocks the QML/panel thread.
    m_fetcher.setHost(host);
    m_fetcher.setPort(port);
    m_fetcher.setUsername(user);
    m_fetcher.setPassword(password);

    QFuture<QStringList> future = QtConcurrent::run([this]() {
        return m_fetcher.getPhonebookList();
    });

    future.then(this, [this](QStringList list) {
        Q_EMIT phonebookListFetched(list, true);
    });
}

void KFritzCorePlugin::setCredentials(const QString &host, int port, const QString &user, const QString &password)
{
    m_fetcher.setHost(host);
    m_fetcher.setPort(port);
    m_fetcher.setUsername(user);
    m_fetcher.setPassword(password);
}

QString extractPhonebookNameFromFile(const QString &filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly))
        return {};

    QDomDocument doc;
    if (!doc.setContent(&file)) {
        qWarning() << "Could not parse XML content from" << filePath;
        return {};
    }

    QDomElement root = doc.documentElement();
    QDomNodeList phonebooks = root.elementsByTagName(u"phonebook"_s);
    if (phonebooks.isEmpty())
        return {};

    QDomElement pb = phonebooks.at(0).toElement();
    return pb.attribute(u"name"_s).trimmed();
}

QVariantList KFritzCorePlugin::listLocalPhonebooks()
{
    QVariantList result;

    QString baseDir = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation) + u"/phonebooks"_s;
    QDir dir(baseDir);
    if (!dir.exists()) {
        qWarning() << "Phonebook directory does not exist:" << baseDir;
        return result;
    }

    QStringList files = dir.entryList(QStringList() << u"phonebook_*.xml"_s, QDir::Files);
    for (const QString &fileName : files) {
        QString fullPath = dir.absoluteFilePath(fileName);
        QString phonebookName = extractPhonebookNameFromFile(fullPath);

        QRegularExpression re(u"phonebook_(\\d+)\\.xml"_s);
        QRegularExpressionMatch match = re.match(fileName);
        if (!match.hasMatch()) {
            qWarning() << "Filename doesn't match expected format:" << fileName;
            continue;
        }

        bool ok = false;
        int id = match.captured(1).toInt(&ok);
        if (!ok) {
            qWarning() << "Invalid ID extracted from filename:" << fileName;
            continue;
        }

        QVariantMap entry;
        entry[QStringLiteral("id")] = id;
        qDebug() << id;
        entry[QStringLiteral("name")] = phonebookName;
        result << entry;
    }

    return result;
}

/************************* Callmonitor *******************************/

void KFritzCorePlugin::setHost(const QString &host)
{
    m_host = host;
}

QObject *KFritzCorePlugin::callMonitor()
{
    return m_callMonitor;
}

void KFritzCorePlugin::connectToFritzBox()
{
    if (!m_host.isEmpty()) {
        m_callMonitor->setHost(m_host);
    } else {
        m_callMonitor->setHost(QStringLiteral("fritz.box"));
    }

    m_callMonitor->connectToFritzBox();
}

bool KFritzCorePlugin::callMonitorConnected() const
{
    return m_callMonitor && m_callMonitor->isConnected();
}

QString KFritzCorePlugin::currentCaller() const
{
    return m_callMonitor->callerInfo();
}

void KFritzCorePlugin::handleConnectionChanged()
{
    Q_EMIT callMonitorConnectedChanged();
}

void KFritzCorePlugin::handleCallerInfoChanged()
{
    Q_EMIT currentCallerChanged();
}

/************************* Number matcher *******************************/

QString KFritzCorePlugin::callerInfo() const
{
    return m_callerInfo;
}

QString KFritzCorePlugin::currentCallerNumber() const
{
    return m_currentCallerNumber;
}

bool KFritzCorePlugin::callerBlocked() const
{
    return m_callerBlocked;
}

bool KFritzCorePlugin::callerUnknown() const
{
    return m_callerUnknown;
}

void KFritzCorePlugin::loadPhonebook(int phonebookId, int countryCode)
{
    QString baseDir = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation) + u"/phonebooks"_s;
    QString path = baseDir + u"/phonebook_"_s + QString::number(phonebookId) + u".xml"_s;

    qDebug() << "Lade Telefonbuch:" << path;
    QString countryPrefix = u"+" + QString::number(countryCode);
    m_lookups[phonebookId].loadFromFile(path, countryPrefix);
}

void KFritzCorePlugin::setContactsPhonebooks(const QVariantList &ids, int countryCode)
{
    m_contactsIds.clear();
    for (const QVariant &v : ids) {
        int id = v.toInt();
        m_contactsIds << id;
        loadPhonebook(id, countryCode);
    }
}

void KFritzCorePlugin::setBlocklistPhonebooks(const QVariantList &ids, int countryCode)
{
    m_blocklistIds.clear();
    for (const QVariant &v : ids) {
        int id = v.toInt();
        m_blocklistIds << id;
        loadPhonebook(id, countryCode);
    }
}

void KFritzCorePlugin::addPhonebookEntry(int phonebookId, const QString &name, const QString &number, const QString &type)
{
    QFuture<bool> future = QtConcurrent::run([this, phonebookId, name, number, type]() {
        return m_fetcher.addPhonebookEntry(phonebookId, name, number, type);
    });

    future.then(this, [this](bool ok) {
        Q_EMIT addPhonebookEntryFinished(ok);
    });
}

QString KFritzCorePlugin::resolveName(const QString &number) const
{
    for (int id : m_contactsIds) {
        const QString name = m_lookups.value(id).resolveName(number);
        if (!name.isEmpty())
            return name;
    }
    return {};
}

/************************* Call history *******************************/

bool KFritzCorePlugin::isBlocked(const QString &number) const
{
    for (int id : m_blocklistIds) {
        if (!m_lookups.value(id).resolveName(number).isEmpty())
            return true;
    }
    return false;
}

void KFritzCorePlugin::checkMissedCalls(int lastSeenId)
{
    // Only the network round trip (GetCallList) runs on the worker thread —
    // isBlocked()/resolveName() read m_lookups/m_blocklistIds/m_contactsIds,
    // and addCall()/the changed-signals touch the QML-facing model, so that
    // part stays on the GUI thread inside the .then() continuation.
    QFuture<QList<FritzCallListEntry>> future = QtConcurrent::run([this, lastSeenId]() {
        return m_fetcher.getCallList(lastSeenId);
    });

    future.then(this, [this, lastSeenId](QList<FritzCallListEntry> entries) {
        int maxId = lastSeenId;
        bool changed = false;

        // GetCallList returns newest-first, but RecentCallsModel::addCall()
        // always prepends — walking the list back-to-front here means the
        // newest entry is prepended last, so it ends up on top (instead of
        // the whole batch showing up reversed, oldest-on-top).
        for (auto it = entries.crbegin(); it != entries.crend(); ++it) {
            const FritzCallListEntry &entry = *it;
            if (entry.id > maxId)
                maxId = entry.id;

            // Don't trust the box's &id= URL filter alone — if it's ignored
            // (or the box just returns everything it has), re-check locally
            // so already-seen entries never reappear after a restart.
            if (entry.id <= lastSeenId)
                continue;

            // Originally filtered to type==2 ("missed") only — but the
            // point of this catch-up is "what happened on this phone while
            // I wasn't running" (e.g. shut the computer down at 18:00, a
            // call comes in at 19:00, see it the next morning), which means
            // every call type belongs in the list: answered (1), missed (2),
            // outgoing (3), and the "active"/rejected variants (9-11) in
            // case a restart lands mid-call. Only the missed-count badge
            // stays scoped to actual missed calls below — a badge counting
            // every call the box ever logged wouldn't mean "missed" anymore.
            const bool blocked = isBlocked(entry.number);
            const QString name = blocked ? QString{} : (entry.name.isEmpty() ? resolveName(entry.number) : entry.name);

            if (m_recentCallsModel) {
                m_recentCallsModel->addCall(name, entry.number, entry.date, blocked);
                changed = true;
            }

            // Blocked numbers stay fully silent by design — don't bump the
            // badge for calls the user deliberately doesn't want to hear
            // about. Only actual missed calls (type 2) count toward it.
            if (!blocked && entry.type == 2)
                ++m_missedCount;
        }

        if (changed)
            Q_EMIT recentCallsChanged();
        if (m_missedCount > 0)
            Q_EMIT missedCountChanged();

        Q_EMIT missedCallsChecked(maxId);
    });
}

void KFritzCorePlugin::handleIncomingCall(const QString &number)
{
    bool blocked = isBlocked(number);

    QString name;
    if (!blocked) {
        name = resolveName(number);
    }
    bool unknown = !blocked && name.isEmpty();

    QString timestamp = QDateTime::currentDateTime().toString(u"hh:mm:ss"_s);

    m_currentCallerNumber = number;
    m_callerBlocked = blocked;
    m_callerUnknown = unknown;
    m_callerInfo = !name.isEmpty() ? name + u" (" + number + u")" : number;
    Q_EMIT callerInfoChanged();

    if (m_recentCallsModel)
        m_recentCallsModel->addCall(name, number, timestamp, blocked);

    Q_EMIT recentCallsChanged();

    // Blocked calls are meant to not interrupt -- no system notification at
    // all, they only show up (styled) in the call list above.
    if (blocked) {
        qDebug() << "Blocked call from" << number;
        return;
    }

    Q_EMIT incomingCall(name, number);

    QString message = name.isEmpty() ? i18n("Incoming call from %1", number) : i18n("Incoming call from %1 (%2)", name, number);

    auto *notification = new KNotification(QStringLiteral("callReceived"), KNotification::CloseOnTimeout);
    notification->setComponentName(QStringLiteral("kfritz"));
    notification->setTitle(i18n("FritzBox Call"));
    notification->setText(message);
    notification->setIconName(QStringLiteral("call-incoming"));
    notification->sendEvent();

    qDebug() << "Incoming call:" << number;
}

QAbstractListModel *KFritzCorePlugin::recentCallsModel() const
{
    return m_recentCallsModel;
}

int KFritzCorePlugin::missedCount() const
{
    return m_missedCount;
}

void KFritzCorePlugin::clearMissedBadge()
{
    if (m_missedCount == 0)
        return;

    m_missedCount = 0;
    Q_EMIT missedCountChanged();
}

void KFritzCorePlugin::clearRecentCalls()
{
    if (!m_recentCallsModel)
        return;

    m_recentCallsModel->clearAll();
    Q_EMIT recentCallsChanged();
}

void KFritzCorePlugin::handleMobileCall(const QString &id, const QString &name, const QString &number, const QString &label)
{
    const bool blocked = !number.isEmpty() && isBlocked(number);
    QString resolved = name.isEmpty() && !number.isEmpty() ? resolveName(number) : name;
    if (resolved.isEmpty()) resolved = number.isEmpty() ? label : number;
    if (m_recentCallsModel) m_recentCallsModel->addCall(resolved,number,QDateTime::currentDateTime().toString(QStringLiteral("hh:mm:ss")),blocked,id,label);
    Q_EMIT recentCallsChanged();
    if (blocked) return;
    Q_EMIT mobileIncomingCall(id,resolved,number);
    auto *notification = new KNotification(QStringLiteral("callReceived"), KNotification::CloseOnTimeout);
    notification->setComponentName(QStringLiteral("kfritz"));
    notification->setTitle(i18nd("plasma_applet_de.agundur.kfritz","Mobile call · %1",label));
    notification->setText(number.isEmpty() ? resolved.toHtmlEscaped() : i18nd("plasma_applet_de.agundur.kfritz","Incoming call from %1 (%2)",resolved.toHtmlEscaped(),number.toHtmlEscaped()));
    notification->setIconName(QStringLiteral("call-incoming")); notification->sendEvent();
}
void KFritzCorePlugin::updateMobileCall(const QString &id, const QString &name, const QString &number, const QString &label)
{
    QString resolved = name.isEmpty() && !number.isEmpty() ? resolveName(number) : name;
    if (resolved.isEmpty()) resolved = number.isEmpty() ? label : number;
    const bool blocked = !number.isEmpty() && isBlocked(number);
    if (m_recentCallsModel) m_recentCallsModel->updateCall(id,resolved,number,blocked);
    if (blocked) { Q_EMIT mobileCallSuppressed(id); return; }
    if (!blocked) Q_EMIT mobileCallerUpdated(id,resolved,number);
}
void KFritzCorePlugin::showMobileTest(const QString &label)
{
    auto *notification = new KNotification(QStringLiteral("callReceived"), KNotification::CloseOnTimeout);
    notification->setComponentName(QStringLiteral("kfritz"));
    notification->setTitle(i18nd("plasma_applet_de.agundur.kfritz","Phone connected")); notification->setText(label.toHtmlEscaped());
    notification->setIconName(QStringLiteral("smartphone")); notification->sendEvent();
}
void KFritzCorePlugin::showMobileCallerId(const QString &id, const QString &name, const QString &number, const QString &label)
{
    const QString contact = name.isEmpty() ? resolveName(number) : name;
    const QString resolved = contact.isEmpty() ? number : contact;
    const QString source = i18nd("plasma_applet_de.agundur.kfritz", "Caller ID · %1", label);
    const bool blocked = isBlocked(number);
    if (m_recentCallsModel) {
        m_recentCallsModel->addCall(resolved, number, QDateTime::currentDateTime().toString(QStringLiteral("hh:mm:ss")),
                                    blocked, QStringLiteral("identity/") + id, source);
        Q_EMIT recentCallsChanged();
    }
    if (blocked) return;

    auto *notification = new KNotification(QStringLiteral("callReceived"), KNotification::CloseOnTimeout);
    notification->setComponentName(QStringLiteral("kfritz"));
    notification->setTitle(source);
    notification->setText(contact.isEmpty() ? number.toHtmlEscaped()
                                           : i18nd("plasma_applet_de.agundur.kfritz", "%1 (%2)", contact.toHtmlEscaped(), number.toHtmlEscaped()));
    notification->setIconName(QStringLiteral("smartphone"));
    notification->sendEvent();
}
