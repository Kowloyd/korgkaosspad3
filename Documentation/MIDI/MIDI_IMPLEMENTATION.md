# MIDI implementation

Sources: KORG KP3 Owner's Manual ("Messages transmitted and received") and KORG "MIDI Implementation Chart / Effect
Program List" for the KP3.

| Control | Message | Factory number |
|---|---|---|
| Pad X / Pad Y | Control Change | 12 / 13 |
| Pad Touch | Control Change | 92 (off 0, on 127) |
| LEVEL slider | Control Change | 93; playback volume of all sample banks |
| FX DEPTH | Control Change | 94 |
| HOLD | Control Change | 95 (off 0, on 127) |
| SAMPLE A-D | Note On / Note Off | 36-39 |
| Program | Program Change | 0-127 |
| Tempo | Timing Clock | 24 per quarter note |

Every number, channel, range and direction can be changed on the MIDI Matrix page.

## Order of outgoing messages

- Program Change is sent first, followed by a pause (default 50 ms) before other values.
- Pad position is sent before Touch on, and the final position before Touch off.
- Continuous controls: at most one message per control every 10 ms by default. X and Y together use at most about 20 %
  of a DIN connection.

## Assumptions to confirm on a real KP3

These are not stated clearly in the sources:

- Program Change number *n* selects entry *n+1* of KORG's printed list (0 = FLt.1, 127 = Voc.4).
- The on/off values 0 and 127 for Touch and Hold. The manual gives only the CC numbers.
- That incoming CC 12/13/92 moves the effect. The manual lists these messages as received but does not describe the result.
- Whether the KP3 answers the standard Identity Request used by *Test connection*. No reply is not treated as an error.

## Deliberately not implemented

- KP3-specific SysEx: the manual refers to Ext. Ctrl mode and data dumps, but no public format was found. The application
  can receive, log and send complete SysEx messages without interpreting them.
- MUTE: the KP3 can assign a CC to it, but its factory table lists no number. FX RELEASE, Pad Motion, sample loading and
  editing are not reachable through the documented messages.
- Reading the KP3's current state: MIDI offers no documented request, so values are shown as "not set yet" until they are
  sent or received.
- MIDI Start/Stop/Continue are accepted (option *Follow Start / Stop*) but not transmitted.

## Plug-in formats

- VST3 does not carry MIDI Clock, Start or Stop as MIDI messages. Use *DAW tempo* as tempo source.
- What a DAW forwards from a plug-in to a hardware port depends on the DAW. The plug-in can open the ports directly instead.
- Effect names keep KORG's spelling ("Infinit", "Metalic").
