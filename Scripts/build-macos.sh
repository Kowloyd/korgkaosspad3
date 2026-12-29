#!/bin/bash
# Universal build for Apple Silicon and Intel. Add --install to copy the results into place.
set -euo pipefail
cd "$(dirname "$0")/.."
cmake -S . -B build -G Xcode
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure

app="build/KP3Standalone_artefacts/Release/KP3 Control Center.app"
vst3="build/KP3Plugin_artefacts/Release/VST3/KP3 Control Center.vst3"
au="build/KP3Plugin_artefacts/Release/AU/KP3 Control Center.component"
for f in "$app" "$vst3" "$au"; do codesign --force --deep -s - "$f"; done

if [[ "${1:-}" == "--install" ]]; then
    mkdir -p ~/Applications ~/Library/Audio/Plug-Ins/VST3 ~/Library/Audio/Plug-Ins/Components
    ditto "$app"  ~/Applications/"KP3 Control Center.app"
    ditto "$vst3" ~/Library/Audio/Plug-Ins/VST3/"KP3 Control Center.vst3"
    ditto "$au"   ~/Library/Audio/Plug-Ins/Components/"KP3 Control Center.component"
    killall -9 AudioComponentRegistrar 2>/dev/null || true
    echo "Installed for the current user."
else
    printf 'Done:\n  %s\n  %s\n  %s\n' "$app" "$vst3" "$au"
fi
