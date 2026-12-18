#include <QtTest>

#include <QTcpServer>
#include <QTcpSocket>

#include "net/tkeupnp.h"

using namespace TkeUpnpProto;

namespace {

// Gerçek bir router gibi davranan küçük HTTP sunucusu: cihaz tarifini verir, SOAP isteklerini
// kaydeder ve ayarlanan hataları döndürür.
class FakeRouter : public QObject
{
public:
    struct Request {
        QString action;
        QString protocol;
        QString lease;
        QString internalClient;
        QString externalPort;
    };

    FakeRouter()
    {
        m_server.listen(QHostAddress::LocalHost);
        connect(&m_server, &QTcpServer::newConnection, this, [this] {
            while (QTcpSocket *s = m_server.nextPendingConnection()) {
                connect(s, &QTcpSocket::readyRead, this, [this, s] { onReadyRead(s); });
                connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
            }
        });
    }

    QUrl descriptionUrl() const
    {
        return QUrl(QStringLiteral("http://127.0.0.1:%1/rootDesc.xml").arg(m_server.serverPort()));
    }

    QList<Request> requests;
    QString externalIp = QStringLiteral("203.0.113.7");
    bool onlyPermanentLeases = false; // süreli kayda 725 hatası ver
    bool conflict = false;            // AddPortMapping'e 718 hatası ver
    bool noWanService = false;        // tarifte WANIPConnection olmasın

    int count(const QString &action, const QString &protocol = QString()) const
    {
        int n = 0;
        for (const Request &r : requests)
            n += r.action == action && (protocol.isEmpty() || r.protocol == protocol);
        return n;
    }

private:
    void onReadyRead(QTcpSocket *s)
    {
        QByteArray &buf = m_buffers[s];
        buf += s->readAll();
        const int headerEnd = buf.indexOf("\r\n\r\n");
        if (headerEnd < 0)
            return;
        const QByteArray head = buf.left(headerEnd);
        const int len = headerValue(head, "Content-Length").toInt();
        if (buf.size() < headerEnd + 4 + len)
            return;
        const QByteArray body = buf.mid(headerEnd + 4, len);
        buf.clear();

        if (head.startsWith("GET")) {
            reply(s, 200, description());
            return;
        }

        QString action = headerValue(head, "SOAPAction");
        action.remove(QLatin1Char('"'));
        action = action.mid(action.indexOf(QLatin1Char('#')) + 1);

        Request r;
        r.action = action;
        r.protocol = parseTag(body, QStringLiteral("NewProtocol"));
        r.lease = parseTag(body, QStringLiteral("NewLeaseDuration"));
        r.internalClient = parseTag(body, QStringLiteral("NewInternalClient"));
        r.externalPort = parseTag(body, QStringLiteral("NewExternalPort"));
        requests << r;

        if (action == QLatin1String("AddPortMapping")) {
            if (conflict) {
                reply(s, 500, fault(718, QStringLiteral("ConflictInMappingEntry")));
                return;
            }
            if (onlyPermanentLeases && r.lease != QLatin1String("0")) {
                reply(s, 500, fault(725, QStringLiteral("OnlyPermanentLeasesSupported")));
                return;
            }
        }
        if (action == QLatin1String("GetExternalIPAddress")) {
            reply(s, 200,
                  envelope(QStringLiteral("<NewExternalIPAddress>%1</NewExternalIPAddress>")
                               .arg(externalIp)));
            return;
        }
        reply(s, 200, envelope(QString()));
    }

    QByteArray description() const
    {
        QString wan = noWanService ? QString() : QStringLiteral(
            "<service><serviceType>urn:schemas-upnp-org:service:WANIPConnection:1</serviceType>"
            "<controlURL>/ctl/IPConn</controlURL></service>");
        return QStringLiteral(
                   "<?xml version=\"1.0\"?><root xmlns=\"urn:schemas-upnp-org:device-1-0\">"
                   "<device><serviceList><service>"
                   "<serviceType>urn:schemas-upnp-org:service:WANCommonInterfaceConfig:1"
                   "</serviceType><controlURL>/ctl/CmnIfCfg</controlURL></service>%1"
                   "</serviceList></device></root>")
            .arg(wan)
            .toUtf8();
    }

    static QByteArray envelope(const QString &inner)
    {
        return QStringLiteral("<?xml version=\"1.0\"?><s:Envelope "
                              "xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\"><s:Body>"
                              "<u:Response xmlns:u=\"urn:x\">%1</u:Response></s:Body></s:Envelope>")
            .arg(inner)
            .toUtf8();
    }

    static QByteArray fault(int code, const QString &text)
    {
        return QStringLiteral(
                   "<?xml version=\"1.0\"?><s:Envelope "
                   "xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\"><s:Body><s:Fault>"
                   "<faultcode>s:Client</faultcode><faultstring>UPnPError</faultstring><detail>"
                   "<UPnPError xmlns=\"urn:schemas-upnp-org:control-1-0\"><errorCode>%1</errorCode>"
                   "<errorDescription>%2</errorDescription></UPnPError></detail></s:Fault>"
                   "</s:Body></s:Envelope>")
            .arg(code)
            .arg(text)
            .toUtf8();
    }

    static void reply(QTcpSocket *s, int status, const QByteArray &body)
    {
        s->write(QStringLiteral("HTTP/1.1 %1 X\r\nContent-Type: text/xml\r\n"
                                "Content-Length: %2\r\nConnection: close\r\n\r\n")
                     .arg(status)
                     .arg(body.size())
                     .toUtf8()
                 + body);
        s->disconnectFromHost();
    }

    QTcpServer m_server;
    QHash<QTcpSocket *, QByteArray> m_buffers;
};

constexpr quint16 kPort = 45454;

struct Outcome {
    bool done = false;
    TkeUpnpResult result;
};

void runOpen(TkeUpnp &up, FakeRouter &router, Outcome &out)
{
    QObject::connect(&up, &TkeUpnp::finished, &up, [&out](const TkeUpnpResult &r) {
        out.result = r;
        out.done = true;
    });
    up.openAt(router.descriptionUrl(), kPort, QStringLiteral("Talkie"));
}

} // namespace

class TstUpnp : public QObject
{
    Q_OBJECT

private slots:
    // ---- saf protokol fonksiyonları
    void parsesDescriptionAndResolvesControlUrl()
    {
        const QByteArray xml =
            "<root><URLBase></URLBase><device><serviceList>"
            "<service><serviceType>urn:schemas-upnp-org:service:WANCommonInterfaceConfig:1"
            "</serviceType><controlURL>/ctl/Cmn</controlURL></service>"
            "<service><serviceType>urn:schemas-upnp-org:service:WANIPConnection:1</serviceType>"
            "<controlURL>/ctl/IPConn</controlURL></service></serviceList></device></root>";
        Service s;
        QVERIFY(parseDescription(xml, QUrl("http://192.168.1.1:5000/rootDesc.xml"), s));
        QCOMPARE(s.controlUrl, QUrl("http://192.168.1.1:5000/ctl/IPConn"));
        QVERIFY(s.type.contains("WANIPConnection"));
    }

    void prefersWanIpOverPpp()
    {
        const QByteArray xml =
            "<root><device><serviceList>"
            "<service><serviceType>urn:schemas-upnp-org:service:WANPPPConnection:1</serviceType>"
            "<controlURL>/ppp</controlURL></service>"
            "<service><serviceType>urn:schemas-upnp-org:service:WANIPConnection:2</serviceType>"
            "<controlURL>/ip</controlURL></service></serviceList></device></root>";
        Service s;
        QVERIFY(parseDescription(xml, QUrl("http://10.0.0.1/d.xml"), s));
        QCOMPARE(s.controlUrl.path(), QString("/ip"));
    }

    void rejectsControlUrlOnAnotherHost()
    {
        const QByteArray xml =
            "<root><device><serviceList><service>"
            "<serviceType>urn:schemas-upnp-org:service:WANIPConnection:1</serviceType>"
            "<controlURL>http://evil.example.com/ctl</controlURL></service>"
            "</serviceList></device></root>";
        Service s;
        QVERIFY(!parseDescription(xml, QUrl("http://192.168.1.1:5000/d.xml"), s));
    }

    void rejectsGarbageDescription()
    {
        Service s;
        QVERIFY(!parseDescription("not xml at all <<<", QUrl("http://192.168.1.1/d.xml"), s));
        QVERIFY(!parseDescription("<root></root>", QUrl("http://192.168.1.1/d.xml"), s));
    }

    void soapEscapesValues()
    {
        const QByteArray body = buildSoap("urn:x", "AddPortMapping",
                                          {{"NewPortMappingDescription", "a<b>&\"c"}});
        QVERIFY(body.contains("a&lt;b&gt;&amp;&quot;c"));
        QVERIFY(body.contains("<u:AddPortMapping xmlns:u=\"urn:x\">"));
    }

    void parsesFaultsAndTags()
    {
        QCOMPARE(parseFaultCode("<s:Fault><detail><UPnPError><errorCode>718</errorCode>"
                                "</UPnPError></detail></s:Fault>"),
                 718);
        QCOMPARE(parseFaultCode("<s:Fault><faultcode>x</faultcode></s:Fault>"), -1);
        QCOMPARE(parseFaultCode("<ok/>"), 0);
        QCOMPARE(parseTag("<a><NewExternalIPAddress> 1.2.3.4 </NewExternalIPAddress></a>",
                          "NewExternalIPAddress"),
                 QString("1.2.3.4"));
    }

    void headerLookupIsCaseInsensitive()
    {
        const QByteArray http = "HTTP/1.1 200 OK\r\nCache-Control: max-age=120\r\n"
                                "location: http://192.168.1.1:5000/d.xml\r\nST: x\r\n\r\n";
        QCOMPARE(headerValue(http, "LOCATION"), QString("http://192.168.1.1:5000/d.xml"));
        QCOMPARE(headerValue(http, "Server"), QString());
    }

    void classifiesPrivateAddresses()
    {
        for (const char *ip : {"192.168.1.5", "10.1.2.3", "172.16.5.5", "172.31.255.1",
                               "100.64.1.1", "169.254.3.3"})
            QVERIFY2(isPrivateAddress(QHostAddress(QString(ip))), ip);
        for (const char *ip : {"8.8.8.8", "203.0.113.7", "172.32.0.1", "100.128.0.1", "11.0.0.1"})
            QVERIFY2(!isPrivateAddress(QHostAddress(QString(ip))), ip);
    }

    // ---- sahte router ile uçtan uca
    void opensTcpAndUdpAndReportsExternalIp()
    {
        FakeRouter router;
        TkeUpnp up;
        Outcome out;
        runOpen(up, router, out);
        QTRY_VERIFY_WITH_TIMEOUT(out.done, 5000);

        QVERIFY2(out.result.ok, qPrintable(out.result.message));
        QCOMPARE(out.result.externalIp, QString("203.0.113.7"));
        QVERIFY(!out.result.privateExternal);
        QVERIFY(out.result.message.contains("203.0.113.7:45454"));
        QVERIFY(up.isMapped());

        QCOMPARE(router.count("AddPortMapping", "TCP"), 1);
        QCOMPARE(router.count("AddPortMapping", "UDP"), 1);
        for (const auto &r : std::as_const(router.requests)) {
            if (r.action == "AddPortMapping") {
                QCOMPARE(r.externalPort, QString("45454"));
                QCOMPARE(r.internalClient, QString("127.0.0.1"));
                QCOMPARE(r.lease, QString("3600")); // süreli kayıt tercih edilir
            }
        }
    }

    void fallsBackToPermanentLease()
    {
        FakeRouter router;
        router.onlyPermanentLeases = true;
        TkeUpnp up;
        Outcome out;
        runOpen(up, router, out);
        QTRY_VERIFY_WITH_TIMEOUT(out.done, 5000);

        QVERIFY2(out.result.ok, qPrintable(out.result.message));
        QCOMPARE(router.count("AddPortMapping", "TCP"), 2); // 3600 reddedildi, 0 ile tekrar
        QCOMPARE(router.requests.last().action, QString("GetExternalIPAddress"));
        bool sawPermanent = false;
        for (const auto &r : std::as_const(router.requests))
            sawPermanent = sawPermanent || (r.action == "AddPortMapping" && r.lease == "0");
        QVERIFY(sawPermanent);
    }

    void reportsConflict()
    {
        FakeRouter router;
        router.conflict = true;
        TkeUpnp up;
        Outcome out;
        runOpen(up, router, out);
        QTRY_VERIFY_WITH_TIMEOUT(out.done, 5000);

        QVERIFY(!out.result.ok);
        QVERIFY2(out.result.message.contains("başka bir cihaza"), qPrintable(out.result.message));
        QVERIFY(!up.isMapped());
    }

    void warnsWhenExternalAddressIsPrivate()
    {
        FakeRouter router;
        router.externalIp = QStringLiteral("100.72.10.9"); // tipik CGNAT adresi
        TkeUpnp up;
        Outcome out;
        runOpen(up, router, out);
        QTRY_VERIFY_WITH_TIMEOUT(out.done, 5000);

        QVERIFY(out.result.ok);
        QVERIFY(out.result.privateExternal);
        QVERIFY(out.result.message.contains("CGNAT"));
    }

    void failsWhenRouterHasNoWanService()
    {
        FakeRouter router;
        router.noWanService = true;
        TkeUpnp up;
        Outcome out;
        runOpen(up, router, out);
        QTRY_VERIFY_WITH_TIMEOUT(out.done, 5000);

        QVERIFY(!out.result.ok);
        QVERIFY(out.result.message.contains("WANIPConnection"));
        QCOMPARE(router.count("AddPortMapping"), 0);
    }

    void failsWhenGatewayUnreachable()
    {
        TkeUpnp up;
        Outcome out;
        QObject::connect(&up, &TkeUpnp::finished, &up, [&out](const TkeUpnpResult &r) {
            out.result = r;
            out.done = true;
        });
        up.openAt(QUrl("http://127.0.0.1:9/none.xml"), kPort, "Talkie");
        QTRY_VERIFY_WITH_TIMEOUT(out.done, 8000);
        QVERIFY(!out.result.ok);
    }

    void closeRemovesBothMappings()
    {
        FakeRouter router;
        TkeUpnp up;
        Outcome out;
        runOpen(up, router, out);
        QTRY_VERIFY_WITH_TIMEOUT(out.done, 5000);
        QVERIFY(out.result.ok);

        up.closeBlocking(3000);
        QVERIFY(!up.isMapped());
        QCOMPARE(router.count("DeletePortMapping", "TCP"), 1);
        QCOMPARE(router.count("DeletePortMapping", "UDP"), 1);
    }

    void cancelBeforeFinishLeavesNothingBehind()
    {
        FakeRouter router;
        TkeUpnp up;
        Outcome out;
        runOpen(up, router, out);
        up.close(); // kullanıcı daha router cevap vermeden vazgeçti

        QTest::qWait(500);
        up.closeBlocking(3000);
        QVERIFY(!out.done); // iptal edilen işlem sonuç bildirmemeli
        QCOMPARE(router.count("AddPortMapping", "TCP"), router.count("DeletePortMapping", "TCP"));
        QCOMPARE(router.count("AddPortMapping", "UDP"), router.count("DeletePortMapping", "UDP"));
    }
};

QTEST_MAIN(TstUpnp)
#include "tst_upnp.moc"
