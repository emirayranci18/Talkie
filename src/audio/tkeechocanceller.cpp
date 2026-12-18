#include "tkeechocanceller.h"
#include "core/tkevoicepacket.h"

#include <QMutexLocker>

extern "C" {
#include <speex/speex_echo.h>
#include <speex/speex_preprocess.h>
}

TkeEchoCanceller::TkeEchoCanceller(int tailMs)
    : m_tailMs(tailMs)
{
    const int frame = TkeVoice::kFrameSamples;
    m_echo = speex_echo_state_init(frame, TkeVoice::kSampleRate * tailMs / 1000);
    m_pre = speex_preprocess_state_init(frame, TkeVoice::kSampleRate);
    if (!m_echo || !m_pre)
        return;

    int rate = TkeVoice::kSampleRate;
    speex_echo_ctl(m_echo, SPEEX_ECHO_SET_SAMPLING_RATE, &rate);

    int on = 1;
    int off = 0;
    int suppress = -35; // dB: kalan yankıyı bastırma gücü
    speex_preprocess_ctl(m_pre, SPEEX_PREPROCESS_SET_ECHO_STATE, m_echo);
    speex_preprocess_ctl(m_pre, SPEEX_PREPROCESS_SET_ECHO_SUPPRESS, &suppress);
    speex_preprocess_ctl(m_pre, SPEEX_PREPROCESS_SET_DENOISE, &on);
    speex_preprocess_ctl(m_pre, SPEEX_PREPROCESS_SET_AGC, &off); // ses seviyesine karışma
    speex_preprocess_ctl(m_pre, SPEEX_PREPROCESS_SET_VAD, &off);
}

TkeEchoCanceller::~TkeEchoCanceller()
{
    if (m_pre)
        speex_preprocess_state_destroy(m_pre);
    if (m_echo)
        speex_echo_state_destroy(m_echo);
}

void TkeEchoCanceller::playback(const char *pcm, int bytes)
{
    if (!isValid() || bytes <= 0)
        return;
    QMutexLocker lock(&m_mutex);
    m_playBuf.append(pcm, bytes);
    while (m_playBuf.size() >= TkeVoice::kFrameBytes) {
        speex_echo_playback(m_echo, reinterpret_cast<const spx_int16_t *>(m_playBuf.constData()));
        m_playBuf.remove(0, TkeVoice::kFrameBytes);
    }
}

QByteArray TkeEchoCanceller::capture(const QByteArray &pcm)
{
    if (!isValid() || pcm.size() != TkeVoice::kFrameBytes)
        return pcm;
    QByteArray out(TkeVoice::kFrameBytes, Qt::Uninitialized);
    QMutexLocker lock(&m_mutex);
    speex_echo_capture(m_echo, reinterpret_cast<const spx_int16_t *>(pcm.constData()),
                       reinterpret_cast<spx_int16_t *>(out.data()));
    speex_preprocess_run(m_pre, reinterpret_cast<spx_int16_t *>(out.data()));
    return out;
}

void TkeEchoCanceller::reset()
{
    if (!isValid())
        return;
    QMutexLocker lock(&m_mutex);
    speex_echo_state_reset(m_echo);
    m_playBuf.clear();
}
