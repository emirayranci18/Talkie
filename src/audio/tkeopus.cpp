#include "tkeopus.h"
#include "core/tkevoicepacket.h"

#include <opus.h>

TkeOpusEncoder::TkeOpusEncoder(int bitrate)
{
    int err = OPUS_OK;
    m_enc = opus_encoder_create(TkeVoice::kSampleRate, 1, OPUS_APPLICATION_VOIP, &err);
    if (err != OPUS_OK || !m_enc) {
        m_enc = nullptr;
        return;
    }
    opus_encoder_ctl(m_enc, OPUS_SET_BITRATE(bitrate));
    opus_encoder_ctl(m_enc, OPUS_SET_SIGNAL(OPUS_SIGNAL_VOICE));
    opus_encoder_ctl(m_enc, OPUS_SET_COMPLEXITY(5));
    opus_encoder_ctl(m_enc, OPUS_SET_INBAND_FEC(1));
    opus_encoder_ctl(m_enc, OPUS_SET_PACKET_LOSS_PERC(10));
}

TkeOpusEncoder::~TkeOpusEncoder()
{
    if (m_enc)
        opus_encoder_destroy(m_enc);
}

QByteArray TkeOpusEncoder::encode(const QByteArray &pcm)
{
    if (!m_enc || pcm.size() != TkeVoice::kFrameBytes)
        return {};

    QByteArray out(TkeVoice::kMaxOpusPacketBytes, Qt::Uninitialized);
    const int n = opus_encode(m_enc, reinterpret_cast<const opus_int16 *>(pcm.constData()),
                              TkeVoice::kFrameSamples,
                              reinterpret_cast<unsigned char *>(out.data()), int(out.size()));
    if (n <= 0)
        return {};
    out.truncate(n);
    return out;
}

TkeOpusDecoder::TkeOpusDecoder()
{
    int err = OPUS_OK;
    m_dec = opus_decoder_create(TkeVoice::kSampleRate, 1, &err);
    if (err != OPUS_OK)
        m_dec = nullptr;
}

TkeOpusDecoder::~TkeOpusDecoder()
{
    if (m_dec)
        opus_decoder_destroy(m_dec);
}

QByteArray TkeOpusDecoder::run(const unsigned char *data, int size, bool fec)
{
    if (!m_dec)
        return {};
    QByteArray pcm(TkeVoice::kFrameBytes, Qt::Uninitialized);
    const int n = opus_decode(m_dec, data, size, reinterpret_cast<opus_int16 *>(pcm.data()),
                              TkeVoice::kFrameSamples, fec ? 1 : 0);
    // Yalnızca tam bir çerçeve kabul edilir (başka uzunlukta paket bu uygulamadan gelmemiştir).
    return n == TkeVoice::kFrameSamples ? pcm : QByteArray();
}

QByteArray TkeOpusDecoder::decode(const QByteArray &packet)
{
    if (packet.isEmpty() || packet.size() > TkeVoice::kMaxOpusPacketBytes)
        return {};
    return run(reinterpret_cast<const unsigned char *>(packet.constData()), int(packet.size()),
               false);
}

QByteArray TkeOpusDecoder::decodeFec(const QByteArray &nextPacket)
{
    if (nextPacket.isEmpty() || nextPacket.size() > TkeVoice::kMaxOpusPacketBytes)
        return {};
    return run(reinterpret_cast<const unsigned char *>(nextPacket.constData()),
               int(nextPacket.size()), true);
}

QByteArray TkeOpusDecoder::conceal()
{
    return run(nullptr, 0, false);
}

void TkeOpusDecoder::reset()
{
    if (m_dec)
        opus_decoder_ctl(m_dec, OPUS_RESET_STATE);
}

QList<TkeOpusReceiver::Frame> TkeOpusReceiver::receive(quint16 seq, const QByteArray &payload,
                                                       qint64 nowMs)
{
    QList<Frame> out;

    if (m_hasSeq && nowMs - m_lastMs > kResetAfterMs) {
        m_dec.reset(); // uzun sessizlik: yeni konuşma, sıra numarası da sıfırlanmış olabilir
        m_hasSeq = false;
    }

    int gap = 1;
    if (m_hasSeq) {
        const qint16 diff = qint16(seq - m_last); // 16 bit sarmayı doğru işler
        if (diff <= 0)
            return out; // geç gelen ya da tekrar eden paket
        gap = diff;
    }

    if (gap > 1) {
        const int missing = gap - 1;
        if (missing > kMaxRecover) {
            m_dec.reset(); // çok fazla kayıp: telafi etmeye çalışma
        } else {
            // Eksik çerçevelerden sonuncusu bu paketin yedeğinden (FEC), öncekiler tahminle (PLC).
            for (int i = 1; i < missing; ++i) {
                const QByteArray pcm = m_dec.conceal();
                if (!pcm.isEmpty())
                    out.append({quint16(m_last + i), pcm});
            }
            const QByteArray fec = m_dec.decodeFec(payload);
            if (!fec.isEmpty())
                out.append({quint16(seq - 1), fec});
        }
    }

    const QByteArray pcm = m_dec.decode(payload);
    if (pcm.isEmpty())
        return out; // bozuk paket
    out.append({seq, pcm});
    m_hasSeq = true;
    m_last = seq;
    m_lastMs = nowMs;
    return out;
}
