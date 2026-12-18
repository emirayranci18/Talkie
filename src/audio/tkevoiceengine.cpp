#include "tkevoiceengine.h"
#include "core/tkevoicepacket.h"
#include "tkemixerdevice.h"

#include <QAudioDevice>
#include <QAudioFormat>
#include <QAudioSink>
#include <QAudioSource>
#include <QMediaDevices>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace {

// Konuşma algılama: çerçevenin RMS düzeyi (0..1) eşiği geçerse "konuşuyor" say (eşik ayarlanabilir).
constexpr double kLevelMin = 0.003; // ölçeğin %0'ı
constexpr double kLevelMax = 0.06;  // ölçeğin %100'ü
// Konuşma bittikten sonra bu kadar çerçeve daha göndermeye devam et (kelime sonları kesilmesin).
constexpr int kHangoverFrames = 15; // 300 ms
// Bir kişi son paketinden bu kadar ms sonra "konuşmuyor" sayılır.
constexpr qint64 kSpeakingTimeoutMs = 250;

QAudioFormat voiceFormat()
{
    QAudioFormat fmt;
    fmt.setSampleRate(TkeVoice::kSampleRate);
    fmt.setChannelCount(1);
    fmt.setSampleFormat(QAudioFormat::Int16);
    return fmt;
}

} // namespace

TkeVoiceEngine::TkeVoiceEngine(QObject *parent)
    : QObject(parent)
    , m_mixer(new TkeMixerDevice(this))
{
    m_clock.start();

    connect(&m_udp, &QUdpSocket::connected, this, &TkeVoiceEngine::onUdpConnected);
    connect(&m_udp, &QUdpSocket::readyRead, this, &TkeVoiceEngine::onUdpReadyRead);

    // Host kaydı ses katılımından önce işleyemeyebilir; kayıt paketi düzenli tekrarlanır.
    m_keepAlive.setInterval(1000);
    connect(&m_keepAlive, &QTimer::timeout, this, &TkeVoiceEngine::sendRegister);

    m_speakTimer.setInterval(100);
    connect(&m_speakTimer, &QTimer::timeout, this, &TkeVoiceEngine::updateSpeaking);
}

TkeVoiceEngine::~TkeVoiceEngine()
{
    stop();
}

bool TkeVoiceEngine::start(const QString &host, quint16 port, quint16 selfId, quint32 token)
{
    if (m_active)
        stop();

    m_selfId = selfId;
    m_token = token;
    m_seq = 0;
    m_hangover = 0;
    m_localSpeaking = false;
    m_micBuf.clear();
    m_lastHeard.clear();
    m_speaking.clear();
    m_receivers.clear();
    m_mixer->clear();

    if (!m_encoder.isValid()) {
        emit errorMessage(QStringLiteral("Opus başlatılamadı."));
        return false;
    }

    if (!startAudio())
        return false;

    m_active = true;
    m_speakTimer.start();
    m_udp.connectToHost(host, port); // çözülünce onUdpConnected çağrılır
    return true;
}

QAudioDevice TkeVoiceEngine::findDevice(const QList<QAudioDevice> &devices,
                                        const QByteArray &id, const QAudioDevice &fallback)
{
    if (!id.isEmpty()) {
        for (const QAudioDevice &d : devices) {
            if (d.id() == id)
                return d;
        }
    }
    return fallback; // seçili cihaz yok / çıkarılmış: sistem varsayılanı
}

bool TkeVoiceEngine::startAudio()
{
    const QAudioFormat fmt = voiceFormat();

    const QAudioDevice out = findDevice(QMediaDevices::audioOutputs(), m_outputId,
                                        QMediaDevices::defaultAudioOutput());
    if (out.isNull()) {
        emit errorMessage(QStringLiteral("Hoparlör bulunamadı."));
        return false;
    }
    m_aec.reset();
    m_mixer->setPlaybackTap([this](const char *data, int bytes) { m_aec.playback(data, bytes); });
    m_sink = new QAudioSink(out, fmt, this);
    m_sink->setBufferSize(TkeVoice::kFrameBytes * 5); // ~100 ms
    m_sink->start(m_mixer);

    const QAudioDevice in = findDevice(QMediaDevices::audioInputs(), m_inputId,
                                       QMediaDevices::defaultAudioInput());
    if (in.isNull()) {
        emit errorMessage(QStringLiteral("Mikrofon bulunamadı; sadece dinleyebilirsin."));
    } else {
        m_source = new QAudioSource(in, fmt, this);
        m_micIo = m_source->start();
        if (m_micIo) {
            connect(m_micIo, &QIODevice::readyRead, this, &TkeVoiceEngine::onMicReadyRead);
        } else {
            emit errorMessage(QStringLiteral(
                "Mikrofon açılamadı (Windows gizlilik ayarlarında masaüstü uygulamalarına "
                "mikrofon izni verilmiş mi?)."));
        }
    }
    return true;
}

void TkeVoiceEngine::stopAudio()
{
    if (m_source) {
        m_source->stop();
        delete m_source;
        m_source = nullptr;
    }
    m_micIo = nullptr;

    if (m_sink) {
        m_sink->stop();
        delete m_sink;
        m_sink = nullptr;
    }
    m_mixer->setPlaybackTap({}); // sink durdu, artık okuma yok
    m_micBuf.clear();
}

void TkeVoiceEngine::restartAudio()
{
    if (!m_active)
        return;
    stopAudio();
    m_mixer->clear();
    if (!startAudio())
        emit errorMessage(QStringLiteral("Seçilen hoparlör açılamadı."));
}

void TkeVoiceEngine::setInputDevice(const QByteArray &id)
{
    if (id == m_inputId)
        return;
    m_inputId = id;
    restartAudio(); // konuşma sırasında da anında geçer
}

void TkeVoiceEngine::setOutputDevice(const QByteArray &id)
{
    if (id == m_outputId)
        return;
    m_outputId = id;
    restartAudio();
}

void TkeVoiceEngine::stop()
{
    const bool wasActive = m_active;
    m_active = false;

    m_keepAlive.stop();
    m_speakTimer.stop();

    stopAudio();

    m_udp.abort();
    m_mixer->clear();
    m_micBuf.clear();

    if (wasActive) {
        for (auto it = m_speaking.cbegin(); it != m_speaking.cend(); ++it) {
            if (it.value())
                emit speakingChanged(it.key(), false);
        }
        if (m_localSpeaking)
            emit speakingChanged(m_selfId, false);
    }
    m_speaking.clear();
    m_lastHeard.clear();
    m_localSpeaking = false;
}

int TkeVoiceEngine::levelToPercent(double rms)
{
    if (rms <= kLevelMin)
        return 0;
    const double p = 100.0 * std::log(rms / kLevelMin) / std::log(kLevelMax / kLevelMin);
    return int(std::clamp(p, 0.0, 100.0));
}

double TkeVoiceEngine::percentToThreshold(int percent)
{
    return kLevelMin * std::pow(kLevelMax / kLevelMin, std::clamp(percent, 0, 100) / 100.0);
}

void TkeVoiceEngine::setThresholdPercent(int percent)
{
    m_threshold = percentToThreshold(percent);
}

void TkeVoiceEngine::setDeafened(bool deafened)
{
    m_deafened = deafened;
    if (deafened)
        m_mixer->clear();
}

void TkeVoiceEngine::onUdpConnected()
{
    sendRegister();
    m_keepAlive.start();
    QTimer::singleShot(200, this, &TkeVoiceEngine::sendRegister);
}

void TkeVoiceEngine::sendRegister()
{
    if (m_active && m_udp.state() == QAbstractSocket::ConnectedState)
        m_udp.write(TkeVoice::encodeRegister(m_selfId, m_token));
}

void TkeVoiceEngine::onMicReadyRead()
{
    if (!m_micIo)
        return;
    m_micBuf += m_micIo->readAll();
    while (m_micBuf.size() >= TkeVoice::kFrameBytes) {
        const QByteArray frame = m_micBuf.left(TkeVoice::kFrameBytes);
        m_micBuf.remove(0, TkeVoice::kFrameBytes);
        processMicFrame(frame);
    }
}

void TkeVoiceEngine::processMicFrame(const QByteArray &rawFrame)
{
    // Susturulmuş olsa bile çalıştır: yankı modeli hoparlör akışıyla senkron kalsın.
    const QByteArray frame = m_aec.capture(rawFrame);

    // RMS düzeyi
    double sum = 0.0;
    for (int i = 0; i < TkeVoice::kFrameSamples; ++i) {
        qint16 v;
        std::memcpy(&v, frame.constData() + i * int(sizeof(qint16)), sizeof(v));
        const double x = v / 32768.0;
        sum += x * x;
    }
    const double rms = std::sqrt(sum / TkeVoice::kFrameSamples);

    const bool silenced = m_muted || m_deafened;
    if (++m_levelTick >= 2) { // 40 ms'de bir
        m_levelTick = 0;
        emit micLevel(silenced ? 0 : levelToPercent(rms));
    }

    if (silenced) {
        m_hangover = 0;
        setLocalSpeaking(false);
        return;
    }

    const bool loud = rms > m_threshold;
    if (loud)
        m_hangover = kHangoverFrames;
    const bool send = loud || m_hangover > 0;
    if (!loud && m_hangover > 0)
        --m_hangover;

    setLocalSpeaking(send);
    if (send && m_udp.state() == QAbstractSocket::ConnectedState) {
        const QByteArray packet = m_encoder.encode(frame);
        if (!packet.isEmpty())
            m_udp.write(TkeVoice::encodeAudio(m_selfId, m_seq++, packet, TkeVoice::Opus));
    }
}

void TkeVoiceEngine::setLocalSpeaking(bool speaking)
{
    if (speaking == m_localSpeaking)
        return;
    m_localSpeaking = speaking;
    emit speakingChanged(m_selfId, speaking);
}

void TkeVoiceEngine::onUdpReadyRead()
{
    while (m_udp.hasPendingDatagrams()) {
        QByteArray d(int(m_udp.pendingDatagramSize()), Qt::Uninitialized);
        m_udp.readDatagram(d.data(), d.size());

        TkeVoice::Header h;
        if (!TkeVoice::parseHeader(d, h) || h.type != TkeVoice::Audio || h.senderId == m_selfId)
            continue;

        if (h.codec != TkeVoice::Opus)
            continue; // eski ham PCM sürümleri desteklenmiyor

        const QByteArray payload = d.mid(TkeVoice::kHeaderBytes);
        if (payload.isEmpty() || payload.size() > TkeVoice::kMaxOpusPacketBytes)
            continue;

        const qint64 now = m_clock.elapsed();
        m_lastHeard[h.senderId] = now;
        if (m_deafened)
            continue;

        const QList<TkeOpusReceiver::Frame> frames =
            m_receivers[h.senderId].receive(h.seq, payload, now);
        for (const auto &f : frames)
            m_mixer->pushFrame(h.senderId, f.seq, f.pcm);
    }
}

void TkeVoiceEngine::updateSpeaking()
{
    const qint64 now = m_clock.elapsed();
    for (auto it = m_lastHeard.cbegin(); it != m_lastHeard.cend(); ++it) {
        const bool speaking = !m_deafened && now - it.value() < kSpeakingTimeoutMs;
        bool &prev = m_speaking[it.key()];
        if (prev != speaking) {
            prev = speaking;
            emit speakingChanged(it.key(), speaking);
        }
    }
}
