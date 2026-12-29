# KP3 Control Center

An independent, bidirectional MIDI controller for the KORG KAOSS PAD KP3 hardware.
One shared engine, three products: a standalone application, a VST3 and an AU MIDI Effect.

It controls the real KP3 over MIDI. It does not process audio and does not emulate the KP3.

**Uputstvo na crnogorskom/srpskom: [Documentation/UserGuide/UPUTSTVO.md](Documentation/UserGuide/UPUTSTVO.md)**

## Build

Requirements: CMake 3.22+, Git, a C++20 compiler. JUCE 8.0.15 is downloaded automatically at one fixed commit.

| System | Tools | Command |
|---|---|---|
| Windows x64 | Visual Studio 2022 with C++ | `Scripts\build-windows.bat` |
| macOS 11+, Apple Silicon and Intel | Xcode | `Scripts/build-macos.sh --install` |
| Linux (extra, not a target platform) | see the `linux` job in `.github/workflows/build.yml` | `cmake -S . -B build && cmake --build build` |

**Without installing a compiler:** open the *Actions* tab on GitHub, choose *Build* and press *Run workflow*. It builds and
tests the Windows and macOS versions; download them from the finished run, under *Artifacts*.

Useful CMake options: `-DKP3_JUCE_PATH=<folder>` (offline build with your own JUCE), `-DKP3_BUILD_PLUGINS=OFF`,
`-DKP3_BUILD_TESTS=OFF`, `-DKP3_COPY_PLUGINS=ON`, `-DKP3_COMPANY_ID=com.yourname`.

Release steps: `Scripts/notarize-macos.sh` (needs an Apple Developer account) and
`Scripts/windows-installer.iss` (Inno Setup 6).

## Documentation

- [User guide (Montenegrin/Serbian)](Documentation/UserGuide/UPUTSTVO.md): installation, use, DAW routing, troubleshooting
- [Architecture](Documentation/Architecture/ARCHITECTURE.md)
- [MIDI implementation and limitations](Documentation/MIDI/MIDI_IMPLEMENTATION.md)
- [Test report and hardware checklist](Documentation/TEST_REPORT.md)

## Licence

AGPL-3.0, because of JUCE; see [LICENSE](LICENSE). Not affiliated with KORG Inc.
