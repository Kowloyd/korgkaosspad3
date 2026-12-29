# Test report

Version 1.0.0, 29 December 2026.

## Verified by running

On Linux x64 with GCC 13. The machine had no MIDI ports, so "virtual KP3" means a simulated pair of ports.

| Test | Result |
|---|---|
| Build of the standalone application, VST3 and tests | passed |
| Clang 18 check of every source file | passed, no errors |
| Protocol, mapping, clock, interpolation, preset and complete-engine tests (`KP3Tests`) | more than 2,400 checks passed |
| The same tests with ThreadSanitizer and with Address/UndefinedBehaviorSanitizer | passed, no reports |
| VST3 loaded in a test host: MIDI both ways, host parameters, editor, state (`KP3HostTest`) | passed |
| Standalone application started and running on a virtual display | passed |
| All pages rendered at 1180 x 780 and 1000 x 700 and inspected | passed |

## Not verified

- Building and running on Windows and macOS, and the AU format. The included GitHub workflow does this, including `auval`.
- Real MIDI ports, a real KORG KP3, and any commercial DAW, including Logic Pro.

## Checklist for the real KP3

Test sending and receiving separately, and note the KP3's MIDI FILTER setting each time.

| # | Check | KP3 to screen | Screen to KP3 |
|---|---|---|---|
| 1 | Pad X, CC 12 | [ ] | [ ] |
| 2 | Pad Y, CC 13 | [ ] | [ ] |
| 3 | Pad Touch, CC 92, values 0/127 | [ ] | [ ] |
| 4 | LEVEL slider, CC 93 | [ ] | [ ] |
| 5 | FX DEPTH, CC 94 | [ ] | [ ] |
| 6 | HOLD, CC 95, values 0/127 | [ ] | [ ] |
| 7 | SAMPLE A-D, notes 36-39, on and off | [ ] | [ ] |
| 8 | Program 0 shows FLt.1, 57 shows dLY.1, 127 shows Voc.4 | [ ] | [ ] |
| 9 | Clock: KP3 as source / as follower | [ ] | [ ] |
| 10 | Unplug and replug while a sample button is held | [ ] | [ ] |
| 11 | MIDI FILTER set to diS for CC: which direction stops | [ ] | [ ] |
| 12 | *Test connection*: does the KP3 answer | [ ] | |
