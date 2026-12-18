#include <QtTest>

#include <cstring>

#include "audio/tkemixerdevice.h"
#include "core/tkevoicepacket.h"

namespace {

// Tüm örnekleri `value` olan tam bir çerçeve.
QByteArray frame(qint16 value)
{
    QByteArray f(TkeVoice::kFrameBytes, 0);
    for (int i = 0; i < TkeVoice::kFrameSamples; ++i)
        std::memcpy(f.data() + i * int(sizeof(qint16)), &value, sizeof(value));
    return f;
}

qint16 sampleAt(const QByteArray &b, int i)
{
    qint16 v;
    std::memcpy(&v, b.constData() + i * int(sizeof(qint16)), sizeof(v));
    return v;
}

QByteArray readFrames(TkeMixerDevice &m, int frames)
{
    return m.read(qint64(frames) * TkeVoice::kFrameBytes);
}

} // namespace

class TstMixer : public QObject
{
    Q_OBJECT

private slots:
    void silenceWhenEmpty()
    {
        TkeMixerDevice m;
        const QByteArray out = readFrames(m, 2);
        QCOMPARE(out.size(), 2 * TkeVoice::kFrameBytes); // akış hiç kesilmemeli
        QCOMPARE(out, QByteArray(out.size(), 0));
    }

    void waitsForPrebufferThenPlays()
    {
        TkeMixerDevice m;
        // 2 çerçeve henüz yeterli değil (3 gerekir), sessizlik gelmeli
        m.pushFrame(1, 0, frame(1000));
        m.pushFrame(1, 1, frame(1000));
        QCOMPARE(sampleAt(readFrames(m, 1), 0), qint16(0));

        m.pushFrame(1, 2, frame(1000)); // 3. çerçeve: çalmaya başlar
        const QByteArray out = readFrames(m, 1);
        QCOMPARE(sampleAt(out, 0), qint16(1000));
        QCOMPARE(sampleAt(out, TkeVoice::kFrameSamples - 1), qint16(1000));
    }

    void mixesSpeakersBySumming()
    {
        TkeMixerDevice m;
        for (quint16 s = 0; s < 3; ++s) {
            m.pushFrame(1, s, frame(1000));
            m.pushFrame(2, s, frame(2000));
        }
        QCOMPARE(sampleAt(readFrames(m, 1), 5), qint16(3000));
    }

    void clipsInsteadOfWrapping()
    {
        TkeMixerDevice m;
        for (quint16 s = 0; s < 3; ++s) {
            m.pushFrame(1, s, frame(30000));
            m.pushFrame(2, s, frame(30000));
        }
        QCOMPARE(sampleAt(readFrames(m, 1), 0), qint16(32767));
    }

    void dropsLateAndDuplicatePackets()
    {
        TkeMixerDevice m;
        m.pushFrame(1, 5, frame(100));
        m.pushFrame(1, 5, frame(999)); // tekrar
        m.pushFrame(1, 4, frame(999)); // geç gelen
        m.pushFrame(1, 6, frame(200));
        m.pushFrame(1, 7, frame(300));

        const QByteArray out = readFrames(m, 3);
        QCOMPARE(sampleAt(out, 0), qint16(100));
        QCOMPARE(sampleAt(out, TkeVoice::kFrameSamples), qint16(200));
        QCOMPARE(sampleAt(out, 2 * TkeVoice::kFrameSamples), qint16(300));
    }

    void handlesSequenceWraparound()
    {
        TkeMixerDevice m;
        m.pushFrame(1, 65534, frame(1));
        m.pushFrame(1, 65535, frame(2));
        m.pushFrame(1, 0, frame(3)); // 16 bit sarma: kabul edilmeli
        const QByteArray out = readFrames(m, 3);
        QCOMPARE(sampleAt(out, 0), qint16(1));
        QCOMPARE(sampleAt(out, TkeVoice::kFrameSamples), qint16(2));
        QCOMPARE(sampleAt(out, 2 * TkeVoice::kFrameSamples), qint16(3));
    }

    void playsTailOfShortBurst()
    {
        TkeMixerDevice m;
        m.pushFrame(1, 0, frame(500)); // 3'ten az: konuşmanın kuyruğu
        m.pushFrame(1, 1, frame(500));
        QCOMPARE(sampleAt(readFrames(m, 1), 0), qint16(0)); // henüz bekliyor

        QTest::qWait(90); // yeni paket gelmedi: kalanlar çalınmalı
        QCOMPARE(sampleAt(readFrames(m, 1), 0), qint16(500));
        QCOMPARE(sampleAt(readFrames(m, 1), 0), qint16(500));
        QCOMPARE(sampleAt(readFrames(m, 1), 0), qint16(0)); // bitti, sessizlik
    }

    void limitsQueuedLatency()
    {
        TkeMixerDevice m;
        for (quint16 s = 0; s < 30; ++s)
            m.pushFrame(1, s, frame(qint16(s + 1)));

        // En fazla kMaxQueuedFrames kaldı; en eski çerçeveler atıldı (30 - 10 = 20 → ilk değer 21)
        QCOMPARE(sampleAt(readFrames(m, 1), 0), qint16(30 - TkeMixerDevice::kMaxQueuedFrames + 1));
    }

    void restartedSenderIsAcceptedAgain()
    {
        TkeMixerDevice m;
        for (quint16 s = 100; s < 103; ++s)
            m.pushFrame(1, s, frame(7));
        readFrames(m, 3);

        QTest::qWait(1100); // gönderen sustu, sonra yeniden katıldı (sıra no 0'dan başlar)
        for (quint16 s = 0; s < 3; ++s)
            m.pushFrame(1, s, frame(9));
        QCOMPARE(sampleAt(readFrames(m, 1), 0), qint16(9));
    }

    void clearDropsEverything()
    {
        TkeMixerDevice m;
        for (quint16 s = 0; s < 3; ++s)
            m.pushFrame(1, s, frame(1000));
        m.clear();
        QCOMPARE(sampleAt(readFrames(m, 1), 0), qint16(0));
    }
};

QTEST_MAIN(TstMixer)
#include "tst_mixer.moc"
