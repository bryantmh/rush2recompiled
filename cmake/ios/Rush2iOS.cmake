# iOS (iPhone and iPad) packaging of the game target. The root CMakeLists.txt includes this file and calls
# rush2_configure_ios() when CMAKE_SYSTEM_NAME is iOS; nothing here runs for the desktop builds. Notes: docs/ios.md.
#
# The bundle holds the Rush 2 ROM of the person who built it (the <target>_rom target below) and no other game data: the
# other games' files are copied into the app's Documents folder (tools/ios/add_game.py, docs/ios.md).

set(RUSH2_IOS_BUNDLE_ID "com.rush2recompiled.Rush2Recompiled" CACHE STRING
    "iOS bundle identifier; must match the provisioning profile used to sign the app")
set(RUSH2_IOS_DIR "${CMAKE_CURRENT_LIST_DIR}")

function(rush2_configure_ios target)
    file(STRINGS "${CMAKE_SOURCE_DIR}/VERSION" version LIMIT_COUNT 1)
    string(STRIP "${version}" version)

    # iOS-only sources (src/ios/): the UIKit entry point and the platform helpers of include/ios_platform.h.
    target_sources(${target} PRIVATE
        "${CMAKE_SOURCE_DIR}/src/ios/ios_main.cpp"
        "${CMAKE_SOURCE_DIR}/src/ios/ios_defaults.cpp"
        "${CMAKE_SOURCE_DIR}/src/ios/ios_roms.cpp"
        "${CMAKE_SOURCE_DIR}/src/ios/ios_net.cpp"
        "${CMAKE_SOURCE_DIR}/src/ios/ios_upnp.cpp"
        "${CMAKE_SOURCE_DIR}/src/ios/ios_platform.mm")
    # No UPnP on iOS: ios_upnp.cpp replaces online_upnp.cpp, and miniupnpc isn't built (CMakeLists.txt).
    set_source_files_properties("${CMAKE_SOURCE_DIR}/src/online/online_upnp.cpp" PROPERTIES HEADER_FILE_ONLY ON)

    # Bundle and Info.plist (cmake/ios/Info.plist.in reads these MACOSX_BUNDLE_* properties).
    set_target_properties(${target} PROPERTIES
        MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_INFO_PLIST "${RUSH2_IOS_DIR}/Info.plist.in"
        MACOSX_BUNDLE_GUI_IDENTIFIER "${RUSH2_IOS_BUNDLE_ID}"
        MACOSX_BUNDLE_BUNDLE_NAME "Rush 2 Recompiled"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${version}"
        MACOSX_BUNDLE_BUNDLE_VERSION "${version}"
        BUILD_RPATH "@executable_path/Frameworks"
        INSTALL_RPATH "@executable_path/Frameworks"
        # Used by the Xcode generator only (tmp/ios-xcode, docs/ios.md).
        XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER "${RUSH2_IOS_BUNDLE_ID}"
        XCODE_ATTRIBUTE_TARGETED_DEVICE_FAMILY "1,2"
        XCODE_ATTRIBUTE_IPHONEOS_DEPLOYMENT_TARGET "${CMAKE_OSX_DEPLOYMENT_TARGET}"
        XCODE_ATTRIBUTE_LD_RUNPATH_SEARCH_PATHS "@executable_path/Frameworks")

    # SDL2 is sdl2-compat over SDL3, both dynamic libraries (SDL3 has the UIScene life cycle the iOS 26+ SDK requires;
    # tools/ios/build_deps.sh builds them). Embed both in the bundle's Frameworks folder. sdl2-compat dlopens
    # libSDL3.dylib by that name, so SDL3 is also copied under it.
    get_filename_component(sdl_lib_dir "${SDL2_DIR}/../.." ABSOLUTE)
    if (NOT EXISTS "${sdl_lib_dir}/libSDL2-2.0.0.dylib" OR NOT EXISTS "${sdl_lib_dir}/libSDL3.0.dylib")
        message(FATAL_ERROR "iOS: libSDL2-2.0.0.dylib and libSDL3.0.dylib not found in ${sdl_lib_dir}. "
            "Run tools/ios/build_deps.sh first (docs/ios.md).")
    endif()
    # A target of its own that runs on every build (copy_if_different makes it cheap), so a rebuilt SDL3 or
    # sdl2-compat (another SDL3_TAG, docs/ios.md) reaches the bundle even when the game doesn't relink.
    set(frameworks_dir "$<TARGET_FILE_DIR:${target}>/Frameworks")
    add_custom_target(${target}_embed_sdl ALL
        COMMAND ${CMAKE_COMMAND} -E make_directory "${frameworks_dir}"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${sdl_lib_dir}/libSDL2-2.0.0.dylib" "${frameworks_dir}/libSDL2-2.0.0.dylib"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${sdl_lib_dir}/libSDL3.0.dylib" "${frameworks_dir}/libSDL3.0.dylib"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${sdl_lib_dir}/libSDL3.0.dylib" "${frameworks_dir}/libSDL3.dylib"
        COMMENT "Embedding the SDL libraries in the iOS app bundle"
        VERBATIM)
    add_dependencies(${target}_embed_sdl ${target})

    # App icon: compile the asset catalog (icons/ios/Assets.xcassets, drawn by tools/build_icons.py) into the bundle
    # with actool, which writes Assets.car and the AppIcon*.png files that the Info.plist's CFBundleIcons name. The
    # target runs on every build, after the link, because the bundle's contents are only there then (about a second).
    string(TOLOWER "${CMAKE_OSX_SYSROOT}" sysroot_lower)
    if (sysroot_lower MATCHES "simulator")
        set(icon_platform iphonesimulator)
    else()
        set(icon_platform iphoneos)
    endif()
    add_custom_target(${target}_app_icon ALL
        COMMAND xcrun actool "${CMAKE_SOURCE_DIR}/icons/ios/Assets.xcassets"
            --compile "$<TARGET_FILE_DIR:${target}>" --platform ${icon_platform}
            --minimum-deployment-target ${CMAKE_OSX_DEPLOYMENT_TARGET} --app-icon AppIcon
            --target-device iphone --target-device ipad
            --output-partial-info-plist "${CMAKE_BINARY_DIR}/AppIcon-partial.plist"
        COMMENT "Compiling the app icon"
        VERBATIM)
    add_dependencies(${target}_app_icon ${target})

    # The ROM: the person building the app has their own dump on this Mac (tools/ios/build_app.sh made
    # rush2.us.z64 from it in RUSH2_ROM_DIR), so the app is built with it and never asks for one. It is copied into the
    # bundle only (never into the source tree) and the app imports it at start (auto_import_rom in src/main.cpp). A
    # built app holds the game: install it only on your own devices and never share it (docs/ios.md). Without the file
    # the build still works and the app asks for the ROM as before.
    if (DEFINED ENV{RUSH2_ROM_DIR} AND NOT "$ENV{RUSH2_ROM_DIR}" STREQUAL "")
        set(rom_dir "$ENV{RUSH2_ROM_DIR}")
    else()
        set(rom_dir "$ENV{HOME}/Rush2ROM")
    endif()
    if (EXISTS "${rom_dir}/rush2.us.z64")
        add_custom_target(${target}_rom ALL
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "${rom_dir}/rush2.us.z64" "$<TARGET_FILE_DIR:${target}>/rush2.us.z64"
            COMMENT "Putting the ROM in the app bundle"
            VERBATIM)
        add_dependencies(${target}_rom ${target})
    else()
        message(WARNING "iOS: ${rom_dir}/rush2.us.z64 not found, so the app is built without a ROM and will ask for one. "
            "Run tools/ios/build_app.sh <dump> first.")
    endif()

    # The other games (ROMs, arcade data, discs) are not built in: the player drops them in the app's Documents from
    # Finder and src/ios/ios_roms.cpp finds them at start (docs/ios.md, "Other games").

    # System frameworks: UIKit and Metal for the window and RT64, the rest for SDL's input, haptics and audio.
    target_link_libraries(${target} PRIVATE ${CMAKE_DL_LIBS} Threads::Threads
        "-framework UIKit" "-framework Foundation" "-framework Metal" "-framework QuartzCore"
        "-framework CoreGraphics" "-framework GameController" "-framework CoreHaptics" "-framework CoreMotion"
        "-framework AudioToolbox" "-framework AVFoundation" "-framework CoreAudio" "-framework CoreVideo"
        "-framework CoreFoundation" "-framework Security" "-framework ImageIO" "-framework UniformTypeIdentifiers"
        z)
endfunction()
