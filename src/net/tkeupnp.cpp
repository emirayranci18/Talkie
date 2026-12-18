#include "tkeupnp.h"

#include <QEventLoop>
#include <QNetworkDatagram>
#include <QNetworkInterface>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QXmlStreamReader>

namespace TkeUpnpProto {

QByteArray ssdpSearch(const QString &searchTarget)
{
    return QStringLiteral("M-SEARCH * HTTP/1.1\r\n"
                          "HOST: 239.255.255.250:1900\r\n"
                          "MAN: \"ssdp:discover\"\r\n"
                          "MX: 2\r\n"
                          "ST: %1\r\n\r\n")
        .arg(searchTarget)
        .toUtf8();
}

QByteArray buildSoap(const QString &serviceType, const QString &action, const Args &args)
{
    QString body = QStringLiteral("<?xml version=\"1.0\"?>\r\n"
                                  "<s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" "
                                  "s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\">"
                                  "<s:Body><u:%1 xmlns:u=\"%2\">")
                       .arg(action, serviceType.toHtmlEscaped());
    for (const auto &a : args)
        body += QStringLiteral("<%1>%2</%1>").arg(a.first, a.second.toHtmlEscaped());
    body += QStringLiteral("</u:%1></s:Body></s:Envelope>").arg(action);
    return body.toUtf8();
}

bool parseDescription(const QByteArray &xml, const QUrl &location, Service &out)
{
    QXmlStreamReader r(xml);
    QString urlBase;
    QString curType;
    QString curCtl;
    QString bestType;
    QString bestCtl;
    int bestRank = 0;
    bool inService = false;

    while (!r.atEnd()) {
        r.readNext();
        if (r.isStartElement()) {
            const QString n = r.name().toString();
            if (n == QLatin1String("URLBase")) {
                urlBase = r.readElementText().trimmed();
            } else if (n == QLatin1String("service")) {
                inService = true;
                curType.clear();
                curCtl.clear();
            } else if (inService && n == QLatin1String("serviceType")) {
                curType = r.readElementText().trimmed();
            } else if (inService && n == QLatin1String("controlURL")) {
                curCtl = r.readElementText().trimmed();
            }
        } else if (r.isEndElement() && r.name() == QLatin1String("service")) {
            inService = false;
            int rank = 0;
            if (curType.contains(QLatin1String("WANIPConnection:")))
                rank = 2;
            else if (curType.contains(QLatin1String("WANPPPConnection:")))
                rank = 1;
            if (rank > bestRank && !curCtl.isEmpty()) {
                bestRank = rank;
                bestType = curType;
                bestCtl = curCtl;
            }
        }
    }
    if (r.hasError() || bestRank == 0)
        return false;

    const QUrl base = urlBase.isEmpty() ? location : QUrl(urlBase);
    const QUrl control = base.resolved(QUrl(bestCtl));
    const bool httpScheme = control.scheme() == QLatin1String("http")
                            || control.scheme() == QLatin1String("https");
    // Kötü niyetli bir cihaz SOAP isteğini başka bir sunucuya yönlendiremesin.
    if (!httpScheme || control.host() != location.host())
        return false;

    out.controlUrl = control;
    out.type = bestType;
    return true;
}

QString parseTag(const QByteArray &xml, const QString &tag)
{
    QXmlStreamReader r(xml);
    while (!r.atEnd()) {
        r.readNext();
        if (r.isStartElement() && r.name() == tag)
            return r.readElementText().trimmed();
    }

    // Bazı router'lar bozuk XML döndürür (tanımsız namespace öneki vb.); etiketi düz metin
    // olarak ara ki hata kodu / dış adres yine de okunabilsin.
    const QRegularExpression re(
        QStringLiteral("<(?:\\w+:)?%1(?:\\s[^>]*)?>([^<]*)</").arg(QRegularExpression::escape(tag)));
    const QRegularExpressionMatch m = re.match(QString::fromUtf8(xml));
    return m.hasMatch() ? m.captured(1).trimmed() : QString();
}

int parseFaultCode(const QByteArray &xml)
{
    const QString code = parseTag(xml, QStringLiteral("errorCode"));
    if (!code.isEmpty())
        return code.toInt();
    return xml.contains("Fault") ? -1 : 0;
}

QString headerValue(const QByteArray &httpText, const QByteArray &name)
{
    const QList<QByteArray> lines = httpText.split('\n');
    for (const QByteArray &raw : lines) {
        const QByteArray line = raw.trimmed();
        if (line.size() > name.size() && line[name.size()] == ':'
            && line.left(name.size()).toLower() == name.toLower())
            return QString::fromLatin1(line.mid(name.size() + 1)).trimmed();
    }
    return {};
}

bool isPrivateAddress(const QHostAddress &addr)
{
    bool ok = false;
    const quint32 v4 = addr.toIPv4Address(&ok);
    if (!ok)
        return false;
    const QHostAddress a(v4);
    return a.isInSubnet(QHostAddress(QStringLiteral("10.0.0.0")), 8)
           || a.isInSubnet(QHostAddress(QStringLiteral("172.16.0.0")), 12)
           || a.isInSubnet(QHostAddress(QStringLiteral("192.168.0.0")), 16)
           || a.isInSubnet(QHostAddress(QStringLiteral("100.64.0.0")), 10)
           || a.isInSubnet(QHostAddress(QStringLiteral("169.254.0.0")), 16);
}

} // namespace TkeUpnpProto

namespace {

QString describeFault(int fault)
{
    switch (fault) {
    case 718:
        return QStringLiteral("Bu port router'da başka bir cihaza yönlendirilmiş (718).");
    case 725:
        return QStringLiteral("Router bu yönlendirme süresini kabul etmedi (725).");
    case 729:
        return QStringLiteral("Router port yönlendirmeyi reddetti: çakışan kayıt (729).");
    default:
        return QStringLiteral("Router portu açmayı reddetti (hata %1).").arg(fault);
    }
}

const QString kNoRouterHint = QStringLiteral(
    "Router UPnP isteğine cevap vermedi. Router'da UPnP kapalı olabilir; "
    "portu (TCP ve UDP) router ayarlarından elle yönlendirebilirsin.");

} // namespace

TkeUpnp::TkeUpnp(QObject *parent)
    : QObject(parent)
{
    connect(&m_ssdp, &QUdpSocket::readyRead, this, &TkeUpnp::onSsdpReadyRead);

    m_discoveryTimeout.setSingleShot(true);
    m_discoveryTimeout.setInterval(3000);
    connect(&m_discoveryTimeout, &QTimer::timeout, this, [this] {
        if (m_busy && m_currentLocation.isEmpty())
            fail(m_lastError.isEmpty() ? kNoRouterHint : m_lastError);
    });

    // Süreli kayıt (lease) router'da sürekli kalıp ortalığı kirletmesin diye yenilenir.
    m_renewTimer.setInterval(25 * 60 * 1000);
    connect(&m_renewTimer, &QTimer::timeout, this, &TkeUpnp::renew);
}

TkeUpnp::~TkeUpnp() = default;

void TkeUpnp::beginOpen(quint16 port, const QString &description)
{
    m_port = port;
    m_description = description;
    m_lease = 3600;
    m_busy = true;
    m_cancelled = false;
    m_locations.clear();
    m_currentLocation.clear();
    m_nextLocation = 0;
    m_lastError.clear();
}

void TkeUpnp::open(quint16 port, const QString &description)
{
    beginOpen(port, description);
    startDiscovery();
}

void TkeUpnp::openAt(const QUrl &deviceDescription, quint16 port, const QString &description)
{
    beginOpen(port, description);
    m_locations << deviceDescription;
    tryNextLocation();
}

void TkeUpnp::startDiscovery()
{
    m_ssdp.close();
    if (!m_ssdp.bind(QHostAddress::AnyIPv4, 0)) {
        fail(QStringLiteral("Router aranamadı: ") + m_ssdp.errorString());
        return;
    }

    const QStringList targets = {
        QStringLiteral("urn:schemas-upnp-org:device:InternetGatewayDevice:1"),
        QStringLiteral("urn:schemas-upnp-org:device:InternetGatewayDevice:2"),
        QStringLiteral("upnp:rootdevice"),
    };

    bool sent = false;
    const auto ifaces = QNetworkInterface::allInterfaces();
    for (const QNetworkInterface &iface : ifaces) {
        const auto f = iface.flags();
        if (!(f & QNetworkInterface::IsUp) || !(f & QNetworkInterface::IsRunning)
            || !(f & QNetworkInterface::CanMulticast) || (f & QNetworkInterface::IsLoopBack))
            continue;

        bool hasV4 = false;
        for (const QNetworkAddressEntry &e : iface.addressEntries())
            hasV4 = hasV4 || e.ip().protocol() == QAbstractSocket::IPv4Protocol;
        if (!hasV4)
            continue;

        m_ssdp.setMulticastInterface(iface); // her ağ kartından ayrı ara (VPN/sanal kartlar karışmasın)
        for (const QString &st : targets)
            m_ssdp.writeDatagram(TkeUpnpProto::ssdpSearch(st),
                                 QHostAddress(QStringLiteral("239.255.255.250")), 1900);
        sent = true;
    }

    if (!sent) {
        fail(QStringLiteral("Ağ bağlantısı bulunamadı."));
        return;
    }
    m_discoveryTimeout.start();
}

void TkeUpnp::onSsdpReadyRead()
{
    while (m_ssdp.hasPendingDatagrams()) {
        const QByteArray data = m_ssdp.receiveDatagram().data();
        const QUrl loc(TkeUpnpProto::headerValue(data, "LOCATION"));
        if (!loc.isValid() || loc.scheme() != QLatin1String("http"))
            continue;
        // Yalnızca yerel ağdaki IP adreslerini kabul et (dışarıya istek yaptırılamasın).
        const QHostAddress host(loc.host());
        if (host.isNull() || !TkeUpnpProto::isPrivateAddress(host))
            continue;
        if (!m_locations.contains(loc))
            m_locations << loc;
    }
    if (m_busy && !m_cancelled && m_currentLocation.isEmpty())
        tryNextLocation();
}

void TkeUpnp::tryNextLocation()
{
    if (m_nextLocation >= m_locations.size()) {
        m_currentLocation.clear();
        // Keşif hâlâ sürüyorsa yeni cevap gelebilir; bitmişse pes et.
        if (!m_discoveryTimeout.isActive())
            fail(m_lastError.isEmpty() ? kNoRouterHint : m_lastError);
        return;
    }
    m_currentLocation = m_locations.at(m_nextLocation++);
    fetchDescription(m_currentLocation);
}

void TkeUpnp::fetchDescription(const QUrl &location)
{
    QNetworkRequest req(location);
    req.setTransferTimeout(4000);
    QNetworkReply *reply = m_nam.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, location] {
        const QByteArray data = reply->readAll();
        const bool netOk = reply->error() == QNetworkReply::NoError;
        reply->deleteLater();
        if (!m_busy || m_cancelled)
            return;

        if (!netOk || !TkeUpnpProto::parseDescription(data, location, m_service)) {
            m_lastError = QStringLiteral(
                "Router bulundu ama port yönlendirme servisi (WANIPConnection) yok.");
            m_currentLocation.clear();
            tryNextLocation();
            return;
        }
        mapPorts();
    });
}

void TkeUpnp::mapPorts()
{
    // Router'a hangi yerel adresten ulaştığımızı bul (birden çok ağ kartı olabilir).
    QUdpSocket probe;
    probe.connectToHost(m_service.controlUrl.host(), 9);
    bool ok = probe.waitForConnected(1000);
    bool v4 = false;
    const quint32 ip = ok ? probe.localAddress().toIPv4Address(&v4) : 0;
    if (!ok || !v4) {
        m_lastError = QStringLiteral("Bu bilgisayarın yerel adresi bulunamadı.");
        m_currentLocation.clear();
        tryNextLocation();
        return;
    }
    m_localIp = QHostAddress(ip).toString();

    addMapping(QStringLiteral("TCP"), [this](bool tcpOk, int tcpFault) {
        if (!tcpOk) {
            fail(describeFault(tcpFault));
            return;
        }
        addMapping(QStringLiteral("UDP"), [this](bool udpOk, int udpFault) {
            if (!udpOk) {
                fail(describeFault(udpFault)); // önce bildir (close() iptal bayrağını kaldırır)
                close();                       // yarım kalan TCP kaydını geri al
                return;
            }
            queryExternalIp();
        });
    });
}

void TkeUpnp::addMapping(const QString &protocol, std::function<void(bool, int)> done)
{
    soap(QStringLiteral("AddPortMapping"),
         {{QStringLiteral("NewRemoteHost"), QString()},
          {QStringLiteral("NewExternalPort"), QString::number(m_port)},
          {QStringLiteral("NewProtocol"), protocol},
          {QStringLiteral("NewInternalPort"), QString::number(m_port)},
          {QStringLiteral("NewInternalClient"), m_localIp},
          {QStringLiteral("NewEnabled"), QStringLiteral("1")},
          {QStringLiteral("NewPortMappingDescription"), m_description},
          {QStringLiteral("NewLeaseDuration"), QString::number(m_lease)}},
         [this, protocol, done](bool ok, int fault, const QByteArray &) {
             if (ok) {
                 if (!m_mappedProtocols.contains(protocol))
                     m_mappedProtocols << protocol;
                 if (m_cancelled) { // kullanıcı bu sırada vazgeçti: açılanı geri kapat
                     close();
                     return;
                 }
                 done(true, 0);
             } else if (fault == 725 && m_lease != 0) {
                 m_lease = 0; // router yalnızca kalıcı kayıt destekliyor
                 addMapping(protocol, done);
             } else {
                 done(false, fault);
             }
         });
}

void TkeUpnp::queryExternalIp()
{
    soap(QStringLiteral("GetExternalIPAddress"), {},
         [this](bool ok, int, const QByteArray &body) {
             succeed(ok ? TkeUpnpProto::parseTag(body, QStringLiteral("NewExternalIPAddress"))
                        : QString());
         });
}

void TkeUpnp::succeed(const QString &externalIp)
{
    if (!m_busy || m_cancelled)
        return;
    m_busy = false;
    m_discoveryTimeout.stop();
    m_ssdp.close();
    if (m_lease > 0)
        m_renewTimer.start();

    TkeUpnpResult r;
    r.ok = true;
    r.externalIp = externalIp;
    const QHostAddress addr(externalIp);
    r.privateExternal = !addr.isNull() && TkeUpnpProto::isPrivateAddress(addr);

    if (externalIp.isEmpty())
        r.message = QStringLiteral("Port router'da açıldı, ancak dış adres öğrenilemedi.");
    else if (r.privateExternal)
        r.message = QStringLiteral("Port router'da açıldı ama router'ın dış adresi (%1) özel bir "
                                   "aralıkta: operatörün CGNAT'ı olabilir, internetten "
                                   "ulaşılamayabilirsin.")
                        .arg(externalIp);
    else
        r.message = QStringLiteral("Port router'da açıldı. Dışarıdan bağlanmak için adres: %1:%2")
                        .arg(externalIp)
                        .arg(m_port);
    emit finished(r);
}

void TkeUpnp::fail(const QString &message)
{
    if (!m_busy || m_cancelled)
        return;
    m_busy = false;
    m_discoveryTimeout.stop();
    m_ssdp.close();

    TkeUpnpResult r;
    r.ok = false;
    r.message = message;
    emit finished(r);
}

void TkeUpnp::soap(const QString &action, const TkeUpnpProto::Args &args,
                   std::function<void(bool, int, const QByteArray &)> done)
{
    QNetworkRequest req(m_service.controlUrl);
    req.setHeader(QNetworkRequest::ContentTypeHeader,
                  QStringLiteral("text/xml; charset=\"utf-8\""));
    req.setRawHeader("SOAPAction", QStringLiteral("\"%1#%2\"").arg(m_service.type, action).toUtf8());
    req.setTransferTimeout(5000);

    QNetworkReply *reply = m_nam.post(req, TkeUpnpProto::buildSoap(m_service.type, action, args));
    connect(reply, &QNetworkReply::finished, this, [reply, done] {
        const QByteArray body = reply->readAll();
        const bool ok = reply->error() == QNetworkReply::NoError;
        reply->deleteLater();
        // Hata (HTTP 500) cevabının gövdesinde UPnP hata kodu bulunur.
        done(ok, ok ? 0 : TkeUpnpProto::parseFaultCode(body), body);
    });
}

void TkeUpnp::renew()
{
    const QStringList protocols = m_mappedProtocols;
    for (const QString &p : protocols)
        addMapping(p, [](bool, int) {});
}

void TkeUpnp::close()
{
    m_cancelled = true;
    m_renewTimer.stop();
    m_discoveryTimeout.stop();
    m_ssdp.close();

    const QStringList protocols = m_mappedProtocols;
    m_mappedProtocols.clear();
    for (const QString &p : protocols) {
        ++m_pendingDeletes;
        soap(QStringLiteral("DeletePortMapping"),
             {{QStringLiteral("NewRemoteHost"), QString()},
              {QStringLiteral("NewExternalPort"), QString::number(m_port)},
              {QStringLiteral("NewProtocol"), p}},
             [this](bool, int, const QByteArray &) {
                 if (--m_pendingDeletes == 0)
                     emit closed();
             });
    }
}

void TkeUpnp::closeBlocking(int timeoutMs)
{
    close();
    if (m_pendingDeletes == 0)
        return;

    QEventLoop loop;
    connect(this, &TkeUpnp::closed, &loop, &QEventLoop::quit);
    QTimer::singleShot(timeoutMs, &loop, &QEventLoop::quit);
    loop.exec();
}
