#ifndef TKEMIXERDEVICE_H
#define TKEMIXERDEVICE_H

#include <QElapsedTimer>
#include <QHash>
#include <QIODevice>
#include <QMutex>
#include <QQueue>
#include <functional>

// Hoparlöre (QAudioSink) beslenen kaynak. Her konuşanın gelen 20 ms'lik çerçeveleri ayrı bir
// jitter kuyruğunda tutulur; okunurken hepsi toplanıp (karıştırılıp) tek akış olarak verilir.
// Ağ iş parçacığından push, ses iş parçacığından okuma olabileceği için mutex kullanır.
class TkeMixerDevice : public QIODevice
{
    Q_OBJECT

public:
    // Çalmaya başlamadan önce biriken çerçeve sayısı (60 ms) ve en fazla tutulan (200 ms).
    static constexpr int kPrebufferFrames = 3;
    static constexpr int kMaxQueuedFrames = 10;

    explicit TkeMixerDevice(QObject *parent = nullptr);

    // pcm: tam bir çerçeve (16 bit mono). Geç gelen / tekrar eden paketler atılır.
    void pushFrame(quint16 senderId, quint16 seq, const QByteArray &pcm);
    void clear();

    // Hoparlöre giden her veri bloğu (sessizlik dahil) için çağrılır; yankı engelleyiciye
    // "hoparlörden ne çıktı" bilgisini vermek içindir. Ses iş parçacığından çağrılır.
    void setPlaybackTap(std::function<void(const char *, int)> tap);

    bool isSequential() const override { return true; }
    qint64 bytesAvailable() const override;

protected:
    qint64 readData(char *data, qint64 maxlen) override;
    qint64 writeData(const char *, qint64) override { return -1; }

private:
    struct Stream {
        QQueue<QByteArray> frames;
        int offset = 0;       // öndeki çerçevede tüketilen bayt
        bool primed = false;  // yeterince birikti, çalıyor
        bool hasSeq = false;
        quint16 lastSeq = 0;
        qint64 lastPushMs = 0;
    };

    mutable QMutex m_mutex;
    QHash<quint16, Stream> m_streams;
    QElapsedTimer m_clock;
    std::function<void(const char *, int)> m_tap; // yalnızca ses durdurulmuşken değiştirilir
};

#endif // TKEMIXERDEVICE_H
