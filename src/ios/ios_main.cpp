// iOS entry point (docs/ios.md, "SDL on iOS").
//
// SDL3 has to start UIKit itself (UIApplicationMain with the UIScene life cycle the iOS 26+ SDK requires), then call
// the game's main on its own terms. sdl2-compat ships no SDL2main for iOS, so main.cpp leaves SDL_MAIN_HANDLED
// undefined on iOS (SDL_main.h renames its main to SDL_main) and the real main here only hands over to SDL.
#include "ios_platform.h"

#if RUSH2_IOS
extern "C" int SDL_UIKitRunApp(int argc, char* argv[], int (*main_function)(int, char*[]));
extern "C" int SDL_main(int argc, char* argv[]);

int main(int argc, char* argv[]) {
    return SDL_UIKitRunApp(argc, argv, SDL_main);
}
#endif
