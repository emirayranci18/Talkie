#include <QtTest>

#include <cmath>

#include "audio/tkeopus.h"
#include "core/tkevoicepacket.h"

namespace {

// 440 Hz sinüs; frameIndex ile faz süreklidir (çerçeveler art arda dizilince kesinti olmaz).
QByteArray tone(int frameIndex, double amplitude = 0.4)
{
    QByteArray f(TkeVoice::kFrameBytes, 0);
    auto *s = reinterpret_cast<qint16 *>(f.data());
    for (int i = 0; i < TkeVoice::kFrameSamples; ++i) {
        const int n = frameIndex * TkeVoice::kFrameSamples + i;
        s[i] = qint16(amplitude * 32767.0 * std::sin(2.0 * M_PI * 440.0 * n / TkeVoice::kSampleRate));
    }
    return f;
}

double rms(const QByteArray &pcm)
{
    const auto *s = reinterpret_cast<const qint16 *>(pcm.constData());
    const int n = int(pcm.size() / 2);
    double sum = 0;
    for (int i = 0; i < n; ++i)
        sum += (s[i] / 32768.0) * (s[i] / 32768.0);
    return std::sqrt(sum / n);
}

} // namespace

class TstOpus : public QObject
{
    Q_OBJECT

private slots:
    void encodesMuchSmallerThanPcm()
    {
        TkeOpusEncoder enc;
        QVERIFY(enc.isValid());
        qint64 total = 0;
        for (int i = 0; i < 50; ++i) {
            const QByteArray p = enc.encode(tone(i));
            QVERIFY(!p.isEmpty());
            QVERIFY(p.size() <= TkeVoice::kMaxOpusPacketBytes);
            total += p.size();
        }
        // Ham PCM 640 bayt/çerçeve; Opus'un en az 5 kat küçük olması beklenir.
        QVERIFY2(total / 50 < 128, qPrintable(QString::number(total / 50)));
    }

    void roundTripKeepsTheSignal()
    {
        TkeOpusEncoder enc;
        TkeOpusDecoder dec;
        double outRms = 0;
        for (int i = 0; i < 30; ++i) {
            const QByteArray pcm = dec.decode(enc.encode(tone(i)));
            QCOMPARE(pcm.size(), TkeVoice::kFrameBytes);
            outRms = rms(pcm);
        }
        const double inRms = rms(tone(30));
        QVERIFY2(std::abs(outRms - inRms) < 0.1 * inRms, qPrintable(QString::number(outRms)));
    }

    void rejectsWrongInput()
    {
        TkeOpusEncoder enc;
        QVERIFY(enc.encode(QByteArray(100, 0)).isEmpty());
        QVERIFY(enc.encode(QByteArray()).isEmpty());

        TkeOpusDecoder dec;
        QVERIFY(dec.decode(QByteArray()).isEmpty());
        QVERIFY(dec.decode(QByteArray(2000, 'x')).isEmpty()); // maksimum boyutu aşar
        // Rastgele bayt çöpü çökmeden ya reddedilir ya da bir çerçeve döner.
        for (int i = 0; i < 200; ++i) {
            QByteArray junk(1 + (i % 60), 0);
            for (char &c : junk)
                c = char(QRandomGenerator::global()->bounded(256));
            const QByteArray out = dec.decode(junk);
            QVERIFY(out.isEmpty() || out.size() == TkeVoice::kFrameBytes);
        }
    }

    void receiverOrdersAndDropsDuplicates()
    {
        TkeOpusEncoder enc;
        TkeOpusReceiver rx;
        QList<QByteArray> pk;
        for (int i = 0; i < 4; ++i)
            pk << enc.encode(tone(i));

        QCOMPARE(rx.receive(10, pk[0], 0).size(), 1);
        QCOMPARE(rx.receive(11, pk[1], 20).size(), 1);
        QCOMPARE(rx.receive(11, pk[1], 21).size(), 0); // tekrar
        QCOMPARE(rx.receive(10, pk[0], 22).size(), 0); // geç gelen eski paket
        QCOMPARE(rx.receive(12, pk[2], 40).size(), 1);
    }

    void recoversOneLostPacketWithFec()
    {
        TkeOpusEncoder enc;
        TkeOpusReceiver rx;
        QList<QByteArray> pk;
        for (int i = 0; i < 6; ++i)
            pk << enc.encode(tone(i));

        rx.receive(100, pk[0], 0);
        rx.receive(101, pk[1], 20);
        // 102 kayboldu; 103 gelince hem 102 (yedekten) hem 103 çıkmalı.
        const auto frames = rx.receive(103, pk[3], 60);
        QCOMPARE(frames.size(), 2);
        QCOMPARE(frames[0].seq, quint16(102));
        QCOMPARE(frames[1].seq, quint16(103));
        for (const auto &f : frames)
            QCOMPARE(f.pcm.size(), TkeVoice::kFrameBytes);
    }

    void concealsLongerGaps()
    {
        TkeOpusEncoder enc;
        TkeOpusReceiver rx;
        QList<QByteArray> pk;
        for (int i = 0; i < 8; ++i)
            pk << enc.encode(tone(i));

        rx.receive(1, pk[0], 0);
        const auto frames = rx.receive(4, pk[3], 60); // 2 ve 3 kayıp
        QCOMPARE(frames.size(), 3);
        QCOMPARE(frames[0].seq, quint16(2));
        QCOMPARE(frames[1].seq, quint16(3));
        QCOMPARE(frames[2].seq, quint16(4));
    }

    void tooManyLostPacketsJustResyncs()
    {
        TkeOpusEncoder enc;
        TkeOpusReceiver rx;
        const QByteArray a = enc.encode(tone(0));
        const QByteArray b = enc.encode(tone(1));
        rx.receive(1, a, 0);
        const auto frames = rx.receive(1 + TkeOpusReceiver::kMaxRecover + 5, b, 400);
        QCOMPARE(frames.size(), 1); // telafi yok, yalnızca yeni paket
    }

    void sequenceNumberWrapsAround()
    {
        TkeOpusEncoder enc;
        TkeOpusReceiver rx;
        QCOMPARE(rx.receive(65534, enc.encode(tone(0)), 0).size(), 1);
        QCOMPARE(rx.receive(65535, enc.encode(tone(1)), 20).size(), 1);
        QCOMPARE(rx.receive(0, enc.encode(tone(2)), 40).size(), 1);
        QCOMPARE(rx.receive(1, enc.encode(tone(3)), 60).size(), 1);
        QCOMPARE(rx.receive(65535, enc.encode(tone(1)), 61).size(), 0); // eski sayılır
    }

    void newSpeechAfterSilenceAcceptsRestartedSequence()
    {
        TkeOpusEncoder enc;
        TkeOpusReceiver rx;
        rx.receive(500, enc.encode(tone(0)), 0);
        rx.receive(501, enc.encode(tone(1)), 20);
        // 3 sn sessizlik, gönderen yeniden başlayıp sayacı sıfırladı
        QCOMPARE(rx.receive(0, enc.encode(tone(2)), 3000).size(), 1);
        QCOMPARE(rx.receive(1, enc.encode(tone(3)), 3020).size(), 1);
    }

    void corruptPacketIsIgnoredByReceiver()
    {
        TkeOpusReceiver rx;
        QVERIFY(rx.receive(1, QByteArray(), 0).isEmpty());
        QVERIFY(rx.receive(2, QByteArray(3000, 'x'), 10).isEmpty());
    }

    void headerCarriesCodec()
    {
        const QByteArray p = TkeVoice::encodeAudio(5, 9, QByteArray("abc"), TkeVoice::Opus);
        TkeVoice::Header h;
        QVERIFY(TkeVoice::parseHeader(p, h));
        QCOMPARE(h.codec, TkeVoice::Opus);
        QCOMPARE(h.senderId, quint16(5));
        QCOMPARE(h.seq, quint16(9));
        QCOMPARE(p.size(), TkeVoice::kHeaderBytes + 3);
    }
};

QTEST_APPLESS_MAIN(TstOpus)
#include "tst_opus.moc"
