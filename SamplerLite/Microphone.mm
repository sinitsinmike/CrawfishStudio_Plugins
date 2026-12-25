#import <AVFoundation/AVFoundation.h>
#include <functional>
void requestMicrophone(std::function<void(bool)> done){
    if (@available(macOS 10.14, *)) {
        [AVCaptureDevice requestAccessForMediaType:AVMediaTypeAudio completionHandler:^(BOOL allowed){
            dispatch_async(dispatch_get_main_queue(),^{done(allowed);});
        }];
    } else {
        // High Sierra predates the macOS microphone permission prompt.
        dispatch_async(dispatch_get_main_queue(),^{done(true);});
    }
}
