#pragma once
#include "ConfigurationManager.h"
#include "../Automation/XYAutomationEngine.h"
#include "../Device/ConnectionMonitor.h"
#include "../Device/DeviceManager.h"
#include "../MIDI/MidiClockEngine.h"
#include "../MIDI/MidiInputEngine.h"
#include "../MIDI/MidiLearnEngine.h"
#include "../MIDI/MidiMessageScheduler.h"
#include "../Programs/ProgramManager.h"
#include "../Programs/SampleBankManager.h"
#include "../XYEngine/XYPadEngine.h"
#include <juce_events/juce_events.h>

namespace kp3
{
/** Where the engine's MIDI goes. The standalone application always uses direct ports. */
enum class Route : int { directPorts, hostMidi };

/** The complete engine, shared by the standalone application and every plug-in format.

    Threads
      engine thread   tick() every millisecond, holding `lock`
      message thread  everything else; holds `lock` only to touch engine state
      audio thread    hostProcess() only; never takes `lock` */
class ApplicationCore : private juce::HighResolutionTimer
{
public:
    struct Options
    {
        bool isPlugin = false;
        juce::File dataFolder = ConfigurationManager::defaultFolder();
        std::unique_ptr<IMidiBackend> backend;      // null: the real system ports
        juce::String programsJson;
    };

    explicit ApplicationCore (Options);
    ~ApplicationCore() override;

    void startEngine()                      { startTimer (1); }
    void tick (double nowMs);               // public so tests can drive time themselves

    /** Slow housekeeping: port scan and configuration autosave. Call about once per second. */
    void service();

    // ---- user actions (message thread) ----
    void selectProgram (int number, Origin = Origin::user);
    int  getProgram() const                 { return toMidi7 (params.get (ControlId::program)); }
    void recordAutomation();                // arm, or finish the running recording
    void panic();
    void testConnection();
    bool sendSysEx (const juce::MidiMessage&);
    void resendState();                     // transmits all known values again

    void setGlobalChannel (int);
    void setMapping (ControlId, const Mapping&);
    void resetMappings();
    void answerLearnConflict (bool accept);
    void setRoute (Route);
    Route getRoute() const                  { return route.load(); }
    bool isPlugin() const                   { return plugin; }

    // ---- presets ----
    juce::var controllerState() const;
    void      applyControllerState (const juce::var&, bool includePorts);
    juce::var performanceState() const;
    void      applyPerformanceState (const juce::var&);
    void      resetToFactory();

    /** Everything a DAW project has to remember. */
    juce::var sessionState() const;
    void      applySessionState (const juce::var&);

    // ---- plug-in host side (audio thread) ----
    void hostProcess (juce::MidiBuffer&, double bpm, bool playing) noexcept;

    double now() const                      { return juce::Time::getMillisecondCounterHiRes(); }

    /** Guards every module below except the parameter store, which is lock-free. */
    juce::CriticalSection lock;

    ParameterManager params;
    DiagnosticsEngine diagnostics;
    MidiMapper mapper;
    ParameterFeedbackEngine feedback { params };
    MidiInputEngine input;
    MidiOutputEngine output { diagnostics, feedback };
    MidiMessageScheduler scheduler { params, mapper, output };
    MidiClockEngine clock;
    MidiLearnEngine learn { mapper };
    XYPadEngine pad { params };
    XYAutomationEngine automation;
    SampleBankManager samples { params, mapper, output };
    ConnectionMonitor monitor;
    ProgramManager programs;
    PresetManager presets;

    bool sendClock = false;                 // forward our tempo to the KP3
    float uiScale = 1.0f;                   // message thread only

    // Declared last: its callbacks use everything above, so it must be destroyed first.
    std::unique_ptr<DeviceManager> devices;

private:
    void hiResTimerCallback() override      { tick (now()); }
    void handleIncoming (const juce::MidiMessage&, double timeMs, double nowMs);
    void endAutomationTouch();
    void updateMonitor();

    struct HostSink;
    std::shared_ptr<HostSink> hostSink;
    const bool plugin;
    std::atomic<Route> route { Route::directPorts };
    std::shared_ptr<IMidiSink> deviceSink;
    ConfigurationManager configuration;
    double lastTickMs = -1;
    bool automationTouching = false;
    bool autoSelectPending = false;
};
}
