# Architecture

`ApplicationCore` owns every module and is the only thing the standalone application and the plug-ins share with the GUI.

```
KP3 / DAW -> MidiInputEngine -> parser -> echo check -> filter -> learn -> mapper -> feedback -> ParameterManager -> GUI
GUI / automation / presets / DAW parameters -> ParameterManager -> scheduler -> mapper -> MidiOutputEngine -> KP3 / DAW
```

| Module in the specification | Implementation |
|---|---|
| ApplicationCore, ConfigurationManager | `Source/Core` |
| DeviceManager, ConnectionMonitor | `Source/Device`; ports are reached through the injected `IMidiBackend` |
| MIDIInputEngine, MIDIOutputEngine, MIDIProtocolParser, MIDIMessageScheduler, MIDIClockEngine, MIDIMapper, MIDILearnEngine, DiagnosticsEngine | `Source/MIDI` |
| ParameterManager, ParameterFeedbackEngine | `Source/Parameters` |
| XYPadEngine | `Source/XYEngine` |
| XYAutomationEngine | `Source/Automation` |
| ProgramManager, SampleBankManager | `Source/Programs` |
| PresetManager | `Source/Presets` |
| GUIEngine | `Source/GUI` (`MainComponent` and one class per page) |

## Threads

| Thread | Work | Rule |
|---|---|---|
| Engine, 1 ms timer | `ApplicationCore::tick()`: all MIDI logic and all output | holds `core.lock` |
| Message | GUI, ports, files | takes `core.lock` briefly; never sends MIDI for normal control changes |
| Hardware MIDI callback | puts messages in the input queue | short queue lock |
| Host audio | `hostProcess()` | lock-free FIFOs; never takes `core.lock` |

Control values are atomics. A knob or pad movement is stored and marked dirty; the engine sends the newest value at the
next permitted moment. A slow port can therefore neither block the GUI nor build up a backlog.

## No feedback loops

1. Values with `Origin::hardware` are never marked for sending.
2. A received message identical to one sent in the last 150 ms is treated as our own echo and ignored.
3. The value last sent or received is remembered per control; equal values are not sent again.
4. While a control is held on screen, incoming values for it are ignored.

## Notes

`SampleBankManager` fixes the Note Off at the moment of the Note On, so remapping while a button is held is safe.
`MidiOutputEngine` tracks sounding notes and releases them on panic, port change and shutdown.

## Extending

Add a control: extend `ControlId`, `controlTable`, and the factory table in `MidiMapper.cpp`; the matrix, presets and learn
follow automatically. Verified KP3 SysEx would be added in `MidiProtocolParser`.
