#!/bin/sh
# SPDX-License-Identifier: MIT
# SPDX-FileCopyrightText: 2027 Honey Badger Universe LLC
set -eu
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(CDPATH= cd -- "$HERE/../../.." && pwd)
CONFIG=${1:-release}
cd "$HERE"
xcrun swift build -c "$CONFIG"
BIN="$HERE/.build/out/Products/Release/SatchelStore"
[ "$CONFIG" = release ] || BIN="$HERE/.build/out/Products/Debug/SatchelStore"
APP="$HERE/.build/Satchel Store.app"
rm -rf "$APP"
mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Resources"
cp "$BIN" "$APP/Contents/MacOS/SatchelStore"
cp Info.plist "$APP/Contents/Info.plist"
RESOURCE="$HERE/.build/out/Products/$( [ "$CONFIG" = release ] && echo Release || echo Debug )/SatchelStore_SatchelStore.bundle"
if [ -d "$RESOURCE" ]; then
  mkdir -p "$APP/Contents/Resources/SatchelStore_SatchelStore.bundle"
  cp -R "$RESOURCE"/. "$APP/Contents/Resources/SatchelStore_SatchelStore.bundle/"
fi
codesign --force --sign - --timestamp=none "$APP"
echo "Built $APP"
