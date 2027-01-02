#!/bin/sh
# SPDX-License-Identifier: MIT
# SPDX-FileCopyrightText: 2027 Honey Badger Universe LLC
set -eu
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
DIST=${1:-"$HERE/dist"}
PROFILE=${SATCHEL_NOTARY_PROFILE:?Set SATCHEL_NOTARY_PROFILE to an existing notarytool Keychain profile}
APP="$DIST/Satchel Store.app"
ZIP="$DIST/Satchel-Store-macOS-universal.zip"
[ -d "$APP" ] || { echo "Missing app bundle: $APP" >&2; exit 1; }
[ -f "$ZIP" ] || { echo "Missing signed universal ZIP: $ZIP" >&2; exit 1; }
codesign --verify --deep --strict "$APP"
xcrun notarytool submit "$ZIP" --keychain-profile "$PROFILE" --wait
xcrun stapler staple "$APP"
xcrun stapler validate "$APP"
codesign --verify --deep --strict "$APP"
spctl --assess --type execute --verbose=2 "$APP"
rm -f "$ZIP" "$ZIP.sha256"
ditto -c -k --sequesterRsrc --keepParent "$APP" "$ZIP"
shasum -a 256 "$ZIP" > "$ZIP.sha256"
echo "Notarized and stapled release ready: $ZIP"
