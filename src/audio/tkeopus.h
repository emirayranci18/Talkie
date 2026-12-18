#ifndef TKEOPUS_H
#define TKEOPUS_H

#include <QByteArray>
#include <QList>

struct OpusEncoder;
struct OpusDecoder;

// Opus ile 20 ms'lik (320 örnek, 16 kHz, mono, 16 bit) çerçeveleri sıkıştırır.
// Konuşma için ayarlı: VOIP modu, ~24 kbit/s, paket kaybına karşı ileri hata düzeltme (FEC) açık.
class TkeOpusEncoder
{
public:
    explicit TkeOpusEncoder(int bitrate = 24000);
    ~TkeOpusEncoder();
    TkeOpusEncoder(const TkeOpusEncoder &) = delete;
    TkeOpusEncoder &operator=(const TkeOpusEncoder &) = delete;

    bool isValid() const { return m_enc != nullptr; }

    // pcm tam bir çerçeve olmalı (640 bayt). Hata olursa boş döner.
    QByteArray encode(const QByteArray &pcm);

private:
    ::OpusEncoder *m_enc = nullptr;
};

class TkeOpusDecoder
{
public:
    TkeOpusDecoder();
    ~TkeOpusDecoder();
    TkeOpusDecoder(const TkeOpusDecoder &) = delete;
    TkeOpusDecoder &operator=(const TkeOpusDecoder &) = delete;

    bool isValid() const { return m_dec != nullptr; }

    // Hepsi bir çerçeve (640 bayt PCM) döndürür; hata olursa boş.
    QByteArray decode(const QByteArray &packet);
    // Bir SONRAKİ paketin içindeki yedekten, kaybolan önceki çerçeveyi kurtarır.
    QByteArray decodeFec(const QByteArray &nextPacket);
    // Hiç veri yokken konuşmayı tahminle sürdürür (packet loss concealment).
    QByteArray conceal();
    void reset();

private:
    QByteArray run(const unsigned char *data, int size, bool fec);

    ::OpusDecoder *m_dec = nullptr;
};

// Bir göndericiden gelen paketleri sıraya sokup çözer: tekrar eden ve geç gelenleri atar,
// kayıp paketleri FEC / PLC ile doldurur. Çıktı, sıra numarası artan çerçevelerdir.
class TkeOpusReceiver
{
public:
    struct Frame {
        quint16 seq = 0;
        QByteArray pcm;
    };

    // En fazla bu kadar arka arkaya kayıp paket telafi edilir; fazlasında çözücü sıfırlanır.
    static constexpr int kMaxRecover = 4;
    // Bu kadar ms sessizlikten sonra gelen paket yeni bir konuşma sayılır (çözücü sıfırlanır).
    static constexpr qint64 kResetAfterMs = 1000;

    QList<Frame> receive(quint16 seq, const QByteArray &payload, qint64 nowMs);

private:
    TkeOpusDecoder m_dec;
    bool m_hasSeq = false;
    quint16 m_last = 0;
    qint64 m_lastMs = 0;
};

#endif // TKEOPUS_H
