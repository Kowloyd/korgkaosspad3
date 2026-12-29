#!/bin/bash
# Optional release step. Requires an Apple Developer account and:
#   DEVELOPER_ID   "Developer ID Application: Name (TEAMID)"
#   NOTARY_PROFILE a keychain profile created with: xcrun notarytool store-credentials
set -euo pipefail
cd "$(dirname "$0")/.."
: "${DEVELOPER_ID:?}" "${NOTARY_PROFILE:?}"
stage="$(mktemp -d)"
cp -R "build/KP3Standalone_artefacts/Release/KP3 Control Center.app" \
      "build/KP3Plugin_artefacts/Release/VST3/KP3 Control Center.vst3" \
      "build/KP3Plugin_artefacts/Release/AU/KP3 Control Center.component" "$stage"
for f in "$stage"/*; do codesign --force --deep --options runtime --timestamp -s "$DEVELOPER_ID" "$f"; done
ditto -c -k "$stage" build/notarize.zip
xcrun notarytool submit build/notarize.zip --keychain-profile "$NOTARY_PROFILE" --wait
for f in "$stage"/*; do xcrun stapler staple "$f"; done
tar -czf build/KP3-Control-Center-macOS.tar.gz -C "$stage" .
echo "build/KP3-Control-Center-macOS.tar.gz"
