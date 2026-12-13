#pragma once

#include <QtGlobal>

#if defined(Q_OS_IOS)
/// The screen stays on while the app is in front (a sequencer played live
/// shouldn't dim in the middle of a set). Call from the main thread.
void iosKeepScreenOn();
#endif
