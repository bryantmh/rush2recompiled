// iOS platform helpers declared in include/ios_platform.h (docs/ios.md).
#include "ios_platform.h"

#import <Foundation/Foundation.h>

namespace rush2::ios {

std::filesystem::path documents_directory() {
    @autoreleasepool {
        NSURL* url = [[NSFileManager defaultManager] URLsForDirectory:NSDocumentDirectory
                                                            inDomains:NSUserDomainMask].firstObject;
        if (url == nil) {
            return {};
        }
        return std::filesystem::path{ url.fileSystemRepresentation };
    }
}

std::filesystem::path bundle_directory() {
    @autoreleasepool {
        NSString* path = NSBundle.mainBundle.bundlePath;
        return path == nil ? std::filesystem::path{} : std::filesystem::path{ path.fileSystemRepresentation };
    }
}

} // namespace rush2::ios
