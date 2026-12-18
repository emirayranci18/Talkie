#include "tkenotifier.h"

#include <QAudioDevice>
#include <QFile>
#include <QMediaDevices>
#include <QSettings>
#include <QSoundEffect>
#include <QUrl>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace {
const QString kEnabledKey = QStringLiteral("notify/enabled");
const QString kOutputKey = QStringLiteral("audio/outputId");
constexpr double kVolume = 0.55;

void put16(QByteArray &b, int off, quint16 v) { std::memcpy(b.data() + off, &v, 2); }
void put32(QByteArray &b, int off, quint32 v) { std::memcpy(b.data() + off, &v, 4); }
} // namespace

bool TkeNotifier::enabled()
{
    return QSettings().value(kEnabledKey, true).toBool();
}

void TkeNotifier::setEnabled(bool on)
{
    QSettings().setValue(kEnabledKey, on);
}

QList<TkeNotifier::Tone> TkeNotifier::tonesFor(Sound sound)
{
    switch (sound) {
    case Join: // yükselen iki nota: "biri geldi"
        return {{784.0, 0, 150, 0.55}, {1046.5, 110, 240, 0.55}};
    case Leave: // alçalan iki nota: "biri gitti"
        return {{1046.5, 0, 130, 0.45}, {784.0, 100, 240, 0.45}};
    case Message: // tek kısa nota
        return {{987.8, 0, 170, 0.5}};
    case VoiceJoin: // ses odasına biri girdi: yüksek, hızlı, parlak iki nota
        return {{1318.5, 0, 90, 0.40}, {1760.0, 80, 170, 0.40}};
    case VoiceLeave: // ses odasından biri çıktı: aynı notalar tersten
        return {{1760.0, 0, 90, 0.36}, {1318.5, 80, 170, 0.36}};
    case MicOn: // mikrofon açıldı: kısa, yükselen "tık-tı"
        return {{880.0, 0, 70, 0.34}, {1174.7, 55, 120, 0.34}};
    case MicOff: // mikrofon kapandı: kısa, alçalan, daha boğuk
        return {{1174.7, 0, 70, 0.30}, {659.3, 55, 140, 0.30}};
    }
    return {};
}

int TkeNotifier::totalMsFor(Sound sound)
{
    int end = 0;
    for (const Tone &t : tonesFor(sound))
        end = std::max(end, t.startMs + t.durationMs);
    return end + 30; // kuyruk payı
}

QByteArray TkeNotifier::makeWav(const QList<Tone> &tones, int totalMs, int sampleRate)
{
    const int n = std::max(1, sampleRate * totalMs / 1000);
    QList<double> mix(n, 0.0);

    for (const Tone &t : tones) {
        const int start = sampleRate * t.startMs / 1000;
        const int len = sampleRate * t.durationMs / 1000;
        const double attack = 0.005 * sampleRate;   // 5 ms: tık sesi olmasın
        const double release = 0.020 * sampleRate;  // 20 ms: sonda yumuşak biter
        for (int i = 0; i < len && start + i < n; ++i) {
            const double time = double(i) / sampleRate;
            const double dur = t.durationMs / 1000.0;
            double env = std::exp(-5.0 * time / dur);       // çan gibi sönen
            env *= std::min(1.0, i / attack);
            env *= std::min(1.0, (len - i) / release);
            const double w = 2.0 * M_PI * t.freqHz * time;
            const double s = std::sin(w) + 0.25 * std::sin(2 * w) + 0.08 * std::sin(3 * w);
            mix[start + i] += t.amplitude * env * s / 1.33;
        }
    }

    QByteArray wav(44 + n * 2, 0);
    std::memcpy(wav.data(), "RIFF", 4);
    put32(wav, 4, quint32(36 + n * 2));
    std::memcpy(wav.data() + 8, "WAVEfmt ", 8);
    put32(wav, 16, 16);
    put16(wav, 20, 1);                          // PCM
    put16(wav, 22, 1);                          // mono
    put32(wav, 24, quint32(sampleRate));
    put32(wav, 28, quint32(sampleRate * 2));
    put16(wav, 32, 2);
    put16(wav, 34, 16);
    std::memcpy(wav.data() + 36, "data", 4);
    put32(wav, 40, quint32(n * 2));
    for (int i = 0; i < n; ++i) {
        const qint16 v = qint16(std::clamp(mix[i], -1.0, 1.0) * 32000.0);
        std::memcpy(wav.data() + 44 + i * 2, &v, 2);
    }
    return wav;
}

TkeNotifier::TkeNotifier(QObject *parent)
    : QObject(parent)
{
}

TkeNotifier::~TkeNotifier() = default;

QSoundEffect *TkeNotifier::effectFor(Sound sound)
{
    if (QSoundEffect *e = m_effects.value(sound))
        return e;
    if (!m_dir.isValid())
        return nullptr;

    // QSoundEffect dosyadan çalar; ilk kullanımda geçici klasöre yazılır (uygulama kapanınca silinir).
    const QString path = m_dir.filePath(QStringLiteral("snd%1.wav").arg(int(sound)));
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly))
        return nullptr;
    f.write(makeWav(tonesFor(sound), totalMsFor(sound)));
    f.close();

    auto *e = new QSoundEffect(this);
    e->setSource(QUrl::fromLocalFile(path));
    e->setVolume(kVolume);
    m_effects.insert(sound, e);
    return e;
}

void TkeNotifier::play(Sound sound)
{
    if (!enabled())
        return;
    QSoundEffect *e = effectFor(sound);
    if (!e)
        return;

    // Seçili hoparlör (yoksa sistem varsayılanı).
    const QByteArray want = QSettings().value(kOutputKey).toByteArray();
    QAudioDevice dev = QMediaDevices::defaultAudioOutput();
    if (!want.isEmpty()) {
        for (const QAudioDevice &d : QMediaDevices::audioOutputs()) {
            if (d.id() == want) {
                dev = d;
                break;
            }
        }
    }
    if (!dev.isNull() && e->audioDevice() != dev)
        e->setAudioDevice(dev);
    e->play();
}
