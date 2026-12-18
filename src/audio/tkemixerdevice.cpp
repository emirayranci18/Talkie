#include "tkemixerdevice.h"

#include <QMutexLocker>
#include <algorithm>
#include <cstring>
#include <vector>

TkeMixerDevice::TkeMixerDevice(QObject *parent)
    : QIODevice(parent)
{
    m_clock.start();
    // Unbuffered şart: aksi halde QIODevice ardışık cihazlarda 16 KB'a kadar önceden okuyup
    // tamponlar (16 kHz mono'da ~0,5 sn) ve hoparlöre eski ses gider, gecikme artar.
    open(QIODevice::ReadOnly | QIODevice::Unbuffered);
}

qint64 TkeMixerDevice::bytesAvailable() const
{
    // Kaynak hiç bitmez (sessizlik üretir); sink'in okumaya devam etmesi için sabit bir değer.
    return 16000 + QIODevice::bytesAvailable();
}

void TkeMixerDevice::pushFrame(quint16 senderId, quint16 seq, const QByteArray &pcm)
{
    QMutexLocker lock(&m_mutex);
    const qint64 now = m_clock.elapsed();

    Stream &s = m_streams[senderId];
    if (s.hasSeq && now - s.lastPushMs > 1000)
        s = Stream{}; // gönderen bir süre sustu / yeniden katıldı; sıra numarası sıfırlanmış olabilir

    if (s.hasSeq) {
        const qint16 diff = qint16(seq - s.lastSeq); // 16 bit sarmayı doğru işler
        if (diff <= 0)
            return; // geç gelen ya da tekrar eden paket
    }
    s.hasSeq = true;
    s.lastSeq = seq;
    s.lastPushMs = now;

    s.frames.enqueue(pcm);
    while (s.frames.size() > kMaxQueuedFrames) { // gecikme birikmesin: en eskiyi at
        s.frames.dequeue();
        s.offset = 0;
    }
    if (!s.primed && s.frames.size() >= kPrebufferFrames)
        s.primed = true;
}

void TkeMixerDevice::clear()
{
    QMutexLocker lock(&m_mutex);
    m_streams.clear();
}

void TkeMixerDevice::setPlaybackTap(std::function<void(const char *, int)> tap)
{
    m_tap = std::move(tap);
}

qint64 TkeMixerDevice::readData(char *data, qint64 maxlen)
{
    const int samples = int(maxlen / int(sizeof(qint16)));
    if (samples <= 0)
        return 0;

    std::vector<qint32> acc(size_t(samples), 0);

    {
        QMutexLocker lock(&m_mutex);
        const qint64 now = m_clock.elapsed();

        for (auto it = m_streams.begin(); it != m_streams.end();) {
            Stream &s = it.value();

            // Konuşma bittiğinde kuyrukta kalan birkaç çerçeve de çalınsın.
            if (!s.primed && !s.frames.isEmpty() && now - s.lastPushMs > 60)
                s.primed = true;

            if (s.primed) {
                int written = 0;
                while (written < samples) {
                    if (s.frames.isEmpty()) {
                        s.primed = false; // boşaldı; yeniden birikmesini bekle
                        break;
                    }
                    const QByteArray &f = s.frames.first();
                    const int avail = (int(f.size()) - s.offset) / int(sizeof(qint16));
                    const int n = std::min(avail, samples - written);
                    const char *src = f.constData() + s.offset;
                    for (int i = 0; i < n; ++i) {
                        qint16 v;
                        std::memcpy(&v, src + i * sizeof(qint16), sizeof(v));
                        acc[size_t(written + i)] += v;
                    }
                    written += n;
                    s.offset += n * int(sizeof(qint16));
                    if (s.offset >= f.size()) {
                        s.frames.removeFirst();
                        s.offset = 0;
                    }
                }
            }

            // Uzun süredir sessiz ve boş olan konuşanı unut.
            if (s.frames.isEmpty() && now - s.lastPushMs > 5000)
                it = m_streams.erase(it);
            else
                ++it;
        }
    }

    for (int i = 0; i < samples; ++i) {
        const qint16 v = qint16(std::clamp<qint32>(acc[size_t(i)], -32768, 32767));
        std::memcpy(data + i * sizeof(qint16), &v, sizeof(v));
    }
    if (m_tap)
        m_tap(data, samples * int(sizeof(qint16)));
    return qint64(samples) * int(sizeof(qint16)); // veri yoksa sessizlik döner, akış hiç kesilmez
}
