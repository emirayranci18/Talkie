#include <QtTest>

#include <QJsonObject>
#include <QTcpSocket>

#include "core/tkeprotocol.h"
#include "net/tkeclient.h"
#include "net/tkehost.h"

namespace {

constexpr quint16 kPort = 45691;

// Host'a elle bağlanan, protokolü satır satır konuşan ham istemci.
struct RawPeer {
    QTcpSocket sock;
    QByteArray buf;
    QList<QJsonObject> msgs;

    void connectTo(quint16 port)
    {
        sock.connectToHost(QStringLiteral("127.0.0.1"), port);
        QObject::connect(&sock, &QTcpSocket::readyRead, &sock, [this] {
            buf += sock.readAll();
            int i;
            while ((i = buf.indexOf('\n')) >= 0) {
                msgs << TkeProtocol::decode(buf.left(i));
                buf.remove(0, i + 1);
            }
        });
    }
    QJsonObject find(const QString &type) const
    {
        for (const QJsonObject &m : msgs)
            if (m.value("t").toString() == type)
                return m;
        return {};
    }
    void send(const QJsonObject &o) { sock.write(TkeProtocol::encode(o)); }
};

// Verilen "challenge" satırını gönderen ve gelen her şeyi kaydeden sahte host (eski/uyumsuz host testi).
class FakeHost : public QObject
{
public:
    explicit FakeHost(const QJsonObject &challenge)
        : m_challenge(challenge)
    {
        m_server.listen(QHostAddress::LocalHost);
        connect(&m_server, &QTcpServer::newConnection, this, [this] {
            QTcpSocket *s = m_server.nextPendingConnection();
            connect(s, &QTcpSocket::readyRead, this, [this, s] { received += s->readAll(); });
            s->write(TkeProtocol::encode(m_challenge));
        });
    }
    quint16 port() const { return m_server.serverPort(); }
    QByteArray received;

private:
    QTcpServer m_server;
    QJsonObject m_challenge;
};

} // namespace

class TstAuth : public QObject
{
    Q_OBJECT

private slots:
    void proofIsDeterministicAndDependsOnBothInputs()
    {
        const QByteArray a = TkeProtocol::authProof("pw", "abc");
        QCOMPARE(a, TkeProtocol::authProof("pw", "abc"));
        QVERIFY(a != TkeProtocol::authProof("pw2", "abc"));
        QVERIFY(a != TkeProtocol::authProof("pw", "abd"));
        QVERIFY(!a.contains("pw")); // şifre kanıtta düz yazı olarak yok
        QCOMPARE(a.size(), 64);
    }

    void constantTimeCompare()
    {
        QVERIFY(TkeProtocol::constantTimeEquals("abc", "abc"));
        QVERIFY(!TkeProtocol::constantTimeEquals("abc", "abd"));
        QVERIFY(!TkeProtocol::constantTimeEquals("abc", "ab"));
        QVERIFY(TkeProtocol::constantTimeEquals("", ""));
    }

    void correctPasswordJoins()
    {
        TkeHost host;
        host.setPassword("gizli");
        QVERIFY(host.start(kPort));
        TkeClient c;
        bool welcomed = false, denied = false;
        connect(&c, &TkeClient::welcomed, this, [&] { welcomed = true; });
        connect(&c, &TkeClient::denied, this, [&] { denied = true; });
        c.connectToHost("127.0.0.1", kPort, "ali", "gizli");
        QTRY_VERIFY_WITH_TIMEOUT(welcomed, 3000);
        QVERIFY(!denied);
    }

    void wrongPasswordIsDeniedAndGetsNoSession()
    {
        TkeHost host;
        host.setPassword("gizli");
        QVERIFY(host.start(kPort));
        TkeClient c;
        QString reason;
        bool welcomed = false;
        connect(&c, &TkeClient::welcomed, this, [&] { welcomed = true; });
        connect(&c, &TkeClient::denied, this, [&](const QString &r) { reason = r; });
        c.connectToHost("127.0.0.1", kPort, "mallory", "yanlis");
        QTRY_VERIFY_WITH_TIMEOUT(!reason.isEmpty(), 3000);
        QVERIFY(!welcomed);
        QCOMPARE(c.selfId(), quint16(0));
        QCOMPARE(c.voiceToken(), quint32(0));
    }

    void emptyPasswordClientIsDeniedByPasswordProtectedHost()
    {
        TkeHost host;
        host.setPassword("gizli");
        QVERIFY(host.start(kPort));
        TkeClient c;
        bool denied = false;
        connect(&c, &TkeClient::denied, this, [&] { denied = true; });
        c.connectToHost("127.0.0.1", kPort, "x", "");
        QTRY_VERIFY_WITH_TIMEOUT(denied, 3000);
    }

    void openHostAcceptsAnyoneEvenWithPasswordTyped()
    {
        TkeHost host; // şifresiz oda
        QVERIFY(host.start(kPort));
        TkeClient c;
        bool welcomed = false;
        connect(&c, &TkeClient::welcomed, this, [&] { welcomed = true; });
        c.connectToHost("127.0.0.1", kPort, "x", "gereksiz");
        QTRY_VERIFY_WITH_TIMEOUT(welcomed, 3000);
    }

    void hostSendsFreshNoncePerConnection()
    {
        TkeHost host;
        host.setPassword("gizli");
        QVERIFY(host.start(kPort));
        RawPeer a, b;
        a.connectTo(kPort);
        b.connectTo(kPort);
        QTRY_VERIFY_WITH_TIMEOUT(!a.find("challenge").isEmpty() && !b.find("challenge").isEmpty(),
                                 3000);
        const QString na = a.find("challenge").value("nonce").toString();
        const QString nb = b.find("challenge").value("nonce").toString();
        QVERIFY(na.size() >= 16);
        QVERIFY(na != nb);
        QVERIFY(a.find("challenge").value("auth").toBool());
    }

    void proofFromAnotherConnectionIsRejected()
    {
        TkeHost host;
        host.setPassword("gizli");
        QVERIFY(host.start(kPort));
        RawPeer a, b;
        a.connectTo(kPort);
        b.connectTo(kPort);
        QTRY_VERIFY_WITH_TIMEOUT(!a.find("challenge").isEmpty() && !b.find("challenge").isEmpty(),
                                 3000);
        // a'nın nonce'u için doğru kanıt, b'nin bağlantısında geçersiz olmalı (tekrar saldırısı).
        const QByteArray proofA = TkeProtocol::authProof(
            "gizli", a.find("challenge").value("nonce").toString().toLatin1());
        b.send({{"t", "hello"}, {"name", "replay"}, {"proof", QString::fromLatin1(proofA)},
                {"proto", TkeProtocol::kProtocolVersion}});
        QTRY_VERIFY_WITH_TIMEOUT(!b.find("denied").isEmpty(), 3000);
        QVERIFY(b.find("welcome").isEmpty());
    }

    void noHelloNoAccess()
    {
        TkeHost host;
        host.setPassword("gizli");
        QVERIFY(host.start(kPort));
        RawPeer p;
        p.connectTo(kPort);
        QTRY_VERIFY_WITH_TIMEOUT(!p.find("challenge").isEmpty(), 3000);
        p.send({{"t", "chat"}, {"text", "merhaba"}});
        p.send({{"t", "voice"}, {"on", true}});
        QTest::qWait(300);
        QVERIFY(p.find("welcome").isEmpty());
        QVERIFY(p.find("chat").isEmpty()); // hello'suz bağlantı odadan hiçbir şey almaz
    }

    void repeatedWrongPasswordsLockTheAddressOut()
    {
        TkeHost host;
        host.setPassword("gizli");
        QVERIFY(host.start(kPort));

        for (int i = 0; i < TkeProtocol::kMaxAuthFailures; ++i) {
            TkeClient c;
            bool denied = false;
            connect(&c, &TkeClient::denied, this, [&] { denied = true; });
            c.connectToHost("127.0.0.1", kPort, "x", "yanlis");
            QTRY_VERIFY_WITH_TIMEOUT(denied, 3000);
        }

        // Artık doğru şifre bile kabul edilmemeli (kilitli): host bağlantıyı hemen keser.
        TkeClient c;
        bool welcomed = false;
        connect(&c, &TkeClient::welcomed, this, [&] { welcomed = true; });
        c.connectToHost("127.0.0.1", kPort, "ali", "gizli");
        QTest::qWait(500);
        QVERIFY(!welcomed);
    }

    void stoppingHostClearsLockout()
    {
        TkeHost host;
        host.setPassword("gizli");
        QVERIFY(host.start(kPort));
        for (int i = 0; i < TkeProtocol::kMaxAuthFailures; ++i) {
            TkeClient c;
            bool denied = false;
            connect(&c, &TkeClient::denied, this, [&] { denied = true; });
            c.connectToHost("127.0.0.1", kPort, "x", "yanlis");
            QTRY_VERIFY_WITH_TIMEOUT(denied, 3000);
        }
        host.stop();
        QVERIFY(host.start(kPort));
        TkeClient c;
        bool welcomed = false;
        connect(&c, &TkeClient::welcomed, this, [&] { welcomed = true; });
        c.connectToHost("127.0.0.1", kPort, "ali", "gizli");
        QTRY_VERIFY_WITH_TIMEOUT(welcomed, 3000);
    }

    // ---- sürüm uyumluluğu
    void oldClientWithoutProtoIsToldToUpdateNotAskedForPassword()
    {
        TkeHost host;
        host.setPassword("gizli");
        QVERIFY(host.start(kPort));
        RawPeer p;
        p.connectTo(kPort);
        QTRY_VERIFY_WITH_TIMEOUT(!p.find("challenge").isEmpty(), 3000);
        p.send({{"t", "hello"}, {"name", "eski"}}); // proto alanı yok = eski sürüm
        QTRY_VERIFY_WITH_TIMEOUT(!p.find("denied").isEmpty(), 3000);
        const QJsonObject d = p.find("denied");
        QCOMPARE(d.value("code").toString(), QString("version"));
        QVERIFY2(d.value("reason").toString().contains("Güncel"), qPrintable(d.value("reason").toString()));
        QVERIFY(p.find("welcome").isEmpty());
    }

    void futureClientIsToldTheHostIsOlder()
    {
        TkeHost host;
        QVERIFY(host.start(kPort));
        RawPeer p;
        p.connectTo(kPort);
        QTRY_VERIFY_WITH_TIMEOUT(!p.find("challenge").isEmpty(), 3000);
        p.send({{"t", "hello"}, {"name", "yeni"}, {"proto", TkeProtocol::kProtocolVersion + 5},
                {"version", "9.9.9"}});
        QTRY_VERIFY_WITH_TIMEOUT(!p.find("denied").isEmpty(), 3000);
        QVERIFY2(p.find("denied").value("reason").toString().contains("eski"),
                 qPrintable(p.find("denied").value("reason").toString()));
        QVERIFY(p.find("welcome").isEmpty());
    }

    void versionMismatchDoesNotCountAsPasswordFailure()
    {
        TkeHost host;
        host.setPassword("gizli");
        QVERIFY(host.start(kPort));
        for (int i = 0; i < TkeProtocol::kMaxAuthFailures + 2; ++i) {
            RawPeer p;
            p.connectTo(kPort);
            QTRY_VERIFY_WITH_TIMEOUT(!p.find("challenge").isEmpty(), 3000);
            p.send({{"t", "hello"}, {"name", "eski"}});
            QTRY_VERIFY_WITH_TIMEOUT(!p.find("denied").isEmpty(), 3000);
        }
        // Eski sürümlerin tekrar tekrar denemesi adresi kilitlememeli: doğru şifreli yeni istemci girer.
        TkeClient c;
        bool welcomed = false;
        connect(&c, &TkeClient::welcomed, this, [&] { welcomed = true; });
        c.connectToHost("127.0.0.1", kPort, "ali", "gizli");
        QTRY_VERIFY_WITH_TIMEOUT(welcomed, 3000);
    }

    void clientRefusesAnOldHostWithoutSendingHello()
    {
        FakeHost old({{"t", "challenge"}, {"nonce", "abcd"}, {"auth", false}}); // proto yok
        TkeClient c;
        QString reason;
        bool welcomed = false;
        connect(&c, &TkeClient::denied, this, [&](const QString &r) { reason = r; });
        connect(&c, &TkeClient::welcomed, this, [&] { welcomed = true; });
        c.connectToHost("127.0.0.1", old.port(), "ali", "");
        QTRY_VERIFY_WITH_TIMEOUT(!reason.isEmpty(), 3000);
        QVERIFY2(reason.contains("eski"), qPrintable(reason));
        QVERIFY(!welcomed);
        QTest::qWait(200);
        QVERIFY2(old.received.isEmpty(), "uyumsuz host'a ad/şifre kanıtı gönderilmemeli");
    }

    void clientRefusesANewerHostAndSaysToUpdate()
    {
        FakeHost future({{"t", "challenge"}, {"nonce", "abcd"}, {"auth", false},
                         {"proto", TkeProtocol::kProtocolVersion + 3}, {"version", "5.0.0"}});
        TkeClient c;
        QString reason;
        connect(&c, &TkeClient::denied, this, [&](const QString &r) { reason = r; });
        c.connectToHost("127.0.0.1", future.port(), "ali", "");
        QTRY_VERIFY_WITH_TIMEOUT(!reason.isEmpty(), 3000);
        QVERIFY2(reason.contains("Güncel") && reason.contains("5.0.0"), qPrintable(reason));
        QTest::qWait(200);
        QVERIFY(future.received.isEmpty());
    }

    void challengeAdvertisesProtocolAndVersion()
    {
        TkeHost host;
        QVERIFY(host.start(kPort));
        RawPeer p;
        p.connectTo(kPort);
        QTRY_VERIFY_WITH_TIMEOUT(!p.find("challenge").isEmpty(), 3000);
        const QJsonObject c = p.find("challenge");
        QCOMPARE(c.value("proto").toInt(), TkeProtocol::kProtocolVersion);
        QVERIFY(!c.value("version").toString().isEmpty());
    }
};

QTEST_MAIN(TstAuth)
#include "tst_auth.moc"
