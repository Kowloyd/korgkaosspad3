#include "ApplicationCore.h"

namespace kp3
{
/** Hands engine output to the audio thread of the plug-in host. */
struct ApplicationCore::HostSink final : IMidiSink
{
    void send (const juce::MidiMessage& m) override { fifo.push (m.getRawData(), m.getRawDataSize(), 0); }
    PacketFifo fifo;
};

ApplicationCore::ApplicationCore (Options o)
    : presets (o.dataFolder.getChildFile ("Presets")),
      hostSink (std::make_shared<HostSink>()),
      plugin (o.isPlugin),
      configuration (o.dataFolder.getChildFile (o.isPlugin ? "plugin-settings.json" : "settings.json"))
{
    if (const auto error = programs.loadFromJson (o.programsJson); error.isNotEmpty())
        diagnostics.event ("Effect list not loaded: " + error, now());

    if (o.backend == nullptr)
        o.backend = std::make_unique<JuceMidiBackend>();

    devices = std::make_unique<DeviceManager> (std::move (o.backend),
                                               [this] (const juce::MidiMessage& m, double t) { input.pushFromDevice (m, t); });
    devices->onEvent = [this] (const juce::String& s) { diagnostics.event (s, now()); };
    devices->onConnectionChanged = [this] { updateMonitor(); };
    devices->onOutputChanged = [this] (std::shared_ptr<IMidiSink> sink)
    {
        std::shared_ptr<IMidiSink> old;                 // destroyed outside the lock
        const juce::ScopedLock sl (lock);
        old = std::move (deviceSink);
        deviceSink = std::move (sink);
        if (route == Route::directPorts)
        {
            output.setSink (deviceSink, now());
            scheduler.invalidate();
        }
    };

    if (plugin)
        setRoute (Route::hostMidi);

    params.setSilently (ControlId::padX, 0.5f);
    params.setSilently (ControlId::padY, 0.5f);

    const auto saved = configuration.load();
    programs.userDataFromVar (saved.getProperty ("programs", {}));
    uiScale = (float) json::number (saved, "uiScale", 1, 0.5, 2.5);

    if (! plugin)
    {
        devices->refresh();
        applyControllerState (saved.getProperty ("controller", {}), true);
        autoSelectPending = devices->getWantedInput().name.isEmpty() && devices->getWantedOutput().name.isEmpty();
    }
}

ApplicationCore::~ApplicationCore()
{
    stopTimer();
    service();
    panic();
    devices->closeAll();
    const juce::ScopedLock sl (lock);
    output.setSink (nullptr, now());
}

//==============================================================================
void ApplicationCore::tick (double nowMs)
{
    const juce::ScopedLock sl (lock);
    const auto elapsed = lastTickMs < 0 ? 0.0 : juce::jlimit (0.0, 250.0, nowMs - lastTickMs);
    lastTickMs = nowMs;

    input.drain ([&] (const juce::MidiMessage& m, double t) { handleIncoming (m, t, nowMs); });

    if (learn.advance (nowMs))
        scheduler.invalidate();
    samples.advance (nowMs);

    const auto beat = clock.advance (nowMs);
    if (sendClock && clock.getSource() != ClockSource::external)
        for (int i = 0; i < juce::jmin (beat.clocksToSend, 12); ++i)
            output.send (juce::MidiMessage::midiClock(), nowMs);

    // ---- automation; a finger on the screen always wins ----
    const auto result = automation.advance (elapsed, beat.beatDelta);
    const bool userOnPad = params.isGrabbed (ControlId::padX);

    if (userOnPad)
    {
        automationTouching = false;
    }
    else
    {
        if (result.sample)
        {
            pad.setValue ({ result.sample->x, result.sample->y }, Origin::automation);
            const bool touch = result.sample->touch && ! result.finished;
            if (automation.settings.sendTouch && touch != automationTouching)
            {
                automationTouching = touch;
                params.set (ControlId::padTouch, touch ? 1.0f : 0.0f, Origin::automation);
            }
        }
        if (automation.getState() != XYAutomationEngine::State::playing)
            endAutomationTouch();
    }

    pad.advance (elapsed, pad.settings);
    automation.capture (params.get (ControlId::padX), params.get (ControlId::padY),
                        params.isOn (ControlId::padTouch), nowMs);

    if (output.hasDestination())
        scheduler.flush (nowMs);

    monitor.advance (nowMs);
}

void ApplicationCore::endAutomationTouch()
{
    if (automationTouching)
    {
        automationTouching = false;
        params.set (ControlId::padTouch, 0.0f, Origin::automation);
    }
}

void ApplicationCore::handleIncoming (const juce::MidiMessage& m, double timeMs, double nowMs)
{
    if (! MidiProtocolParser::isValid (m))
    {
        ++diagnostics.rejected;
        return;
    }

    const auto p = MidiProtocolParser::parse (m);
    const bool realtime = p.kind == MessageKind::clock || p.kind == MessageKind::activeSense;

    // Own messages that came back through a thru, merger or DAW track.
    if (! realtime && feedback.isEcho (m, nowMs))
        return;

    diagnostics.message (DiagnosticsEngine::Direction::in, m, nowMs);
    monitor.onReceived (m);

    if (! input.filter.passes (p.kind))
    {
        ++diagnostics.filtered;
        return;
    }

    switch (p.kind)
    {
        case MessageKind::clock:
            clock.onClock (timeMs);
            return;

        case MessageKind::start:
        case MessageKind::continue_:
            if (automation.settings.followTransport)
            {
                if (p.kind == MessageKind::start) automation.stop();
                automation.play();
            }
            return;

        case MessageKind::stop:
            if (automation.settings.followTransport && automation.getState() == XYAutomationEngine::State::playing)
                automation.pause();
            return;

        case MessageKind::activeSense:
        case MessageKind::sysex:
        case MessageKind::other:
            return;

        case MessageKind::noteOn:
        case MessageKind::noteOff:
        case MessageKind::controlChange:
        case MessageKind::programChange:
            break;
    }

    if (learn.handle (p, nowMs))
        return;

    const auto hits = mapper.fromMidi (p);
    if (hits.empty())
        ++diagnostics.unmapped;

    for (const auto& h : hits)
    {
        if (! feedback.apply (h.id, h.value))
            continue;
        if (h.id == ControlId::padX || h.id == ControlId::padY)
            pad.cancelMovement();
        scheduler.noteReceived (h.id);
    }
}

void ApplicationCore::hostProcess (juce::MidiBuffer& midi, double bpm, bool playing) noexcept
{
    clock.setHostTransport (bpm, playing);

    if (route.load() == Route::hostMidi)
    {
        const auto t = now();
        for (const auto meta : midi)
            if (meta.numBytes <= PacketFifo::maxBytes)
                input.pushFromHostRaw (meta.data, meta.numBytes, t);
    }

    midi.clear();
    hostSink->fifo.drain ([&] (const juce::uint8* d, int n, double) { midi.addEvent (d, n, 0); });
}

//==============================================================================
void ApplicationCore::service()
{
    if (route == Route::directPorts || ! plugin)
    {
        devices->refresh();
        if (autoSelectPending && devices->autoSelect())
            autoSelectPending = false;
        if (devices->getWantedInput().name.isNotEmpty() || devices->getWantedOutput().name.isNotEmpty())
            autoSelectPending = false;
    }

    json::Object state;
    state.set ("programs", programs.userDataToVar()).set ("uiScale", uiScale);
    if (! plugin)
        state.set ("controller", controllerState());
    if (const auto r = configuration.saveIfChanged (state); r.failed())
        diagnostics.event (r.getErrorMessage(), now());
}

void ApplicationCore::updateMonitor()
{
    using S = DeviceManager::PortState;
    const auto i = devices->getInputState(), o = devices->getOutputState();
    const juce::ScopedLock sl (lock);
    if (route == Route::hostMidi)
        monitor.setPorts (true, true, false);
    else
        monitor.setPorts (i == S::open, o == S::open, i == S::missing || i == S::failed || o == S::missing || o == S::failed);
}

void ApplicationCore::setRoute (Route r)
{
    {
        const juce::ScopedLock sl (lock);
        route = r;
        output.setSink (r == Route::hostMidi ? std::static_pointer_cast<IMidiSink> (hostSink) : deviceSink, now());
        scheduler.invalidate();
    }

    if (plugin && r == Route::hostMidi)
        devices->closeAll();                       // free the ports for the DAW
    else
        devices->refresh();
    updateMonitor();
}

void ApplicationCore::selectProgram (int n, Origin origin)
{
    n = juce::jlimit (0, 127, n);
    programs.noteSelected (n);
    params.set (ControlId::program, fromMidi7 (n), origin, true);
}

void ApplicationCore::recordAutomation()
{
    const juce::ScopedLock sl (lock);
    using S = XYAutomationEngine::State;
    const auto s = automation.getState();
    if (s == S::recording || s == S::armed)
    {
        const bool ok = automation.finishRecording (now(), clock.getBpm());
        diagnostics.event (ok ? "Automation recorded" : "Recording was empty", now());
    }
    else
    {
        automation.arm();
    }
}

void ApplicationCore::panic()
{
    const juce::ScopedLock sl (lock);
    const auto t = now();
    automation.stop();
    automationTouching = false;
    samples.releaseAll (t);
    output.releaseActiveNotes (t);
    if (params.isOn (ControlId::padTouch))
    {
        params.set (ControlId::padTouch, 0.0f, Origin::user, true);
        if (output.hasDestination()) scheduler.flush (t);
    }
}

void ApplicationCore::testConnection()
{
    const juce::ScopedLock sl (lock);
    monitor.beginTest (now());
    output.send (MidiProtocolParser::identityRequest(), now());
}

bool ApplicationCore::sendSysEx (const juce::MidiMessage& m)
{
    const juce::ScopedLock sl (lock);
    return m.isSysEx() && output.send (m, now());
}

void ApplicationCore::resendState()
{
    const juce::ScopedLock sl (lock);
    scheduler.invalidate();
    for (auto id : { ControlId::program, ControlId::padX, ControlId::padY, ControlId::level, ControlId::fxDepth, ControlId::hold })
        if (params.isKnown (id))
            params.markDirty (id, true);
}

void ApplicationCore::setGlobalChannel (int ch)
{
    const juce::ScopedLock sl (lock);
    samples.releaseAll (now());
    mapper.setGlobalChannel (ch);
    scheduler.invalidate();
}

void ApplicationCore::setMapping (ControlId id, const Mapping& m)
{
    const juce::ScopedLock sl (lock);
    mapper.set (id, m);
    scheduler.invalidate();
}

void ApplicationCore::answerLearnConflict (bool accept)
{
    const juce::ScopedLock sl (lock);
    if (learn.confirm (accept))
        scheduler.invalidate();
}

void ApplicationCore::resetMappings()
{
    const juce::ScopedLock sl (lock);
    samples.releaseAll (now());
    mapper.resetToFactory();
    scheduler.invalidate();
}

//==============================================================================
juce::var ApplicationCore::controllerState() const
{
    const auto port = [] (const PortInfo& p) { return json::Object().set ("id", p.id).set ("name", p.name); };

    // Long automation libraries are copied quickly and serialised without blocking the engine.
    std::optional<XYAutomationEngine> library;
    {
        const juce::ScopedLock sl (lock);
        library = automation;
    }
    const auto libraryState = library->libraryToVar();

    const juce::ScopedLock sl (lock);
    juce::Array<juce::var> memory;
    for (const auto& m : pad.memory)
        memory.add (m ? juce::var (juce::Array<juce::var> { m->x, m->y }) : juce::var());

    return json::Object()
        .set ("input", port (devices->getWantedInput())).set ("output", port (devices->getWantedOutput()))
        .set ("mapping", mapper.toVar())
        .set ("xy", pad.settings.toVar()).set ("xyMemory", memory)
        .set ("transmission", json::Object().set ("intervalMs", scheduler.settings.intervalMs)
                                            .set ("threshold", scheduler.settings.threshold)
                                            .set ("programSettleMs", scheduler.settings.programSettleMs))
        .set ("filterIn", input.filter.toVar()).set ("filterOut", output.filter.toVar())
        .set ("clock", json::Object().set ("source", (int) clock.getSource()).set ("bpm", clock.getInternalBpm()).set ("send", sendClock))
        .set ("sampleBanks", samples.toVar())
        .set ("automation", libraryState);
}

void ApplicationCore::applyControllerState (const juce::var& v, bool includePorts)
{
    XYAutomationEngine library;
    library.libraryFromVar (v.getProperty ("automation", {}));

    {
        const juce::ScopedLock sl (lock);
        const auto t = now();
        samples.releaseAll (t);
        learn.cancel();
        automation.stop();
        endAutomationTouch();

        mapper.fromVar (v.getProperty ("mapping", {}));
        pad.settings.fromVar (v.getProperty ("xy", {}));

        const auto memory = v.getProperty ("xyMemory", {});
        for (int i = 0; i < XYPadEngine::numMemorySlots; ++i)
        {
            const auto slot = memory.isArray() && i < memory.size() ? memory[i] : juce::var();
            pad.memory[(size_t) i].reset();
            if (slot.isArray() && slot.size() == 2)
                pad.memory[(size_t) i] = { sanitise ((float) (double) slot[0]), sanitise ((float) (double) slot[1]) };
        }

        const auto tx = v.getProperty ("transmission", {});
        scheduler.settings.intervalMs      = json::integer (tx, "intervalMs", 10, 2, 200);
        scheduler.settings.threshold       = json::integer (tx, "threshold", 1, 1, 16);
        scheduler.settings.programSettleMs = json::integer (tx, "programSettleMs", 50, 0, 1000);
        scheduler.invalidate();

        input.filter.fromVar (v.getProperty ("filterIn", {}));
        output.filter.fromVar (v.getProperty ("filterOut", {}));

        const auto c = v.getProperty ("clock", {});
        clock.setSource ((ClockSource) json::integer (c, "source", plugin ? 2 : 0, 0, plugin ? 2 : 1));
        clock.setInternalBpm (json::number (c, "bpm", 120, 20, 300));
        sendClock = json::boolean (c, "send", false);

        samples.fromVar (v.getProperty ("sampleBanks", {}));
        std::swap (automation, library);
    }

    if (includePorts)
    {
        const auto port = [&v] (const char* key)
        {
            const auto p = v.getProperty (key, {});
            return PortInfo { json::string (p, "id"), json::string (p, "name") };
        };
        const auto in = port ("input"), out = port ("output");
        if (in.name.isNotEmpty() && in.name != devices->getWantedInput().name)     devices->selectInput (in);
        if (out.name.isNotEmpty() && out.name != devices->getWantedOutput().name)  devices->selectOutput (out);
    }
}

juce::var ApplicationCore::performanceState() const
{
    const juce::ScopedLock sl (lock);
    json::Object o;
    // Values that were never sent or received are unknown and therefore not stored.
    if (params.isKnown (ControlId::program)) o.set ("program", getProgram());
    for (auto id : { ControlId::padX, ControlId::padY, ControlId::fxDepth, ControlId::level })
        if (params.isKnown (id)) o.set (info (id).key, params.get (id));
    if (params.isKnown (ControlId::hold)) o.set ("hold", params.isOn (ControlId::hold));
    o.set ("sampleBanks", samples.toVar());
    if (automation.getSelected() >= 0)
        o.set ("automation", automation.patterns[(size_t) automation.getSelected()].name);
    return o;
}

void ApplicationCore::applyPerformanceState (const juce::var& v)
{
    if (v.hasProperty ("program"))
        selectProgram (json::integer (v, "program", 0, 0, 127), Origin::preset);

    const juce::ScopedLock sl (lock);
    samples.releaseAll (now());
    automation.stop();
    endAutomationTouch();

    for (auto id : { ControlId::fxDepth, ControlId::level })
        if (v.hasProperty (info (id).key))
            params.set (id, (float) json::number (v, info (id).key, 0, 0, 1), Origin::preset, true);

    if (v.hasProperty ("padX") && v.hasProperty ("padY"))
    {
        pad.setValue ({ (float) json::number (v, "padX", 0.5, 0, 1), (float) json::number (v, "padY", 0.5, 0, 1) }, Origin::preset);
        params.markDirty (ControlId::padX, true);
        params.markDirty (ControlId::padY, true);
    }
    if (v.hasProperty ("hold"))
        params.set (ControlId::hold, json::boolean (v, "hold", false) ? 1.0f : 0.0f, Origin::preset, true);

    samples.fromVar (v.getProperty ("sampleBanks", {}));

    const auto name = json::string (v, "automation");
    for (int i = 0; i < (int) automation.patterns.size(); ++i)
        if (name.isNotEmpty() && automation.patterns[(size_t) i].name == name)
        {
            automation.select (i);
            break;
        }
}

void ApplicationCore::resetToFactory()
{
    juce::var library;
    {
        const juce::ScopedLock sl (lock);
        library = automation.libraryToVar();        // recorded work is not configuration; keep it
    }
    applyControllerState (json::Object().set ("automation", library), false);
}

juce::var ApplicationCore::sessionState() const
{
    return json::Object().set ("version", 1).set ("route", (int) route.load())
                         .set ("controller", controllerState()).set ("performance", performanceState());
}

void ApplicationCore::applySessionState (const juce::var& v)
{
    if (! v.isObject())
        return;
    if (plugin)
        setRoute ((Route) json::integer (v, "route", (int) Route::hostMidi, 0, 1));
    applyControllerState (v.getProperty ("controller", {}), route == Route::directPorts);
    applyPerformanceState (v.getProperty ("performance", {}));
}
}
