#!/bin/sh
# SPDX-License-Identifier: MIT
# SPDX-FileCopyrightText: 2027 Honey Badger Universe LLC
set -eu
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
OUT=${1:-"$HERE/dist"}
OUT=$(mkdir -p "$OUT" && CDPATH= cd -- "$OUT" && pwd)
cd "$HERE"
rm -rf "$HERE/.build/universal-release"
xcodebuild -scheme SatchelStore -configuration Release \
  -destination 'generic/platform=macOS' \
  -derivedDataPath "$HERE/.build/universal-release" \
  ARCHS='arm64 x86_64' ONLY_ACTIVE_ARCH=NO CODE_SIGNING_ALLOWED=NO build
BIN="$HERE/.build/universal-release/Build/Products/Release/SatchelStore"
RESOURCE="$HERE/.build/universal-release/Build/Products/Release/SatchelStore_SatchelStore.bundle"
APP="$OUT/Satchel Store.app"
rm -rf "$APP"
mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Resources/SatchelStore_SatchelStore.bundle"
cp "$BIN" "$APP/Contents/MacOS/SatchelStore"
cp "$HERE/Info.plist" "$APP/Contents/Info.plist"
cp -R "$RESOURCE"/. "$APP/Contents/Resources/SatchelStore_SatchelStore.bundle/"
IDENTITY=${SATCHEL_CODESIGN_IDENTITY:--}
if [ "$IDENTITY" = "-" ]; then
  codesign --force --sign - --timestamp=none "$APP"
else
  codesign --force --sign "$IDENTITY" --options runtime --timestamp "$APP"
fi
codesign --verify --deep --strict "$APP"
ARCHS=$(lipo -archs "$APP/Contents/MacOS/SatchelStore")
echo "$ARCHS" | grep -qw arm64
echo "$ARCHS" | grep -qw x86_64
/usr/libexec/PlistBuddy -c 'Print :CFBundleIdentifier' "$APP/Contents/Info.plist" >/dev/null
/usr/bin/ditto -c -k --sequesterRsrc --keepParent "$APP" "$OUT/Satchel-Store-macOS-universal.zip"
shasum -a 256 "$OUT/Satchel-Store-macOS-universal.zip" > "$OUT/Satchel-Store-macOS-universal.zip.sha256"
echo "Universal development build ready: $OUT/Satchel-Store-macOS-universal.zip"
if [ "$IDENTITY" = "-" ]; then
  echo "This is ad-hoc signed; it is not Developer ID signed or notarized."
else
  echo "Signed with Developer ID identity: $IDENTITY. Notarization is still required before public distribution."
fi
