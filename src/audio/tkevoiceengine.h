#ifndef TKEVOICEENGINE_H
#define TKEVOICEENGINE_H

#include <QByteArray>
#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QTimer>
#include <QUdpSocket>
#include <memory>
#include <unordered_map>

#include "tkeechocanceller.h"
#include "tkeopus.h"

class QAudioSink;
class QAudioSource;
class QIODevice;
class TkeMixerDevice;

// Ses odasındaki istemci tarafı: mikrofonu 20 ms'lik çerçevelere böler, konuşma varsa host'a
// UDP ile yollar; host'tan gelen diğer kişilerin seslerini karıştırıp hoparlöre verir.
// Ses Opus ile sıkıştırılır (16 kHz mono, ~24 kbit/s; kayıp paketler FEC/PLC ile telafi edilir).
class TkeVoiceEngine : public QObject
{
    Q_OBJECT

public:
    explicit TkeVoiceEngine(QObject *parent = nullptr);
    ~TkeVoiceEngine() override;

    // host: ses paketlerinin gideceği adres (sohbetin host adresi), port: TCP ile aynı numara.
    bool start(const QString &host, quint16 port, quint16 selfId, quint32 token);
    void stop();
    bool isActive() const { return m_active; }

    void setMuted(bool muted) { m_muted = muted; }
    void setDeafened(bool deafened);

signals:
    void speakingChanged(quint16 userId, bool speaking);
    void errorMessage(const QString &message);

private slots:
    void onUdpConnected();
    void onUdpReadyRead();
    void onMicReadyRead();
    void sendRegister();
    void updateSpeaking();

private:
    void processMicFrame(const QByteArray &frame);
    void setLocalSpeaking(bool speaking);

    QUdpSocket m_udp;
    QAudioSource *m_source = nullptr;
    QAudioSink *m_sink = nullptr;
    QIODevice *m_micIo = nullptr;
    TkeMixerDevice *m_mixer = nullptr;

    TkeEchoCanceller m_aec; // hoparlörden mikrofona sızan sesi (yankıyı) temizler
    TkeOpusEncoder m_encoder;
    std::unordered_map<quint16, TkeOpusReceiver> m_receivers; // gönderen başına çözücü

    QTimer m_keepAlive;
    QTimer m_speakTimer;
    QElapsedTimer m_clock;

    QByteArray m_micBuf;
    QHash<quint16, qint64> m_lastHeard;
    QHash<quint16, bool> m_speaking;

    quint16 m_selfId = 0;
    quint32 m_token = 0;
    quint16 m_seq = 0;
    int m_hangover = 0;
    bool m_localSpeaking = false;
    bool m_active = false;
    bool m_muted = false;
    bool m_deafened = false;
};

#endif // TKEVOICEENGINE_H
