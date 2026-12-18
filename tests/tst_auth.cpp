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
        b.send({{"t", "hello"}, {"name", "replay"}, {"proof", QString::fromLatin1(proofA)}});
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
};

QTEST_MAIN(TstAuth)
#include "tst_auth.moc"
