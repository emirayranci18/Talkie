#ifndef TKENOTIFIER_H
#define TKENOTIFIER_H

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QObject>
#include <QTemporaryDir>

class QSoundEffect;

// Kısa bildirim sesleri. Sesler kodla üretilir (dosya/telif yok): iki notalı "çan" ve tek notalı "pop".
class TkeNotifier : public QObject
{
    Q_OBJECT

public:
    enum Sound { Join, Leave, Message, VoiceJoin, VoiceLeave, MicOn, MicOff };
    static constexpr int kSoundCount = 7;

    struct Tone {
        double freqHz;
        int startMs;
        int durationMs;
        double amplitude; // 0..1
    };

    explicit TkeNotifier(QObject *parent = nullptr);
    ~TkeNotifier() override;

    // Ayarlar penceresindeki "Bildirim sesleri" kutusu (QSettings "notify/enabled", varsayılan açık).
    static bool enabled();
    static void setEnabled(bool on);

    // Etkinse sesi çalar; çıkış cihazı olarak Ayarlar'da seçilen hoparlör kullanılır.
    void play(Sound sound);

    // Saf fonksiyonlar (test edilebilsin diye açık): 16 bit mono WAV baytları üretir.
    static QByteArray makeWav(const QList<Tone> &tones, int totalMs, int sampleRate = 44100);
    static QList<Tone> tonesFor(Sound sound);
    static int totalMsFor(Sound sound);

private:
    QSoundEffect *effectFor(Sound sound);

    QTemporaryDir m_dir;
    QHash<int, QSoundEffect *> m_effects;
};

#endif // TKENOTIFIER_H
