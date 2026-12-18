#ifndef TKEVOICEPACKET_H
#define TKEVOICEPACKET_H

#include <QByteArray>
#include <QtEndian>
#include <cstring>

// Ses paketleri UDP ile taşınır. Her datagram:
//   [0..1] magic 'TV'   [2] tür   [3] kodek   [4..5] gönderen id   [6..7] sıra no
// Register : sonra 4 bayt token (host'un TCP'den verdiği, UDP adresini doğrulamak için)
// Audio    : sonra kodlanmış ses (Opus: 20 ms'lik çerçeve başına genelde 40-80 bayt)
// Tüm sayılar little-endian. Host yükü yorumlamaz, olduğu gibi iletir.
namespace TkeVoice {

inline constexpr int kSampleRate = 16000;
inline constexpr int kFrameMs = 20;
inline constexpr int kFrameSamples = kSampleRate * kFrameMs / 1000; // 320
inline constexpr int kFrameBytes = kFrameSamples * int(sizeof(qint16)); // 640 (çözülmüş PCM)
inline constexpr int kHeaderBytes = 8;
inline constexpr int kMaxPayloadBytes = 4096;
inline constexpr int kMaxOpusPacketBytes = 1276; // Opus'un izin verdiği en büyük paket
inline constexpr quint16 kMagic = 0x5456;

enum PacketType : quint8 { Register = 0, Audio = 1 };
enum Codec : quint8 { Pcm16 = 0, Opus = 1 };

struct Header {
    PacketType type = Audio;
    Codec codec = Opus;
    quint16 senderId = 0;
    quint16 seq = 0;
};

inline void put16(QByteArray &b, int off, quint16 v)
{
    const quint16 le = qToLittleEndian(v);
    std::memcpy(b.data() + off, &le, sizeof(le));
}

inline quint16 get16(const QByteArray &b, int off)
{
    quint16 le;
    std::memcpy(&le, b.constData() + off, sizeof(le));
    return qFromLittleEndian(le);
}

inline QByteArray makePacket(PacketType type, Codec codec, quint16 senderId, quint16 seq,
                             int payloadBytes)
{
    QByteArray p(kHeaderBytes + payloadBytes, 0);
    put16(p, 0, kMagic);
    p[2] = char(type);
    p[3] = char(codec);
    put16(p, 4, senderId);
    put16(p, 6, seq);
    return p;
}

inline QByteArray encodeRegister(quint16 senderId, quint32 token)
{
    QByteArray p = makePacket(Register, Opus, senderId, 0, 4);
    const quint32 le = qToLittleEndian(token);
    std::memcpy(p.data() + kHeaderBytes, &le, sizeof(le));
    return p;
}

inline QByteArray encodeAudio(quint16 senderId, quint16 seq, const QByteArray &payload,
                              Codec codec = Opus)
{
    QByteArray p = makePacket(Audio, codec, senderId, seq, int(payload.size()));
    std::memcpy(p.data() + kHeaderBytes, payload.constData(), size_t(payload.size()));
    return p;
}

// Başlık geçerliyse true. Yük uzunluğunu çağıran ayrıca kontrol etmeli.
inline bool parseHeader(const QByteArray &d, Header &h)
{
    if (d.size() < kHeaderBytes || get16(d, 0) != kMagic)
        return false;
    const quint8 t = quint8(d[2]);
    if (t != Register && t != Audio)
        return false;
    h.type = PacketType(t);
    h.codec = Codec(quint8(d[3]));
    h.senderId = get16(d, 4);
    h.seq = get16(d, 6);
    return true;
}

// Register paketinin token'ı; paket en az kHeaderBytes + 4 bayt olmalı.
inline quint32 readToken(const QByteArray &d)
{
    quint32 le;
    std::memcpy(&le, d.constData() + kHeaderBytes, sizeof(le));
    return qFromLittleEndian(le);
}

} // namespace TkeVoice

#endif // TKEVOICEPACKET_H
