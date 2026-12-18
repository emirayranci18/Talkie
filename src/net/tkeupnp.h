#ifndef TKEUPNP_H
#define TKEUPNP_H

#include <QHostAddress>
#include <QList>
#include <QNetworkAccessManager>
#include <QObject>
#include <QPair>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QUdpSocket>
#include <QUrl>
#include <functional>

// UPnP (IGD) ile router'a "şu portu bu bilgisayara yönlendir" dedirir. Dış kütüphane yok:
// SSDP ile router bulunur (UDP multicast), cihaz tarifi HTTP ile okunur, SOAP ile port açılır.
struct TkeUpnpResult {
    bool ok = false;
    QString externalIp;           // router'ın dış adresi (biliniyorsa)
    bool privateExternal = false; // dış adres özel aralıkta: operatör CGNAT yapıyor olabilir
    QString message;              // kullanıcıya gösterilecek özet (Türkçe)
};

namespace TkeUpnpProto {

struct Service {
    QUrl controlUrl;
    QString type; // örn. urn:schemas-upnp-org:service:WANIPConnection:1
};

using Args = QList<QPair<QString, QString>>;

QByteArray ssdpSearch(const QString &searchTarget);
QByteArray buildSoap(const QString &serviceType, const QString &action, const Args &args);

// Cihaz tarifinden WANIPConnection / WANPPPConnection servisini bulur.
// controlURL'in sunucusu tarifin sunucusuyla aynı değilse reddeder.
bool parseDescription(const QByteArray &xml, const QUrl &location, Service &out);

int parseFaultCode(const QByteArray &xml);                      // 0: hata yok
QString parseTag(const QByteArray &xml, const QString &tag);    // ilk <tag>metin</tag>
QString headerValue(const QByteArray &httpText, const QByteArray &name);
bool isPrivateAddress(const QHostAddress &a); // RFC1918, CGNAT (100.64/10), link-local

} // namespace TkeUpnpProto

class TkeUpnp : public QObject
{
    Q_OBJECT

public:
    explicit TkeUpnp(QObject *parent = nullptr);
    ~TkeUpnp() override;

    // Router'ı bulup TCP ve UDP için `port`'u bu bilgisayara yönlendirir. Sonuç finished() ile.
    void open(quint16 port, const QString &description);
    // Router'ın cihaz tarifi adresi biliniyorsa aramayı atlar (testler için de kullanılır).
    void openAt(const QUrl &deviceDescription, quint16 port, const QString &description);

    // Yönlendirmeyi kaldırır. closeBlocking, uygulama kapanırken silmelerin bitmesini bekler.
    void close();
    void closeBlocking(int timeoutMs = 1500);

    bool isMapped() const { return !m_mappedProtocols.isEmpty(); }

signals:
    void finished(const TkeUpnpResult &result);
    void closed();

private:
    void beginOpen(quint16 port, const QString &description);
    void startDiscovery();
    void onSsdpReadyRead();
    void tryNextLocation();
    void fetchDescription(const QUrl &location);
    void mapPorts();
    void addMapping(const QString &protocol, std::function<void(bool ok, int fault)> done);
    void queryExternalIp();
    void fail(const QString &message);
    void succeed(const QString &externalIp);
    void soap(const QString &action, const TkeUpnpProto::Args &args,
              std::function<void(bool ok, int fault, const QByteArray &body)> done);
    void renew();

    QNetworkAccessManager m_nam;
    QUdpSocket m_ssdp;
    QTimer m_discoveryTimeout;
    QTimer m_renewTimer;

    QList<QUrl> m_locations;
    QUrl m_currentLocation;
    int m_nextLocation = 0;
    TkeUpnpProto::Service m_service;
    QString m_localIp;
    QString m_lastError;

    quint16 m_port = 0;
    QString m_description;
    int m_lease = 3600; // saniye; router yalnızca kalıcı kayıt destekliyorsa 0'a düşer
    bool m_busy = false;       // open() başladı, sonuç henüz bildirilmedi
    bool m_cancelled = false;  // close() çağrıldı; uçuştaki istekler sonuç bildirmemeli
    QStringList m_mappedProtocols; // router'da gerçekten açılmış olanlar (TCP/UDP)
    int m_pendingDeletes = 0;
};

#endif // TKEUPNP_H
