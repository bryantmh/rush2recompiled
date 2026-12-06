#!/usr/bin/env bash
# Gets a development provisioning profile for the iOS bundle id, once per device and team (docs/ios.md, "Run on a
# device"). Xcode only makes profiles for its own projects, so this builds an empty stub app with the same bundle id
# in tmp/profile-stub; tools/ios/device_run.sh then reuses its embedded.mobileprovision and entitlements.
#
#   bash tools/ios/make_profile.sh <team id> <device UDID>
#
# The team id is in Xcode > Settings > Accounts (a free Personal Team works; its installs expire after 7 days). Xcode
# must be signed in to that account. RUSH2_IOS_BUNDLE_ID overrides the bundle id (it must match the CMake variable).
set -euo pipefail
[ $# -eq 2 ] || { sed -n 6p "$0" >&2; exit 2; }
SRC="$(cd "$(dirname "$0")/../.." && pwd)"
TEAM="$1"; DEV="$2"
BUNDLE_ID="${RUSH2_IOS_BUNDLE_ID:-com.rush2recompiled.Rush2Recompiled}"
STUB="$SRC/tmp/profile-stub"
mkdir -p "$STUB"
cat > "$STUB/CMakeLists.txt" <<CMAKE
cmake_minimum_required(VERSION 3.20)
project(Stub C)
file(WRITE \${CMAKE_BINARY_DIR}/m.c "int main(void){return 0;}\n")
add_executable(Rush2Recompiled MACOSX_BUNDLE \${CMAKE_BINARY_DIR}/m.c)
set_target_properties(Rush2Recompiled PROPERTIES
  MACOSX_BUNDLE_GUI_IDENTIFIER $BUNDLE_ID
  XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER $BUNDLE_ID
  XCODE_ATTRIBUTE_DEVELOPMENT_TEAM $TEAM
  XCODE_ATTRIBUTE_CODE_SIGN_STYLE Automatic)
CMAKE
cmake -S "$STUB" -B "$STUB/b" -G Xcode -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphoneos -DCMAKE_XCODE_GENERATE_SCHEME=ON > /dev/null
xcodebuild -project "$STUB/b/Stub.xcodeproj" -scheme Rush2Recompiled -sdk iphoneos -configuration Debug \
    -allowProvisioningUpdates -allowProvisioningDeviceRegistration -destination "id=$DEV" SYMROOT="$STUB/b" > "$STUB/xcodebuild.log" 2>&1 \
    || { tail -20 "$STUB/xcodebuild.log"; exit 1; }
[ -f "$STUB/b/Debug-iphoneos/Rush2Recompiled.app/embedded.mobileprovision" ] || { echo "No profile made." >&2; exit 1; }
echo "Profile ready in $STUB."
