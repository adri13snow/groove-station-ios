#include "audio/audiooutput.h"

#include <QDebug>
#include <QMetaObject>
#include <algorithm>
#include <cmath>
#include <cstdint>
#if !defined(__aarch64__) && defined(__SSE__)
#include <xmmintrin.h>
#endif

#include "engine/fxstation/fxstation.h"
#include "moc_audiooutput.cpp"

namespace {
// The engine is given at most this many frames at a time
constexpr int kMaxChunkFrames = 512;
constexpr int kFallbackSampleRate = 48000;

/// Denormal numbers (the end of a reverb or echo tail, a filter that is
/// left alone) make the CPU many times slower for as long as they last,
/// and on a phone that is a crackle. With flush-to-zero they become 0.
/// It is a setting of the calling thread, so it is made on every call:
/// two instructions, and the audio thread is never the same as the one
/// that made the stream.
inline void enableFlushToZero() {
#if defined(__aarch64__)
    uint64_t fpcr;
    asm volatile("mrs %0, fpcr" : "=r"(fpcr));
    fpcr |= (1ull << 24); // FZ
    asm volatile("msr fpcr, %0" : : "r"(fpcr));
#elif defined(__SSE__)
    _mm_setcsr(_mm_getcsr() | 0x8040); // FTZ | DAZ
#endif
}
} // namespace

void AudioOutput::render(float* pOut, int frames) {
    enableFlushToZero();
    const float sampleRate = static_cast<float>(m_sampleRate.load(std::memory_order_relaxed));
    int done = 0;
    while (done < frames) {
        const int chunk = std::min(kMaxChunkFrames, frames - done);
        float* pChunk = pOut + 2 * done;
        // The FX Station processes the mix in place: there is no input, so
        // it starts silent and the Groove Station adds its sounds to it
        std::fill(pChunk, pChunk + 2 * chunk, 0.f);
        m_pStation->process(pChunk, chunk, sampleRate);
        for (int i = 0; i < 2 * chunk; ++i) {
            if (!std::isfinite(pChunk[i])) {
                pChunk[i] = 0.f;
            }
        }
        done += chunk;
    }
}

#if defined(Q_OS_ANDROID)
// ---------------------------------------------------------------- Android
#include <oboe/Oboe.h>

namespace {
// Shared is what the app used with AAudio. Exclusive (MMAP) can give a lower
// latency, but its buffers are smaller, so a phone that is busy drawing the
// interface underruns sooner: try it only when the output is steady.
constexpr oboe::SharingMode kSharingMode = oboe::SharingMode::Shared;
} // namespace

/// What Oboe calls back: the data callback runs on the audio thread, the error
/// callback on a thread that Oboe makes for it
class AudioOutput::OboeCallback final : public oboe::AudioStreamDataCallback,
                                         public oboe::AudioStreamErrorCallback {
  public:
    explicit OboeCallback(AudioOutput* pOwner)
            : m_pOwner(pOwner) {
    }

    /// From here on the callbacks do nothing. It is called before the stream
    /// is closed, so that a late error never reaches an AudioOutput that is
    /// being stopped (or is gone)
    void detach() {
        m_pOwner.store(nullptr, std::memory_order_release);
    }

    oboe::DataCallbackResult onAudioReady(
            oboe::AudioStream* pStream, void* pAudioData, int32_t frames) override {
        auto* pOut = static_cast<float*>(pAudioData);
        AudioOutput* pOwner = m_pOwner.load(std::memory_order_acquire);
        if (!pOwner) {
            std::fill(pOut, pOut + 2 * static_cast<size_t>(frames), 0.f);
            return oboe::DataCallbackResult::Stop;
        }
        pOwner->render(pOut, frames);
        growBufferOnUnderrun(pStream);
        return oboe::DataCallbackResult::Continue;
    }

    void onErrorAfterClose(oboe::AudioStream*, oboe::Result error) override {
        // The output went away (headphones, a USB card): Oboe has already
        // closed the stream, here, in its own thread. Open it again from the
        // main thread, where the rest of AudioOutput lives
        if (error != oboe::Result::ErrorDisconnected) {
            // Oboe only documents reopening for a disconnect; anything else is
            // written to the log, so that it can be seen when the sound stops
            qWarning() << "Oboe stream error:" << oboe::convertToText(error);
            return;
        }
        if (AudioOutput* pOwner = m_pOwner.load(std::memory_order_acquire)) {
            QMetaObject::invokeMethod(pOwner, "restart", Qt::QueuedConnection);
        }
    }

  private:
    /// Each new underrun on the open stream makes the buffer one burst longer
    /// (up to its capacity), so a slow phone settles by itself
    void growBufferOnUnderrun(oboe::AudioStream* pStream) {
        const oboe::ResultWithValue<int32_t> xruns = pStream->getXRunCount();
        if (!xruns || xruns.value() <= m_lastXRuns) {
            return;
        }
        m_lastXRuns = xruns.value();
        const int32_t grown = pStream->getBufferSizeInFrames() + pStream->getFramesPerBurst();
        pStream->setBufferSizeInFrames(std::min(grown, pStream->getBufferCapacityInFrames()));
    }

    std::atomic<AudioOutput*> m_pOwner;
    int32_t m_lastXRuns = 0; // audio thread only
};

AudioOutput::AudioOutput(mixxx::FxStation* pStation, QObject* pParent)
        : QObject(pParent),
          m_pStation(pStation),
          m_sampleRate(kFallbackSampleRate),
          m_running(false) {
}

AudioOutput::~AudioOutput() {
    stop();
}

bool AudioOutput::start() {
    if (m_running) {
        return true;
    }
    auto pCallback = std::make_shared<OboeCallback>(this);

    oboe::AudioStreamBuilder builder;
    builder.setDirection(oboe::Direction::Output)
            ->setPerformanceMode(oboe::PerformanceMode::LowLatency)
            ->setSharingMode(kSharingMode)
            ->setUsage(oboe::Usage::Game)
            ->setContentType(oboe::ContentType::Music)
            // Float stereo is what the engine makes. If a device can't give
            // it, Oboe converts, so render() always gets what it expects
            ->setFormat(oboe::AudioFormat::Float)
            ->setFormatConversionAllowed(true)
            ->setChannelCount(oboe::ChannelCount::Stereo)
            ->setChannelConversionAllowed(true)
            // The sample rate is left to the device, which is the one with no
            // resampling; the engine follows it
            ->setDataCallback(pCallback)
            ->setErrorCallback(pCallback);

    std::shared_ptr<oboe::AudioStream> pStream;
    if (builder.openStream(pStream) != oboe::Result::OK || !pStream) {
        return false;
    }
    const int32_t sampleRate = pStream->getSampleRate();
    m_sampleRate.store(sampleRate > 0 ? sampleRate : kFallbackSampleRate);

    // Four bursts and at least 256 frames (two bursts underran: that is the
    // crackle); it grows by itself if the device still underruns
    const int32_t capacity = pStream->getBufferCapacityInFrames();
    if (capacity > 0) {
        pStream->setBufferSizeInFrames(
                std::min(std::max(4 * pStream->getFramesPerBurst(), 256), capacity));
    }
    // Tells the system that this thread has a deadline: it keeps it on a fast
    // core and raises the clock when the interface (two panels) loads the CPU.
    // Needs Android 13 and does nothing on older ones
    pStream->setPerformanceHintEnabled(true);
    qInfo() << "Oboe output:"
            << (pStream->getAudioApi() == oboe::AudioApi::AAudio ? "AAudio" : "OpenSL ES")
            << (pStream->getSharingMode() == oboe::SharingMode::Exclusive ? "exclusive" : "shared")
            << "rate" << sampleRate << "burst" << pStream->getFramesPerBurst()
            << "buffer" << pStream->getBufferSizeInFrames() << "of" << capacity;
    if (pStream->requestStart() != oboe::Result::OK) {
        pCallback->detach();
        pStream->close();
        return false;
    }
    m_pCallback = std::move(pCallback);
    m_pStream = std::move(pStream);
    m_running = true;
    return true;
}

void AudioOutput::stop() {
    if (m_pCallback) {
        m_pCallback->detach();
    }
    if (m_pStream) {
        m_pStream->requestStop();
        m_pStream->close();
        m_pStream.reset();
    }
    m_pCallback.reset();
    m_running = false;
}

#elif !defined(Q_OS_IOS)
// ---------------------------------------------------------------- Desktop
#include <QAudioFormat>
#include <QAudioSink>
#include <QIODevice>
#include <QMediaDevices>

namespace {
/// The device that QAudioSink reads from: it asks the engine for each block
class RenderDevice : public QIODevice {
  public:
    explicit RenderDevice(AudioOutput* pOutput, QObject* pParent)
            : QIODevice(pParent),
              m_pOutput(pOutput) {
        open(QIODevice::ReadOnly);
    }
    bool isSequential() const override {
        return true;
    }

  protected:
    qint64 readData(char* pData, qint64 maxSize) override {
        const int frames = static_cast<int>(maxSize / (2 * sizeof(float)));
        m_pOutput->render(reinterpret_cast<float*>(pData), frames);
        return static_cast<qint64>(frames) * 2 * sizeof(float);
    }
    qint64 writeData(const char*, qint64) override {
        return -1;
    }

  private:
    AudioOutput* const m_pOutput;
};
} // namespace

AudioOutput::AudioOutput(mixxx::FxStation* pStation, QObject* pParent)
        : QObject(pParent),
          m_pStation(pStation),
          m_sampleRate(kFallbackSampleRate),
          m_running(false),
          m_pSink(nullptr),
          m_pDevice(nullptr) {
}

AudioOutput::~AudioOutput() {
    stop();
}

bool AudioOutput::start() {
    if (m_running) {
        return true;
    }
    QAudioFormat format;
    format.setSampleRate(kFallbackSampleRate);
    format.setChannelCount(2);
    format.setSampleFormat(QAudioFormat::Float);
    m_sampleRate.store(kFallbackSampleRate);
    m_pSink = new QAudioSink(QMediaDevices::defaultAudioOutput(), format, this);
    m_pSink->setBufferSize(kFallbackSampleRate / 20 * 2 * static_cast<int>(sizeof(float)));
    m_pDevice = new RenderDevice(this, this);
    m_pSink->start(m_pDevice);
    m_running = true;
    return true;
}

void AudioOutput::stop() {
    if (m_pSink) {
        m_pSink->stop();
        delete m_pSink;
        m_pSink = nullptr;
    }
    delete m_pDevice;
    m_pDevice = nullptr;
    m_running = false;
}
#endif

void AudioOutput::restart() {
    stop();
    start();
}
