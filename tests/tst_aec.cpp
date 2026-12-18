#include <QtTest>

#include <QThread>
#include <atomic>
#include <cmath>
#include <random>
#include <vector>

#include "audio/tkeechocanceller.h"
#include "core/tkevoicepacket.h"

namespace {

constexpr int kFrames = 500; // 10 sn

double rms(const QByteArray &pcm)
{
    const auto *s = reinterpret_cast<const qint16 *>(pcm.constData());
    const int n = int(pcm.size() / 2);
    double sum = 0;
    for (int i = 0; i < n; ++i)
        sum += (s[i] / 32768.0) * (s[i] / 32768.0);
    return std::sqrt(sum / n);
}

// "Hoparlör" sesi: konuşma benzeri, bant sınırlı gürültü (mod. sinüslerin toplamı).
QByteArray speakerFrame(int idx)
{
    QByteArray f(TkeVoice::kFrameBytes, 0);
    auto *s = reinterpret_cast<qint16 *>(f.data());
    static std::mt19937 rng(1234);
    static std::normal_distribution<double> nd(0.0, 1.0);
    static double lp = 0;
    for (int i = 0; i < TkeVoice::kFrameSamples; ++i) {
        lp = 0.7 * lp + 0.3 * nd(rng);
        s[i] = qint16(std::clamp(lp * 6000.0, -30000.0, 30000.0));
    }
    Q_UNUSED(idx)
    return f;
}

// Oda: mikrofon, hoparlör sesini gecikmeli ve kısılmış duyar; isteğe bağlı yakın kişi sesi eklenir.
class Room
{
public:
    Room(int delaySamples, double gain)
        : m_delay(delaySamples), m_gain(gain)
    {
    }

    QByteArray mic(const QByteArray &speaker, const QByteArray &near = QByteArray())
    {
        for (int i = 0; i < TkeVoice::kFrameSamples; ++i)
            m_hist.push_back(sampleAt(speaker, i));
        QByteArray out(TkeVoice::kFrameBytes, 0);
        auto *o = reinterpret_cast<qint16 *>(out.data());
        const int base = int(m_hist.size()) - TkeVoice::kFrameSamples;
        for (int i = 0; i < TkeVoice::kFrameSamples; ++i) {
            const int idx = base + i - m_delay;
            double v = idx >= 0 ? m_hist[size_t(idx)] * m_gain : 0.0;
            if (!near.isEmpty())
                v += sampleAt(near, i);
            o[i] = qint16(std::clamp(v, -32768.0, 32767.0));
        }
        return out;
    }

private:
    static double sampleAt(const QByteArray &b, int i)
    {
        return reinterpret_cast<const qint16 *>(b.constData())[i];
    }
    int m_delay;
    double m_gain;
    std::vector<double> m_hist;
};

} // namespace

class TstAec : public QObject
{
    Q_OBJECT

private slots:
    void removesDelayedEcho()
    {
        TkeEchoCanceller aec;
        QVERIFY(aec.isValid());
        Room room(1600, 0.5); // 100 ms gecikme

        double inEnergy = 0, outEnergy = 0;
        for (int i = 0; i < kFrames; ++i) {
            const QByteArray spk = speakerFrame(i);
            aec.playback(spk.constData(), int(spk.size()));
            const QByteArray mic = room.mic(spk);
            const QByteArray out = aec.capture(mic);
            QCOMPARE(out.size(), TkeVoice::kFrameBytes);
            if (i >= kFrames - 100) { // yakınsadıktan sonraki son 2 sn
                inEnergy += rms(mic);
                outEnergy += rms(out);
            }
        }
        // En az ~20 dB (10 kat) azalma bekliyoruz.
        QVERIFY2(outEnergy < inEnergy / 10.0,
                 qPrintable(QStringLiteral("in=%1 out=%2").arg(inEnergy).arg(outEnergy)));
    }

    void keepsNearEndSpeechWhileCancellingEcho()
    {
        TkeEchoCanceller aec;
        Room room(800, 0.4);
        // Önce yalnızca yankı (model öğrensin).
        for (int i = 0; i < 300; ++i) {
            const QByteArray spk = speakerFrame(i);
            aec.playback(spk.constData(), int(spk.size()));
            aec.capture(room.mic(spk));
        }
        // Sonra yalnızca yakındaki kişi konuşuyor (hoparlör sessiz): ses korunmalı.
        const QByteArray silence(TkeVoice::kFrameBytes, 0);
        double inE = 0, outE = 0;
        std::mt19937 rng(99);
        std::normal_distribution<double> nd(0.0, 1.0);
        double lp = 0;
        for (int i = 0; i < 150; ++i) {
            QByteArray near(TkeVoice::kFrameBytes, 0);
            auto *s = reinterpret_cast<qint16 *>(near.data());
            for (int k = 0; k < TkeVoice::kFrameSamples; ++k) {
                lp = 0.7 * lp + 0.3 * nd(rng);
                s[k] = qint16(std::clamp(lp * 6000.0, -30000.0, 30000.0));
            }
            aec.playback(silence.constData(), int(silence.size()));
            const QByteArray out = aec.capture(room.mic(silence, near));
            if (i >= 50) {
                inE += rms(near);
                outE += rms(out);
            }
        }
        // Gürültü bastırma biraz kısabilir ama ses yok edilmemeli (en az %30'u kalmalı).
        QVERIFY2(outE > inE * 0.3, qPrintable(QStringLiteral("in=%1 out=%2").arg(inE).arg(outE)));
    }

    void acceptsOddSizedPlaybackChunks()
    {
        TkeEchoCanceller aec;
        const QByteArray spk = speakerFrame(0);
        // Sürücü ses bloklarını rastgele boyutta okuyabilir; çökmemeli, kayma olmamalı.
        for (int i = 0; i < 200; ++i) {
            const int n = 2 * (1 + (i * 37) % 700);
            QByteArray chunk(n, 0);
            aec.playback(chunk.constData(), n);
            const QByteArray out = aec.capture(spk);
            QCOMPARE(out.size(), TkeVoice::kFrameBytes);
        }
    }

    void passesThroughWrongSizedFrames()
    {
        TkeEchoCanceller aec;
        const QByteArray bad(100, 'x');
        QCOMPARE(aec.capture(bad), bad);
        QVERIFY(aec.capture(QByteArray()).isEmpty());
    }

    void resetDoesNotBreakProcessing()
    {
        TkeEchoCanceller aec;
        const QByteArray spk = speakerFrame(0);
        aec.playback(spk.constData(), int(spk.size()));
        aec.reset();
        QCOMPARE(aec.capture(spk).size(), TkeVoice::kFrameBytes);
    }

    void worksFromTwoThreads()
    {
        TkeEchoCanceller aec;
        std::atomic<bool> stop{false};
        QThread *t = QThread::create([&] {
            const QByteArray spk = speakerFrame(0);
            while (!stop)
                aec.playback(spk.constData(), int(spk.size()));
        });
        t->start();
        const QByteArray mic = speakerFrame(1);
        for (int i = 0; i < 300; ++i)
            QCOMPARE(aec.capture(mic).size(), TkeVoice::kFrameBytes);
        stop = true;
        t->wait();
        delete t;
    }
};

QTEST_APPLESS_MAIN(TstAec)
#include "tst_aec.moc"
