#include "platform/ios_support.h"

#import <UIKit/UIKit.h>

void iosKeepScreenOn() {
    [UIApplication sharedApplication].idleTimerDisabled = YES;
}
