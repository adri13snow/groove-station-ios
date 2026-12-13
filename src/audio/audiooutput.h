#pragma once

#include <QObject>
#include <atomic>

#if defined(Q_OS_ANDROID)
#include <memory>

namespace oboe {
class AudioStream;
} // namespace oboe
#elif defined(Q_OS_IOS)
// iOS: CoreAudio (RemoteIO) in audiooutput_ios.mm, nothing to declare here
#else
class QAudioSink;
class QIODevice;
#endif

namespace mixxx {
class FxStation;
}

/// Plays what the FX Station makes (the Groove Station inside it, and the
/// effects over it) on the default output. Android: Oboe (Google's native
/// audio library: AAudio underneath, with the workarounds for each device),
/// in low latency mode. iOS: CoreAudio RemoteIO. Elsewhere (to try the app on a computer): QAudioSink.
class AudioOutput : public QObject {
    Q_OBJECT
  public:
    explicit AudioOutput(mixxx::FxStation* pStation, QObject* pParent = nullptr);
    ~AudioOutput() override;

    bool start();
    void stop();
    bool isRunning() const {
        return m_running;
    }
    int sampleRate() const {
        return m_sampleRate;
    }

    /// Fills interleaved stereo. Called by the audio thread (or, with
    /// QAudioSink, by its device).
    void render(float* pOut, int frames);

  private slots:
    void restart();

  private:
#if defined(Q_OS_ANDROID)
    /// What Oboe calls back (defined in audiooutput.cpp)
    class OboeCallback;
#endif

    mixxx::FxStation* const m_pStation;
    std::atomic<int> m_sampleRate;
    bool m_running;

#if defined(Q_OS_ANDROID)
    std::shared_ptr<OboeCallback> m_pCallback;
    std::shared_ptr<oboe::AudioStream> m_pStream;
#elif defined(Q_OS_IOS)
    void* m_pAudioUnit;  // AudioUnit (RemoteIO), owned by audiooutput_ios.mm
    void* m_pObservers;  // NSMutableArray of notification tokens
#else
    QAudioSink* m_pSink;
    QIODevice* m_pDevice;
#endif
};
