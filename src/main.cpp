#include <QCoreApplication>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QTimer>
#include <QtQml>

#if defined(Q_OS_ANDROID)
#include <QJniObject>
#endif
#if defined(Q_OS_IOS)
#include "platform/ios_support.h"
#endif

#include "audio/audiooutput.h"
#include "control/controlobject.h"
#include "control/persistentstate.h"
#include "control/qmlcontrolproxy.h"
#include "engine/fxstation/fxstation.h"

namespace {

#if defined(Q_OS_ANDROID)
/// The screen stays on while the app is in front: a sequencer that you play
/// live shouldn't go to sleep in the middle of a set
/// Full screen: no status bar, no navigation bar (they come back with a swipe
/// from the edge and hide again by themselves)
void goImmersive() {
    QNativeInterface::QAndroidApplication::runOnAndroidMainThread([] {
        QJniObject activity = QNativeInterface::QAndroidApplication::context();
        if (!activity.isValid()) {
            return;
        }
        QJniObject window = activity.callObjectMethod("getWindow", "()Landroid/view/Window;");
        if (!window.isValid()) {
            return;
        }
        QJniObject decor = window.callObjectMethod("getDecorView", "()Landroid/view/View;");
        if (decor.isValid()) {
            // LAYOUT_STABLE | LAYOUT_HIDE_NAVIGATION | LAYOUT_FULLSCREEN |
            // HIDE_NAVIGATION | FULLSCREEN | IMMERSIVE_STICKY
            constexpr jint kImmersive = 0x100 | 0x200 | 0x400 | 0x2 | 0x4 | 0x1000;
            decor.callMethod<void>("setSystemUiVisibility", "(I)V", kImmersive);
        }
    });
}

void keepScreenOn() {
    QNativeInterface::QAndroidApplication::runOnAndroidMainThread([] {
        QJniObject activity = QNativeInterface::QAndroidApplication::context();
        if (!activity.isValid()) {
            return;
        }
        QJniObject window = activity.callObjectMethod("getWindow", "()Landroid/view/Window;");
        if (window.isValid()) {
            constexpr jint kFlagKeepScreenOn = 0x00000080;
            window.callMethod<void>("addFlags", "(I)V", kFlagKeepScreenOn);
        }
    });
}
#endif

} // namespace

int main(int argc, char* argv[]) {
    QGuiApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("GrooveStation"));
    QCoreApplication::setApplicationName(QStringLiteral("GrooveStation"));

    // `import Mixxx 1.0 as Mixxx` in the QML files, as in Mixxx
    qmlRegisterType<QmlControlProxy>("Mixxx", 1, 0, "ControlProxy");

    // The engine makes all the controls ([FxStation] and [GrooveStation]) as
    // it is created, which is before the interface asks for them
    mixxx::FxStation station;
    AudioOutput audio(&station);

    // What is kept between runs (the patterns of the Groove Station have a
    // file of their own). Performance gestures are left out on purpose: play,
    // record, the pads, the effect switches, solo... the app starts quiet
    // and with every effect off, as people expect.
    PersistentState state;
    const QString fx = QStringLiteral("[FxStation]");
    for (const char* item : {"bpm", "quantize", "scene_type", "scene_dial", "scene_param1",
                 "scene_param2", "isolate_mode", "fx_source_input", "fx_source_xpad",
                 "xpad_instrument", "xpad_pitch", "xpad_volume", "xpad_bank", "release_type"}) {
        state.add(fx, QString::fromLatin1(item));
    }
    const QString groove = QStringLiteral("[GrooveStation]");
    state.add(groove, QStringLiteral("volume"));
    state.add(groove, QStringLiteral("quantize"));
    for (const QString& item : {QStringLiteral("synth_1_cutoff"),
                 QStringLiteral("synth_1_resonance"),
                 QStringLiteral("synth_1_decay"),
                 QStringLiteral("synth_2_cutoff"),
                 QStringLiteral("synth_2_resonance"),
                 QStringLiteral("synth_2_decay")}) {
        state.add(groove, item);
    }
    for (int track = 1; track <= mixxx::GrooveStation::kTracks; ++track) {
        state.add(groove, QStringLiteral("volume_%1").arg(track));
        state.add(groove, QStringLiteral("mute_%1").arg(track));
    }
    state.load();

    // Changes that the audio thread makes reach the interface from here
    QTimer flushTimer;
    flushTimer.setInterval(16);
    QObject::connect(&flushTimer, &QTimer::timeout, &ControlObject::flushPending);
    flushTimer.start();

    QQmlApplicationEngine engine;
    QObject::connect(
            &engine,
            &QQmlApplicationEngine::objectCreationFailed,
            &app,
            [] { QCoreApplication::exit(1); },
            Qt::QueuedConnection);
    engine.loadFromModule("GrooveApp", "Main");

    audio.start();
    // Android can kill the process once the app is in the background, with
    // no destructor run, so everything is written when the app leaves the
    // screen (it is also written by itself a moment after a change)
    const auto saveAll = [&station, &state] {
        station.saveState();
        state.save();
    };
    QObject::connect(&app, &QGuiApplication::applicationStateChanged, &state, [saveAll](Qt::ApplicationState appState) {
        if (appState != Qt::ApplicationActive) {
            saveAll();
        }
    });
    QObject::connect(&app, &QCoreApplication::aboutToQuit, &state, saveAll);
    // No sound while the app is in the background: nothing keeps it alive
    // there, and the output belongs to whoever is in front
    QObject::connect(&app, &QGuiApplication::applicationStateChanged, &audio, [&audio](Qt::ApplicationState state) {
        if (state == Qt::ApplicationSuspended) {
            audio.stop();
        } else if (state == Qt::ApplicationActive) {
            audio.start();
#if defined(Q_OS_ANDROID)
            goImmersive();
#endif
        }
    });

#if defined(Q_OS_ANDROID)
    keepScreenOn();
    goImmersive();
#elif defined(Q_OS_IOS)
    iosKeepScreenOn();
#endif

    return app.exec();
}
