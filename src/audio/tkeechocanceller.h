#ifndef TKEECHOCANCELLER_H
#define TKEECHOCANCELLER_H

#include <QByteArray>
#include <QMutex>

struct SpeexEchoState_;
typedef struct SpeexEchoState_ SpeexEchoState;
struct SpeexPreprocessState_;
typedef struct SpeexPreprocessState_ SpeexPreprocessState;

// Yankı engelleme (SpeexDSP MDF) + hafif gürültü bastırma.
// Hoparlöre giden her çerçeve playback() ile, mikrofondan gelen her çerçeve capture() ile
// verilir; capture() hoparlör sesinden arındırılmış çerçeveyi döndürür. İki çağrı farklı
// iş parçacıklarından gelebilir (ses sürücüsü / ana iş parçacığı), içeride kilitlenir.
// Hepsi 20 ms'lik çerçeve: 320 örnek, 16 kHz, mono, 16 bit.
class TkeEchoCanceller
{
public:
    // tailMs: hoparlör ile mikrofon arasındaki toplam gecikme + oda yankısı için süre.
    explicit TkeEchoCanceller(int tailMs = 256);
    ~TkeEchoCanceller();
    TkeEchoCanceller(const TkeEchoCanceller &) = delete;
    TkeEchoCanceller &operator=(const TkeEchoCanceller &) = delete;

    bool isValid() const { return m_echo && m_pre; }

    // Herhangi uzunlukta (çift bayt) hoparlör verisi kabul eder; tam çerçevelere böler.
    void playback(const char *pcm, int bytes);
    // pcm tam bir çerçeve olmalı. Hata olursa girdiyi olduğu gibi döndürür.
    QByteArray capture(const QByteArray &pcm);
    void reset();

private:
    QMutex m_mutex;
    SpeexEchoState *m_echo = nullptr;
    SpeexPreprocessState *m_pre = nullptr;
    QByteArray m_playBuf; // tam çerçeveye tamamlanmayı bekleyen hoparlör verisi
    int m_tailMs;
};

#endif // TKEECHOCANCELLER_H
