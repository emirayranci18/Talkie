#include <QtTest>

#include <cstring>

#include "audio/tkenotifier.h"

namespace {

qint16 sampleAt(const QByteArray &wav, int i)
{
    qint16 v;
    std::memcpy(&v, wav.constData() + 44 + i * 2, 2);
    return v;
}

quint32 u32(const QByteArray &b, int off)
{
    quint32 v;
    std::memcpy(&v, b.constData() + off, 4);
    return v;
}

} // namespace

class TstNotifier : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("TalkieTest"));
        QCoreApplication::setApplicationName(QStringLiteral("TalkieNotifierTest"));
        QSettings().clear();
    }

    void wavHeaderIsValid()
    {
        const QByteArray wav = TkeNotifier::makeWav({{440.0, 0, 100, 0.5}}, 200, 44100);
        QCOMPARE(wav.left(4), QByteArray("RIFF"));
        QCOMPARE(wav.mid(8, 4), QByteArray("WAVE"));
        QCOMPARE(wav.mid(12, 4), QByteArray("fmt "));
        QCOMPARE(wav.mid(36, 4), QByteArray("data"));
        const int samples = 44100 * 200 / 1000;
        QCOMPARE(int(u32(wav, 40)), samples * 2);       // veri boyutu
        QCOMPARE(int(u32(wav, 4)), 36 + samples * 2);   // dosya boyutu
        QCOMPARE(wav.size(), 44 + samples * 2);
        QCOMPARE(int(u32(wav, 24)), 44100);             // örnekleme hızı
    }

    void soundIsAudibleButNeverClips()
    {
        for (int i = 0; i < TkeNotifier::kSoundCount; ++i) {
            const auto s = TkeNotifier::Sound(i);
            const QByteArray wav = TkeNotifier::makeWav(TkeNotifier::tonesFor(s),
                                                        TkeNotifier::totalMsFor(s));
            const int n = int((wav.size() - 44) / 2);
            int peak = 0;
            for (int i = 0; i < n; ++i)
                peak = std::max(peak, std::abs(int(sampleAt(wav, i))));
            QVERIFY2(peak > 4000, qPrintable(QString::number(peak)));   // duyulur
            QVERIFY2(peak < 30000, qPrintable(QString::number(peak)));  // patlamaz
        }
    }

    void startsAndEndsAtZeroSoThereIsNoClick()
    {
        for (int i = 0; i < TkeNotifier::kSoundCount; ++i) {
            const auto s = TkeNotifier::Sound(i);
            const QByteArray wav = TkeNotifier::makeWav(TkeNotifier::tonesFor(s),
                                                        TkeNotifier::totalMsFor(s));
            const int n = int((wav.size() - 44) / 2);
            QVERIFY(std::abs(int(sampleAt(wav, 0))) < 50);
            QVERIFY(std::abs(int(sampleAt(wav, n - 1))) < 50);
        }
    }

    void soundsAreShortAndAllDistinct()
    {
        QList<QByteArray> all;
        for (int i = 0; i < TkeNotifier::kSoundCount; ++i) {
            const auto s = TkeNotifier::Sound(i);
            QVERIFY(TkeNotifier::totalMsFor(s) >= 120);
            QVERIFY(TkeNotifier::totalMsFor(s) <= 600); // bildirim, melodi değil
            all << TkeNotifier::makeWav(TkeNotifier::tonesFor(s), TkeNotifier::totalMsFor(s));
        }
        for (int a = 0; a < all.size(); ++a)
            for (int b = a + 1; b < all.size(); ++b)
                QVERIFY2(all[a] != all[b], qPrintable(QStringLiteral("%1 == %2").arg(a).arg(b)));
    }

    void enabledSettingRoundTrips()
    {
        QVERIFY(TkeNotifier::enabled()); // varsayılan açık
        TkeNotifier::setEnabled(false);
        QVERIFY(!TkeNotifier::enabled());
        TkeNotifier::setEnabled(true);
        QVERIFY(TkeNotifier::enabled());
    }

    void playWhenDisabledDoesNothingAndDoesNotCrash()
    {
        TkeNotifier n;
        TkeNotifier::setEnabled(false);
        n.play(TkeNotifier::Join); // ses cihazı olmasa bile güvenli
        TkeNotifier::setEnabled(true);
        n.play(TkeNotifier::Message); // cihaz yoksa sessizce atlanır, çökmemeli
        QTest::qWait(200);
    }
};

QTEST_MAIN(TstNotifier)
#include "tst_notifier.moc"
