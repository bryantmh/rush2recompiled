// Replacement for sdl2-compat's src/sdl2_compat_objc.m when building for iOS (the original needs Cocoa). Written for
// this project; it is copied over the file in the temporary sdl2-compat clone by tools/ios/sdl2_compat/patch.py and is not
// meant for upstream. Provides the two helpers sdl2_compat.c calls.
#import <Foundation/Foundation.h>

__attribute__((visibility("hidden"))) void SDL2Compat_NSLog(const char *prefix, const char *text)
{
    if (prefix && *prefix) {
        NSLog(@"%s%s", prefix, text);
    } else {
        NSLog(@"%s", text);
    }
}

__attribute__((visibility("hidden"))) void error_dialog(const char *errorMsg)
{
    NSLog(@"Fatal error! Cannot continue! %s", errorMsg);
}
