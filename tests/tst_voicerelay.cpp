#include <QtTest>

#include <QNetworkDatagram>
#include <QUdpSocket>

#include "core/tkevoicepacket.h"
#include "net/tkeclient.h"
#include "net/tkehost.h"

namespace {

constexpr quint16 kPort = 47311;

// Gerçek bir TkeClient (TCP) + ham UDP soketi: ses motoru olmadan relay'i sınar.
struct Member {
    explicit Member(const QString &name)
    {
        QObject::connect(&client, &TkeClient::welcomed,
                         [this](const QString &, quint16 i, quint32 t) {
                             id = i;
                             token = t;
                         });
        QObject::connect(&client, &TkeClient::usersChanged,
                         [this](const QList<TkeUserInfo> &u) { users = u; });
        client.connectToHost(QStringLiteral("127.0.0.1"), kPort, name);
    }

    bool listedInVoice() const
    {
        for (const TkeUserInfo &u : users) {
            if (u.id == id)
                return u.inVoice;
        }
        return false;
    }

    void registerUdp(quint32 withToken)
    {
        udp.connectToHost(QHostAddress::LocalHost, kPort);
        udp.write(TkeVoice::encodeRegister(id, withToken));
    }

    TkeClient client;
    QUdpSocket udp;
    quint16 id = 0;
    quint32 token = 0;
    QList<TkeUserInfo> users;
};

QByteArray frame(char fill)
{
    return QByteArray(TkeVoice::kFrameBytes, fill);
}

} // namespace

class TstVoiceRelay : public QObject
{
    Q_OBJECT

private slots:
    void init()
    {
        m_host = new TkeHost;
        QVERIFY2(m_host->start(kPort), qPrintable(m_host->errorString()));
    }

    void cleanup()
    {
        delete m_host;
        m_host = nullptr;
    }

    void packetRoundTrip()
    {
        const QByteArray audio = TkeVoice::encodeAudio(7, 65535, frame('x'));
        TkeVoice::Header h;
        QVERIFY(TkeVoice::parseHeader(audio, h));
        QCOMPARE(h.type, TkeVoice::Audio);
        QCOMPARE(h.senderId, quint16(7));
        QCOMPARE(h.seq, quint16(65535));

        const QByteArray reg = TkeVoice::encodeRegister(3, 0xDEADBEEF);
        QVERIFY(TkeVoice::parseHeader(reg, h));
        QCOMPARE(h.type, TkeVoice::Register);
        QCOMPARE(TkeVoice::readToken(reg), quint32(0xDEADBEEF));

        QVERIFY(!TkeVoice::parseHeader(QByteArray("short"), h));
        QByteArray bad = audio;
        bad[0] = 0;
        QVERIFY(!TkeVoice::parseHeader(bad, h));
    }

    void relaysAudioToOthersOnly()
    {
        Member a(QStringLiteral("a")), b(QStringLiteral("b")), c(QStringLiteral("c"));
        QTRY_VERIFY(a.id && b.id && c.id);
        QVERIFY(a.id != b.id && b.id != c.id);

        // c ses odasına katılmıyor (yalnızca metin)
        a.client.setVoiceActive(true);
        b.client.setVoiceActive(true);
        QTRY_VERIFY(a.listedInVoice() && b.listedInVoice());
        QVERIFY(!c.listedInVoice());

        a.registerUdp(a.token);
        b.registerUdp(b.token);
        c.registerUdp(c.token); // sese katılmadığı için kayıt reddedilmeli
        QTest::qWait(150);

        const QByteArray pkt = TkeVoice::encodeAudio(a.id, 1, frame('A'));
        a.udp.write(pkt);

        QTRY_VERIFY(b.udp.hasPendingDatagrams());
        QCOMPARE(b.udp.receiveDatagram().data(), pkt);

        QTest::qWait(150);
        QVERIFY2(!a.udp.hasPendingDatagrams(), "gönderen kendi sesini geri almamalı");
        QVERIFY2(!c.udp.hasPendingDatagrams(), "sese katılmayan ses almamalı");
    }

    void rejectsWrongToken()
    {
        Member a(QStringLiteral("a")), b(QStringLiteral("b"));
        QTRY_VERIFY(a.id && b.id);
        a.client.setVoiceActive(true);
        b.client.setVoiceActive(true);
        QTRY_VERIFY(a.listedInVoice() && b.listedInVoice());

        a.registerUdp(a.token ^ 0xFFFFu); // yanlış token
        b.registerUdp(b.token);
        QTest::qWait(150);

        a.udp.write(TkeVoice::encodeAudio(a.id, 1, frame('A')));
        QTest::qWait(200);
        QVERIFY2(!b.udp.hasPendingDatagrams(), "kaydı reddedilen kişinin sesi iletilmemeli");
    }

    void rejectsSpoofedSender()
    {
        Member a(QStringLiteral("a")), b(QStringLiteral("b"));
        QTRY_VERIFY(a.id && b.id);
        a.client.setVoiceActive(true);
        b.client.setVoiceActive(true);
        QTRY_VERIFY(a.listedInVoice() && b.listedInVoice());
        a.registerUdp(a.token);
        b.registerUdp(b.token);
        QTest::qWait(150);

        // Saldırgan: a'nın id'siyle ama başka bir UDP portundan ses yolluyor.
        QUdpSocket attacker;
        attacker.connectToHost(QHostAddress::LocalHost, kPort);
        attacker.write(TkeVoice::encodeAudio(a.id, 1, frame('X')));
        QTest::qWait(200);
        QVERIFY2(!b.udp.hasPendingDatagrams(), "başkası adına gönderilen ses iletilmemeli");

        // Gerçek a'nın sesi hâlâ geçiyor
        const QByteArray pkt = TkeVoice::encodeAudio(a.id, 2, frame('A'));
        a.udp.write(pkt);
        QTRY_VERIFY(b.udp.hasPendingDatagrams());
        QCOMPARE(b.udp.receiveDatagram().data(), pkt);
    }

    void leavingVoiceStopsRelay()
    {
        Member a(QStringLiteral("a")), b(QStringLiteral("b"));
        QTRY_VERIFY(a.id && b.id);
        a.client.setVoiceActive(true);
        b.client.setVoiceActive(true);
        QTRY_VERIFY(a.listedInVoice() && b.listedInVoice());
        a.registerUdp(a.token);
        b.registerUdp(b.token);
        QTest::qWait(150);

        b.client.setVoiceActive(false);
        QTRY_VERIFY(!b.listedInVoice());

        a.udp.write(TkeVoice::encodeAudio(a.id, 1, frame('A')));
        QTest::qWait(200);
        QVERIFY2(!b.udp.hasPendingDatagrams(), "sesten ayrılan paket almamalı");
    }

private:
    TkeHost *m_host = nullptr;
};

QTEST_MAIN(TstVoiceRelay)
#include "tst_voicerelay.moc"
