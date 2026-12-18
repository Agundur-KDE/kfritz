// SPDX-License-Identifier: GPL-3.0-or-later
#include "StatusBar.h"

#include <QDomDocument>
#include <QNetworkInformation>
#include <QtConcurrent>

using namespace Qt::StringLiterals;

namespace {
QString value(const QString &xml, const QString &name)
{
    QDomDocument document;
    if (!document.setContent(xml))
        return {};
    return document.elementsByTagName(name).item(0).toElement().text();
}

QString wlanRequest(const FritzSOAP &soap, int index, const QString &action, const QString &argument = {}, bool *ok = nullptr)
{
    const QString service = u"urn:dslforum-org:service:WLANConfiguration:"_s + QString::number(index);
    const QString body = u"<u:"_s + action + u" xmlns:u=\""_s + service + u"\">"_s + argument + u"</u:"_s + action + u">"_s;
    return soap.sendRequest(service, action, body, u"/upnp/control/wlanconfig"_s + QString::number(index), ok);
}

int findGuestService(const FritzSOAP &soap)
{
    // Models can have one, two or three physical access points. Identify
    // the guest service explicitly before ever sending a write or reading keys.
    for (int index = 2; index <= 4; ++index) {
        const QString info = wlanRequest(soap, index, u"X_AVM-DE_GetWLANExtInfo"_s);
        if (value(info, u"NewX_AVM-DE_APType"_s) == u"guest")
            return index;
        if (info.isEmpty())
            break;
    }
    return 0;
}

QString escapeWifi(QString text)
{
    text.replace(u"\\"_s, u"\\\\"_s);
    for (const QChar character : {u';', u',', u':', u'"'})
        text.replace(character, QString(u'\\') + character);
    return text;
}

QString wanRequest(const FritzSOAP &soap, const QString &serviceName, const QString &controlName, const QString &action)
{
    const QString service = u"urn:schemas-upnp-org:service:"_s + serviceName + u":1"_s;
    const QString body = u"<u:"_s + action + u" xmlns:u=\""_s + service + u"\"/>"_s;
    return soap.sendRequest(service, action, body, u"/igdupnp/control/"_s + controlName);
}

QVariantMap readInternetDetails(const FritzSOAP &soap)
{
    QVariantMap details;
    const QString commonService = u"WANCommonInterfaceConfig"_s;
    const QString commonControl = u"WANCommonIFC1"_s;
    const QString connectionService = u"WANIPConnection"_s;
    const QString connectionControl = u"WANIPConn1"_s;
    const QString common = wanRequest(soap, commonService, commonControl, u"GetCommonLinkProperties"_s);
    if (common.isEmpty())
        return details;
    const QString addon = wanRequest(soap, commonService, commonControl, u"GetAddonInfos"_s);
    const QString status = wanRequest(soap, connectionService, connectionControl, u"GetStatusInfo"_s);
    const QString ipv4 = wanRequest(soap, connectionService, connectionControl, u"GetExternalIPAddress"_s);
    const QString ipv6 = wanRequest(soap, connectionService, connectionControl, u"X_AVM_DE_GetExternalIPv6Address"_s);
    auto copy = [&details](const QString &xml, const QString &tag, const QString &key) {
        const QString field = value(xml, tag);
        if (!field.isEmpty())
            details.insert(key, field);
    };
    copy(common, u"NewWANAccessType"_s, u"accessType"_s);
    copy(common, u"NewPhysicalLinkStatus"_s, u"linkStatus"_s);
    copy(common, u"NewLayer1DownstreamMaxBitRate"_s, u"maxDown"_s);
    copy(common, u"NewLayer1UpstreamMaxBitRate"_s, u"maxUp"_s);
    copy(addon, u"NewX_AVM_DE_Layer1DownstreamMaxBitRate64"_s, u"maxDown"_s);
    copy(addon, u"NewX_AVM_DE_Layer1UpstreamMaxBitRate64"_s, u"maxUp"_s);
    copy(addon, u"NewByteReceiveRate"_s, u"receiveRate"_s);
    copy(addon, u"NewByteSendRate"_s, u"sendRate"_s);
    copy(status, u"NewUptime"_s, u"uptime"_s);
    copy(ipv4, u"NewExternalIPAddress"_s, u"ipv4"_s);
    copy(ipv6, u"NewExternalIPv6Address"_s, u"ipv6"_s);
    // DSL error counters and line profile are only present on DSL models.
    const QString accessType = details.value(u"accessType"_s).toString();
    if (accessType == u"DSL") {
        const QString service = u"urn:dslforum-org:service:WANDSLInterfaceConfig:1"_s;
        const QString dsl = soap.sendRequest(service, u"X_AVM-DE_GetDSLInfo"_s,
            u"<u:X_AVM-DE_GetDSLInfo xmlns:u=\""_s + service + u"\"/>"_s, u"/upnp/control/wandslifconfig1"_s);
        copy(dsl, u"NewCurrentProfile"_s, u"dslProfile"_s);
        copy(dsl, u"NewCRCErrors"_s, u"crcErrors"_s);
    } else if (accessType.contains(u"LTE", Qt::CaseInsensitive) || accessType.contains(u"UMTS", Qt::CaseInsensitive)
               || accessType.contains(u"5G", Qt::CaseInsensitive) || accessType == u"Cellular") {
        const QString service = u"urn:dslforum-org:service:X_AVM-DE_WANMobileConnection:1"_s;
        const QString mobile = soap.sendRequest(service, u"GetInfoEx"_s,
            u"<u:GetInfoEx xmlns:u=\""_s + service + u"\"/>"_s, u"/upnp/control/x_wanmobileconn"_s);
        copy(mobile, u"NewCurrentAccessTechnology"_s, u"mobileTechnology"_s);
        copy(mobile, u"NewSignalRSRP0"_s, u"mobileSignal"_s);
    }
    return details;
}

struct GuestResult {
    int service = 0;
    int state = -1;
    bool failed = false;
    QString qr;
};

GuestResult guestOperation(const FritzSOAP &soap, int service, int operation)
{
    GuestResult result;
    result.service = service ? service : findGuestService(soap);
    if (!result.service) {
        result.failed = operation != 0;
        return result;
    }
    // Revalidate the identity of the access point before changing anything.
    const QString ext = wlanRequest(soap, result.service, u"X_AVM-DE_GetWLANExtInfo"_s);
    if (value(ext, u"NewX_AVM-DE_APType"_s) != u"guest") {
        result.service = 0;
        result.failed = operation != 0;
        return result;
    }
    if (operation == 1 || operation == 2) {
        bool ok = false;
        wlanRequest(soap, result.service, u"SetEnable"_s,
                    operation == 1 ? u"<NewEnable>1</NewEnable>"_s : u"<NewEnable>0</NewEnable>"_s, &ok);
        result.failed = !ok;
    }
    const QString info = wlanRequest(soap, result.service, u"GetInfo"_s);
    const QString enabled = value(info, u"NewEnable"_s);
    if (enabled == u"1" || enabled == u"0")
        result.state = enabled == u"1" ? 1 : 0;
    if (operation == 1 || operation == 2)
        result.failed |= result.state != (operation == 1 ? 1 : 0);
    if (operation != 3)
        return result;
    const QString ssid = value(info, u"NewSSID"_s);
    const QString beacon = value(info, u"NewBeaconType"_s);
    if (result.state != 1 || ssid.isEmpty() || beacon.isEmpty()) {
        result.failed = true;
        return result;
    }
    const bool open = beacon == u"None" || beacon == u"OWE" || beacon == u"OWETrans";
    QString key;
    if (!open) {
        const QString keys = wlanRequest(soap, result.service, u"GetSecurityKeys"_s);
        key = value(keys, u"NewKeyPassphrase"_s);
        if (key.isEmpty()) {
            result.failed = true;
            return result;
        }
    }
    result.qr = u"WIFI:T:"_s + (open ? u"nopass"_s : u"WPA"_s) + u";S:"_s + escapeWifi(ssid) + u";"_s;
    if (!open)
        result.qr += u"P:"_s + escapeWifi(key) + u";"_s;
    if (value(info, u"NewBeaconAdvertisementEnabled"_s) == u"0")
        result.qr += u"H:true;"_s;
    result.qr += u';';
    return result;
}
}

StatusBar::StatusBar(QObject *parent)
    : QObject(parent)
{
    m_timer.setInterval(10000);
    connect(&m_timer, &QTimer::timeout, this, &StatusBar::refresh);
    m_detailsTimer.setInterval(3000);
    connect(&m_detailsTimer, &QTimer::timeout, this, &StatusBar::refreshInternetDetails);
}

StatusBar::~StatusBar() = default;

int StatusBar::internetState() const
{
    auto *network = QNetworkInformation::instance();
    if (m_wan && m_wan->state() == 0)
        return 0;
    if (!network || network->reachability() == QNetworkInformation::Reachability::Unknown)
        return m_wan ? m_wan->state() : -1;
    return network->reachability() == QNetworkInformation::Reachability::Online ? 1 : 0;
}

void StatusBar::configure(bool enabled, const QString &host, int port, const QString &user, const QString &password)
{
    if (m_enabled == enabled && m_host == host && m_port == port && m_user == user && m_password == password)
        return;
    ++m_generation;
    m_enabled = enabled;
    m_host = host;
    m_port = port;
    m_user = user;
    m_password = password;
    m_soap.setHost(host);
    m_soap.setPort(port);
    m_soap.setUsername(user);
    m_soap.setPassword(password);
    m_guestService = 0;
    m_guestState = -1;
    Q_EMIT guestStateChanged();
    setBusy(false);
    setOperationFailed(false);
    clearQr();
    m_timer.stop();
    m_detailsTimer.stop();
    m_detailsVisible = false;
    m_detailsBusy = false;
    m_internetDetails.clear();
    Q_EMIT internetDetailsChanged();
    m_wan.reset();
    if (!enabled)
        return;
    QNetworkInformation::loadDefaultBackend();
    if (auto *network = QNetworkInformation::instance())
        connect(network, &QNetworkInformation::reachabilityChanged, this, &StatusBar::internetStateChanged, Qt::UniqueConnection);
    m_wan = std::make_unique<WanMonitor>(host, port);
    connect(m_wan.get(), &WanMonitor::stateChanged, this, &StatusBar::internetStateChanged);
    Q_EMIT internetStateChanged();
    m_timer.start();
    refresh();
}

void StatusBar::setBusy(bool busy)
{
    if (m_busy == busy)
        return;
    m_busy = busy;
    Q_EMIT busyChanged();
}

void StatusBar::setOperationFailed(bool failed)
{
    if (m_operationFailed == failed)
        return;
    m_operationFailed = failed;
    Q_EMIT operationFailedChanged();
}

void StatusBar::clearQr()
{
    if (m_qrContent.isEmpty())
        return;
    m_qrContent.clear();
    Q_EMIT qrContentChanged();
}

void StatusBar::refresh()
{
    runGuestOperation(0);
}

void StatusBar::setInternetDetailsVisible(bool visible)
{
    m_detailsVisible = visible && m_enabled;
    if (m_detailsVisible) {
        refreshInternetDetails();
        m_detailsTimer.start();
    } else {
        m_detailsTimer.stop();
        m_internetDetails.clear();
        Q_EMIT internetDetailsChanged();
    }
}

void StatusBar::refreshInternetDetails()
{
    if (!m_detailsVisible || m_detailsBusy)
        return;
    m_detailsBusy = true;
    Q_EMIT internetDetailsChanged();
    const quint64 generation = m_generation;
    QtConcurrent::run([soap = m_soap] { return readInternetDetails(soap); })
        .then(this, [this, generation](const QVariantMap &details) {
            if (generation != m_generation)
                return;
            m_detailsBusy = false;
            if (m_detailsVisible)
                m_internetDetails = details;
            Q_EMIT internetDetailsChanged();
        });
}

void StatusBar::setGuestEnabled(bool enabled)
{
    clearQr();
    runGuestOperation(enabled ? 1 : 2);
}

void StatusBar::requestQr()
{
    runGuestOperation(3);
}

void StatusBar::runGuestOperation(int operation)
{
    if (!m_enabled || m_busy)
        return;
    setBusy(true);
    if (operation != 0)
        setOperationFailed(false);
    const quint64 generation = m_generation;
    QtConcurrent::run([soap = m_soap, service = m_guestService, operation] {
        return guestOperation(soap, service, operation);
    }).then(this, [this, generation, operation](const GuestResult &result) {
        if (generation != m_generation)
            return;
        m_guestService = result.service;
        m_guestState = result.state;
        Q_EMIT guestStateChanged();
        if (operation != 0)
            setOperationFailed(result.failed);
        if (m_guestState != 1 || operation == 3) {
            m_qrContent = result.qr;
            Q_EMIT qrContentChanged();
        }
        setBusy(false);
    });
}
