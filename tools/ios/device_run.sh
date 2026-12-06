#!/usr/bin/env bash
# Builds the device version, signs it with your Apple Development identity, installs it on a connected iPhone or iPad
# and launches it, leaving it running; its first seconds of output go to tmp/ios-dev-run.log (docs/ios.md, "Run on a device").
#
#   bash tools/ios/device_run.sh <device UDID> <signing identity SHA-1> [seconds to watch, default 40; 0 installs without launching]
#
# Needs: tools/ios/build_app.sh <dump> run once (tmp/ios-sim-dev, tmp/host-tools), and a provisioning profile for the
# bundle id from tools/ios/make_profile.sh (RUSH2_IOS_PROFILE_DIR, default tmp/profile-stub), whose
# embedded.mobileprovision and entitlements are reused. The ROM is already in the app: the build copies
# RUSH2_ROM_DIR/rush2.us.z64 (made by build_app.sh from your dump) into the bundle, so nothing is copied to the device.
set -euo pipefail
[ $# -ge 2 ] || { sed -n 5p "$0" >&2; exit 2; }
SRC="$(cd "$(dirname "$0")/../.." && pwd)"
DEV="$1"; ID="$2"; WATCH="${3:-40}"
APP="$SRC/tmp/ios-sim-dev/Rush2Recompiled.app"
PROFILE_DIR="${RUSH2_IOS_PROFILE_DIR:-$SRC/tmp/profile-stub}"
STUB="$PROFILE_DIR/b/Debug-iphoneos/Rush2Recompiled.app"
ENT="$PROFILE_DIR/ent.plist"
export PATH="$SRC/tmp/host-tools:$PATH"
[ -f "$SRC/tmp/ios-sim-dev/build.ninja" ] || { echo "No device build tree: run tools/ios/build_app.sh <dump> first." >&2; exit 1; }
[ -f "$STUB/embedded.mobileprovision" ] \
    || { echo "No provisioning profile in $PROFILE_DIR: run tools/ios/make_profile.sh <team id> <UDID> first." >&2; exit 1; }

cmake "$SRC/tmp/ios-sim-dev" > "$SRC/tmp/ios-configure.log" 2>&1 \
    || { tail -20 "$SRC/tmp/ios-configure.log"; exit 1; }   # picks up a ROM added to RUSH2_ROM_DIR since
# A build made before the other games left the bundle may have put their files in the .app; the build never removes them.
rm -rf "$APP"/rush1.z64 "$APP"/rush2049.z64 "$APP"/calspeed.z64 "$APP"/arcade "$APP"/ps1 "$APP"/dc2049
echo "Building tmp/ios-sim-dev (log: tmp/ios-dev-build.log)"
cmake --build "$SRC/tmp/ios-sim-dev" > "$SRC/tmp/ios-dev-build.log" 2>&1 || { tail -20 "$SRC/tmp/ios-dev-build.log"; exit 1; }
BUNDLE_ID="$(/usr/libexec/PlistBuddy -c 'Print CFBundleIdentifier' "$APP/Info.plist")"

# Sign the embedded libraries first, then the app with the profile's entitlements.
cp "$STUB/embedded.mobileprovision" "$APP/"
codesign -d --entitlements "$ENT" --xml "$STUB" 2>/dev/null
for f in "$APP"/Frameworks/*.dylib; do codesign --force -s "$ID" "$f" > /dev/null; done
codesign --force -s "$ID" --entitlements "$ENT" "$APP" > /dev/null

echo "Installing on $DEV"
xcrun devicectl device install app --device "$DEV" "$APP" > /dev/null
[ "$WATCH" = 0 ] && { echo "Installed $BUNDLE_ID (not launched)."; exit 0; }
xcrun devicectl device process launch --device "$DEV" --terminate-existing --console "$BUNDLE_ID" \
    > "$SRC/tmp/ios-dev-run.log" 2>&1 &
PID=$!
sleep "$WATCH"; kill $PID 2>/dev/null || true
head -60 "$SRC/tmp/ios-dev-run.log" | cut -c1-300
# Ending the console session ends the app too, so start it again without one: it stays open to play.
xcrun devicectl device process launch --device "$DEV" "$BUNDLE_ID" > /dev/null 2>&1 \
    && echo "The app is running on the device." \
    || echo "Couldn't reopen the app (is the device unlocked?): open it from the home screen."
