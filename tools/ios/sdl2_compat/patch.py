"""Makes a temporary clone of sdl2-compat build for iOS (its own iOS support doesn't compile). Run by
tools/ios/build_deps.sh on tmp/sdl2-compat-src; edits only that clone, nothing here goes upstream (docs/ios.md).

Usage: python3 tools/ios/sdl2_compat/patch.py <sdl2-compat dir>
Fixes: Cocoa-only helper file replaced (tools/ios/sdl2_compat/sdl2_compat_objc_ios.m); iPhoneSet* prototypes (unbalanced
parenthesis, wrong macro); desktop OpenGL headers swapped for OpenGLES types; AppKit link replaced by Foundation.
"""
import shutil
import sys
from pathlib import Path

root = Path(sys.argv[1])
here = Path(__file__).resolve().parent


def edit(rel, pairs):
    p = root / rel
    s = p.read_text()
    for old, new in pairs:
        if old in s:
            s = s.replace(old, new, 1)
        elif new not in s:  # Neither the original nor the fix: sdl2-compat changed upstream.
            print(f"warning: {rel}: fix not applied, text not found: {old[:60]!r}", file=sys.stderr)
    p.write_text(s)


shutil.copy(here / "sdl2_compat_objc_ios.m", root / "src/sdl2_compat_objc.m")
edit("src/sdl2_protos.h", [(
    "SDL2_PROTO(int,iPhoneSetAnimationCallback,(SDL_Window *a, int b, void (SDLCALL *c)(void *))\n",
    "SDL2_PROTO(int,iPhoneSetAnimationCallback,(SDL_Window *a, int b, void (SDLCALL *c)(void *), void *d))\n")])
edit("src/sdl3_syms.h", [
    ("SDL3_SYM(void,iPhoneSetEventPump,SetiOSEventPump,(bool a),(a),)", "SDL3_SYM(void,SetiOSEventPump,(bool a),(a),)")])
edit("src/sdl2_compat.c", [(
    "#include <SDL3/SDL_opengl.h>\n#include <SDL3/SDL_opengl_glext.h>\n",
    "#ifndef SDL_PLATFORM_IOS\n#include <SDL3/SDL_opengl.h>\n#include <SDL3/SDL_opengl_glext.h>\n#else\n"
    "#include <OpenGLES/ES2/gl.h>\n#ifndef GLAPIENTRY\n#define GLAPIENTRY\n#define GL_TEXTURE0_ARB GL_TEXTURE0\n"
    "#define GL_TEXTURE1_ARB GL_TEXTURE1\n#define GL_TEXTURE2_ARB GL_TEXTURE2\n#endif\n#endif\n")])
edit("CMakeLists.txt", [('"-Wl,-framework,AppKit"', '"-Wl,-framework,Foundation"')])
