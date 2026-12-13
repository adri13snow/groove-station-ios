// iOS audio output: CoreAudio RemoteIO unit, pulling float stereo from
// AudioOutput::render() on the system's real-time audio thread.
#include "audio/audiooutput.h"

#include <QDebug>
#include <QGuiApplication>
#include <QMetaObject>

#import <AVFoundation/AVFoundation.h>
#import <AudioToolbox/AudioToolbox.h>

namespace {
constexpr int kFallbackSampleRate = 48000;
// ~5 ms at 48 kHz; iOS grants what the hardware allows. A bigger value is
// safer on old devices if you hear crackle.
constexpr double kPreferredBufferFrames = 256.0;

OSStatus renderCallback(void* pRefCon,
        AudioUnitRenderActionFlags*,
        const AudioTimeStamp*,
        UInt32,
        UInt32 frames,
        AudioBufferList* pData) {
    auto* pOutput = static_cast<AudioOutput*>(pRefCon);
    float* pOut = static_cast<float*>(pData->mBuffers[0].mData);
    if (!pOutput || !pOut) {
        return noErr;
    }
    pOutput->render(pOut, static_cast<int>(frames));
    return noErr;
}
} // namespace

AudioOutput::AudioOutput(mixxx::FxStation* pStation, QObject* pParent)
        : QObject(pParent),
          m_pStation(pStation),
          m_sampleRate(kFallbackSampleRate),
          m_running(false),
          m_pAudioUnit(nullptr),
          m_pObservers(nullptr) {
    // Phone call, Siri, another app taking the audio: the system stops our
    // unit; restart when it is over. A new output (headphones, Bluetooth)
    // can change the sample rate, so the unit is rebuilt then too.
    NSMutableArray* observers = [NSMutableArray array];
    NSNotificationCenter* center = [NSNotificationCenter defaultCenter];
    NSOperationQueue* mainQueue = [NSOperationQueue mainQueue];
    AudioOutput* pThis = this;

    [observers addObject:[center addObserverForName:AVAudioSessionInterruptionNotification
                                             object:nil
                                              queue:mainQueue
                                         usingBlock:^(NSNotification* note) {
        NSUInteger type = [note.userInfo[AVAudioSessionInterruptionTypeKey] unsignedIntegerValue];
        if (type == AVAudioSessionInterruptionTypeBegan) {
            pThis->stop();
        } else if (QGuiApplication::applicationState() == Qt::ApplicationActive) {
            QMetaObject::invokeMethod(pThis, "restart", Qt::QueuedConnection);
        }
    }]];
    [observers addObject:[center addObserverForName:AVAudioSessionRouteChangeNotification
                                             object:nil
                                              queue:mainQueue
                                         usingBlock:^(NSNotification* note) {
        NSUInteger reason = [note.userInfo[AVAudioSessionRouteChangeReasonKey] unsignedIntegerValue];
        if ((reason == AVAudioSessionRouteChangeReasonNewDeviceAvailable ||
                    reason == AVAudioSessionRouteChangeReasonOldDeviceUnavailable) &&
                pThis->m_running) {
            QMetaObject::invokeMethod(pThis, "restart", Qt::QueuedConnection);
        }
    }]];
    m_pObservers = (void*)CFBridgingRetain(observers);
}

AudioOutput::~AudioOutput() {
    stop();
    if (m_pObservers) {
        NSMutableArray* observers = (NSMutableArray*)CFBridgingRelease(m_pObservers);
        for (id token in observers) {
            [[NSNotificationCenter defaultCenter] removeObserver:token];
        }
        m_pObservers = nullptr;
    }
}

bool AudioOutput::start() {
    if (m_running) {
        return true;
    }
    NSError* error = nil;
    AVAudioSession* session = [AVAudioSession sharedInstance];
    // Playback: sounds even with the silent switch on, as an instrument should
    if (![session setCategory:AVAudioSessionCategoryPlayback
                         mode:AVAudioSessionModeDefault
                      options:0
                        error:&error]) {
        qWarning() << "AVAudioSession category failed:" << error.localizedDescription.UTF8String;
        return false;
    }
    [session setPreferredSampleRate:kFallbackSampleRate error:nil];
    [session setPreferredIOBufferDuration:kPreferredBufferFrames / kFallbackSampleRate error:nil];
    if (![session setActive:YES error:&error]) {
        qWarning() << "AVAudioSession activation failed:" << error.localizedDescription.UTF8String;
        return false;
    }
    const int sampleRate = static_cast<int>(session.sampleRate);
    m_sampleRate.store(sampleRate > 0 ? sampleRate : kFallbackSampleRate);

    AudioComponentDescription desc = {};
    desc.componentType = kAudioUnitType_Output;
    desc.componentSubType = kAudioUnitSubType_RemoteIO;
    desc.componentManufacturer = kAudioUnitManufacturer_Apple;
    AudioComponent component = AudioComponentFindNext(nullptr, &desc);
    AudioUnit unit = nullptr;
    if (!component || AudioComponentInstanceNew(component, &unit) != noErr) {
        return false;
    }

    // Interleaved float stereo: what the engine makes. RemoteIO converts.
    AudioStreamBasicDescription format = {};
    format.mSampleRate = m_sampleRate.load();
    format.mFormatID = kAudioFormatLinearPCM;
    format.mFormatFlags = kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked;
    format.mBitsPerChannel = 32;
    format.mChannelsPerFrame = 2;
    format.mBytesPerFrame = 2 * sizeof(float);
    format.mFramesPerPacket = 1;
    format.mBytesPerPacket = format.mBytesPerFrame;

    AURenderCallbackStruct callback = {renderCallback, this};
    if (AudioUnitSetProperty(unit, kAudioUnitProperty_StreamFormat,
                kAudioUnitScope_Input, 0, &format, sizeof(format)) != noErr ||
            AudioUnitSetProperty(unit, kAudioUnitProperty_SetRenderCallback,
                    kAudioUnitScope_Input, 0, &callback, sizeof(callback)) != noErr ||
            AudioUnitInitialize(unit) != noErr ||
            AudioOutputUnitStart(unit) != noErr) {
        AudioComponentInstanceDispose(unit);
        return false;
    }
    qInfo() << "CoreAudio output: rate" << m_sampleRate.load() << "buffer"
            << static_cast<int>(session.IOBufferDuration * m_sampleRate.load()) << "frames";
    m_pAudioUnit = unit;
    m_running = true;
    return true;
}

void AudioOutput::stop() {
    if (m_pAudioUnit) {
        AudioUnit unit = static_cast<AudioUnit>(m_pAudioUnit);
        // Stop returns once the audio thread is out of the callback
        AudioOutputUnitStop(unit);
        AudioUnitUninitialize(unit);
        AudioComponentInstanceDispose(unit);
        m_pAudioUnit = nullptr;
    }
    m_running = false;
}
