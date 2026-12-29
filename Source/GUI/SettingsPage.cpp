#include "SettingsPage.h"

namespace kp3::gui
{
static const std::array<const char*, 5> filterNames { "Control Change", "Notes", "Program Change", "Clock / transport", "SysEx" };
static std::array<bool*, 5> fields (MidiFilter& f) { return { &f.controlChange, &f.note, &f.programChange, &f.clock, &f.sysex }; }

void SettingsPage::Names::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    if (! juce::isPositiveAndBelow (row, items.size())) return;
    if (selected)
    {
        g.setColour (colours::accent.withAlpha (0.22f));
        g.fillRoundedRectangle (juce::Rectangle<int> (w, h).toFloat().reduced (2.0f, 1.0f), 4.0f);
    }
    g.setColour (colours::text);
    g.setFont (themeFont (15.0f, selected));
    g.drawText (items[row], 12, 0, w - 24, h, juce::Justification::centredLeft);
}

SettingsPage::SettingsPage (ApplicationCore& c, std::function<void()> replaced, std::function<void()> scaled)
    : Page (c), settingsReplaced (std::move (replaced)), scaleChanged (std::move (scaled))
{
    const std::array<const char*, 4> tabNames { "Connection and clock", "Pad, banks and filters", "Presets", "Diagnostics" };
    for (int i = 0; i < 4; ++i)
    {
        tabs[(size_t) i].setButtonText (tabNames[(size_t) i]);
        tabs[(size_t) i].onClick = [this, i] { show ((Tab) i); };
        addAndMakeVisible (tabs[(size_t) i]);
    }

    //---------------------------------------------------------------- connection
    using T = Tab;
    route.addItem ("Direct MIDI ports", 1);
    route.addItem ("Through the DAW track", 2);
    route.onChange = [this] { if (! updating) { core.setRoute (route.getSelectedId() == 2 ? Route::hostMidi : Route::directPorts); reload(); } };
    inputPort.onChange  = [this] { if (! updating) core.devices->selectInput  (inputPort.getSelectedId()  >= 2 ? inList[(size_t) inputPort.getSelectedId() - 2]   : PortInfo()); };
    outputPort.onChange = [this] { if (! updating) core.devices->selectOutput (outputPort.getSelectedId() >= 2 ? outList[(size_t) outputPort.getSelectedId() - 2] : PortInfo()); };
    rescan.onClick   = [this] { core.devices->refresh(); refreshPorts(); };
    autoFind.setTooltip ("Selects the KP3 when exactly one matching input and output are found");
    autoFind.onClick = [this]
    {
        core.devices->refresh();
        const bool ok = core.devices->autoSelect();
        refreshPorts();
        if (! ok) setTextIfChanged (testResult, "No single KP3 port was found by name. Choose the ports by hand; with a DIN interface they carry the interface's name.");
    };
    test.onClick   = [this] { core.testConnection(); };
    resend.setTooltip ("Sends all known values again, for example after the KP3 was switched on");
    resend.onClick = [this] { core.resendState(); };

    clockSource.addItem ("Internal", 1);
    clockSource.addItem ("External MIDI Clock", 2);
    if (core.isPlugin()) clockSource.addItem ("DAW tempo", 3);

    const auto slider = [this] (juce::Slider& s, double lo, double hi, double step, Tab t)
    {
        s.setSliderStyle (juce::Slider::LinearHorizontal);
        s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 60, 26);
        s.setRange (lo, hi, step);
        s.onValueChange = [this] { readControls(); };
        own (s, t);
    };
    slider (bpm, 20, 300, 0.1, T::connection);
    clockSource.onChange = [this] { readControls(); };
    sendClock.onClick = [this] { readControls(); };
    sendClock.setTooltip ("Set the clock on the KP3 to Ext or Auto (MIDI FILTER) to follow it");

    for (auto* x : std::initializer_list<juce::Component*> { &route, &routeLabel, &inputPort, &outputPort, &inLabel, &outLabel, &rescan, &autoFind, &test, &resend,
                                                             &clockSource, &clockLabel, &bpmLabel, &sendClock, &statusText, &lastIn, &lastOut, &testResult, &routeNote })
        own (*x, T::connection);
    testResult.setMinimumHorizontalScale (1.0f);
    testResult.setJustificationType (juce::Justification::topLeft);
    routeNote.setMinimumHorizontalScale (1.0f);
    routeNote.setJustificationType (juce::Justification::topLeft);

    //---------------------------------------------------------------- pad, banks, filters
    slider (interval, 2, 200, 1, T::pad);
    slider (threshold, 1, 16, 1, T::pad);
    slider (settle, 0, 1000, 5, T::pad);
    slider (smoothing, 0, 500, 1, T::pad);
    slider (sensitivity, 0.1, 2.0, 0.01, T::pad);
    sensitivity.setDoubleClickReturnValue (true, 1.0);
    for (auto* s : { &rangeX, &rangeY })
    {
        s->setSliderStyle (juce::Slider::TwoValueHorizontal);
        s->setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        s->setRange (0, 100, 1);
        s->setMinAndMaxValues (0, 100, juce::dontSendNotification);
        s->setColour (juce::Slider::trackColourId, colours::accent);
        s->setColour (juce::Slider::backgroundColourId, colours::background);
        s->setColour (juce::Slider::thumbColourId, colours::text);
        s->onValueChange = [this] { readControls(); };
        own (*s, T::pad);
    }
    for (auto* t : { &invertX, &invertY, &holdPosition }) { t->onClick = [this] { readControls(); }; own (*t, T::pad); }
    for (auto* t : { &intervalLabel, &thresholdLabel, &settleLabel, &smoothingLabel, &sensitivityLabel, &rangeXLabel, &rangeYLabel,
                     &filterInLabel, &filterOutLabel, &velocityLabel, &gateLabel, &modeLabel })
        own (*t, T::pad);

    for (int i = 0; i < numSampleBanks; ++i)
    {
        const auto n = (size_t) i;
        bankLabels[n].setText (info (sampleControl (i)).name, juce::dontSendNotification);
        own (bankLabels[n], T::pad);
        bankMode[n].addItemList ({ "Momentary", "Toggle", "One-shot" }, 1);
        bankMode[n].onChange = [this] { readControls(); };
        own (bankMode[n], T::pad);
        slider (bankVelocity[n], 1, 127, 1, T::pad);
        slider (bankGate[n], 10, 5000, 10, T::pad);
        bankVelocity[n].setTextBoxStyle (juce::Slider::TextBoxRight, false, 42, 24);
        bankGate[n].setTextBoxStyle (juce::Slider::TextBoxRight, false, 50, 24);
        bankGate[n].setSkewFactorFromMidPoint (400);
    }
    for (size_t i = 0; i < 5; ++i)
        for (auto* f : { &filterIn[i], &filterOut[i] })
        {
            f->setButtonText (filterNames[i]);
            f->onClick = [this] { readControls(); };
            own (*f, T::pad);
        }

    //---------------------------------------------------------------- presets
    controllerKind.onClick  = [this] { kind = PresetManager::Kind::controller; refreshPresets(); };
    performanceKind.onClick = [this] { kind = PresetManager::Kind::performance; refreshPresets(); };
    const std::array<const char*, 8> actions { "Load", "Save as...", "Overwrite", "Rename", "Duplicate", "Delete", "Import", "Export" };
    for (int i = 0; i < 8; ++i)
    {
        presetButtons[(size_t) i].setButtonText (actions[(size_t) i]);
        presetButtons[(size_t) i].onClick = [this, i] { presetAction (i); };
        own (presetButtons[(size_t) i], T::presets);
    }
    presetNames.onDoubleClick = [this] { presetAction (0); };
    presetList.setRowHeight (34);
    presetList.setTitle ("Presets");
    presetHelp.setMinimumHorizontalScale (1.0f);
    presetHelp.setJustificationType (juce::Justification::topLeft);
    presetEmpty.setJustificationType (juce::Justification::centred);
    factory.onClick = [this]
    {
        juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::QuestionIcon)
                                        .withTitle ("Reset the configuration?")
                                        .withMessage ("Assignments, channel, pad, filter, clock and sample bank settings return to their defaults. Presets, automation patterns and selected ports are kept.")
                                        .withButton ("Reset").withButton ("Cancel").withAssociatedComponent (this),
                                      [safe = juce::Component::SafePointer (this)] (int r)
                                      { if (r == 1 && safe != nullptr) { safe->core.resetToFactory(); safe->settingsReplaced(); } });
    };
    for (int p : { 75, 90, 100, 110, 125, 150, 175, 200 }) scale.addItem (juce::String (p) + " %", p);
    scale.onChange = [this] { if (! updating) { core.uiScale = (float) scale.getSelectedId() / 100.0f; scaleChanged(); } };
    for (auto* x : std::initializer_list<juce::Component*> { &controllerKind, &performanceKind, &presetList, &factory, &presetHelp, &presetStatus, &presetEmpty, &scaleLabel, &scale })
        own (*x, T::presets);

    //---------------------------------------------------------------- diagnostics
    logList.setRowHeight (22);
    logList.setTitle ("MIDI log");
    clearLog.onClick = [this] { core.diagnostics.clear(); };
    copyLog.onClick  = [this] { juce::SystemClipboard::copyTextToClipboard (core.diagnostics.toText()); };
    sysex.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 14.0f, juce::Font::plain)));
    sysex.setIndents (8, 6);
    sysex.setTextToShowWhenEmpty ("F0 ... F7", colours::dim);
    sendSysex.onClick = [this]
    {
        const auto m = MidiProtocolParser::sysExFromHex (sysex.getText());
        sysexStatus.setText (! m ? "Enter one complete message: F0, data bytes 00-7F, F7."
                             : core.sendSysEx (*m) ? "Sent." : "Not sent: no output is open or SysEx is filtered.", juce::dontSendNotification);
    };
    for (auto* x : std::initializer_list<juce::Component*> { &logList, &counters, &clearLog, &copyLog, &sysex, &sendSysex, &sysexLabel, &sysexStatus })
        own (*x, T::diagnostics);

    reload();
    refreshPresets();
    show (Tab::connection);
}

void SettingsPage::show (Tab t)
{
    tab = t;
    for (int i = 0; i < 4; ++i) tabs[(size_t) i].setToggleState (i == (int) t, juce::dontSendNotification);
    for (auto& [c, owner] : members) c->setVisible (owner == t);
    if (t == Tab::presets) refreshPresets();
    if (t == Tab::connection) reload();
    repaint();
}

//==============================================================================
void SettingsPage::refreshPorts()
{
    const juce::ScopedValueSetter<bool> guard (updating, true);
    const auto fill = [] (juce::ComboBox& box, std::vector<PortInfo>& cache, const std::vector<PortInfo>& ports, const PortInfo& wanted, bool missing)
    {
        cache = ports;
        box.clear (juce::dontSendNotification);
        box.addItem ("None", 1);
        int selected = 1;
        for (size_t i = 0; i < cache.size(); ++i)
        {
            box.addItem (cache[i].name + (DeviceManager::looksLikeKp3 (cache[i].name) ? "   (KP3)" : ""), (int) i + 2);
            if (cache[i].id == wanted.id) selected = (int) i + 2;
        }
        if (missing && wanted.name.isNotEmpty()) box.setText (wanted.name + "   (missing)", juce::dontSendNotification);
        else box.setSelectedId (selected, juce::dontSendNotification);
    };
    using P = DeviceManager::PortState;
    const auto& d = *core.devices;
    fill (inputPort, inList, d.getInputs(), d.getWantedInput(), d.getInputState() == P::missing);
    fill (outputPort, outList, d.getOutputs(), d.getWantedOutput(), d.getOutputState() == P::missing);
}

void SettingsPage::reload()
{
    refreshPorts();
    const juce::ScopedValueSetter<bool> guard (updating, true);
    const auto quiet = juce::dontSendNotification;
    const juce::ScopedLock sl (core.lock);

    route.setSelectedId (usesDirectPorts() ? 1 : 2, quiet);
    route.setEnabled (core.isPlugin());
    for (auto* c : std::initializer_list<juce::Component*> { &inputPort, &outputPort, &rescan, &autoFind }) c->setEnabled (usesDirectPorts());
    routeNote.setText (! core.isPlugin() ? juce::String()
                       : usesDirectPorts() ? "The plug-in opens the ports itself. On Windows a port can be used by only one program, so switch it off in the DAW first."
                                           : "Route this track's MIDI output to the KP3 in your DAW, and its MIDI input from the KP3. The user guide lists the steps.", quiet);

    clockSource.setSelectedId ((int) core.clock.getSource() + 1, quiet);
    bpm.setValue (core.clock.getInternalBpm(), quiet);
    sendClock.setToggleState (core.sendClock, quiet);

    const auto& tx = core.scheduler.settings;
    interval.setValue (tx.intervalMs, quiet);
    threshold.setValue (tx.threshold, quiet);
    settle.setValue (tx.programSettleMs, quiet);

    const auto& xy = core.pad.settings;
    smoothing.setValue (xy.smoothingMs, quiet);
    sensitivity.setValue (xy.sensitivity, quiet);
    rangeX.setMinAndMaxValues (xy.minX * 100.0, xy.maxX * 100.0, quiet);
    rangeY.setMinAndMaxValues (xy.minY * 100.0, xy.maxY * 100.0, quiet);
    invertX.setToggleState (xy.invertX, quiet);
    invertY.setToggleState (xy.invertY, quiet);
    holdPosition.setToggleState (xy.holdPosition, quiet);

    for (size_t i = 0; i < (size_t) numSampleBanks; ++i)
    {
        const auto& b = core.samples.settings[i];
        bankMode[i].setSelectedId ((int) b.mode + 1, quiet);
        bankVelocity[i].setValue (b.velocity, quiet);
        bankGate[i].setValue (b.gateMs, quiet);
        bankGate[i].setEnabled (b.mode == TriggerMode::oneShot);
    }
    const auto in = fields (core.input.filter), out = fields (core.output.filter);
    for (size_t i = 0; i < 5; ++i)
    {
        filterIn[i].setToggleState (*in[i], quiet);
        filterOut[i].setToggleState (*out[i], quiet);
    }
    scale.setSelectedId (juce::roundToInt (core.uiScale * 100.0f), quiet);
}

void SettingsPage::readControls()
{
    if (updating) return;
    const juce::ScopedLock sl (core.lock);

    core.clock.setSource ((ClockSource) (clockSource.getSelectedId() - 1));
    core.clock.setInternalBpm (bpm.getValue());
    core.sendClock = sendClock.getToggleState();

    auto& tx = core.scheduler.settings;
    tx.intervalMs = (int) interval.getValue();
    tx.threshold = (int) threshold.getValue();
    tx.programSettleMs = (int) settle.getValue();

    auto& xy = core.pad.settings;
    xy.smoothingMs = (float) smoothing.getValue();
    xy.sensitivity = (float) sensitivity.getValue();
    xy.minX = juce::jmin (0.45f, (float) rangeX.getMinValue() / 100.0f);
    xy.maxX = juce::jmax (0.55f, (float) rangeX.getMaxValue() / 100.0f);
    xy.minY = juce::jmin (0.45f, (float) rangeY.getMinValue() / 100.0f);
    xy.maxY = juce::jmax (0.55f, (float) rangeY.getMaxValue() / 100.0f);
    xy.invertX = invertX.getToggleState();
    xy.invertY = invertY.getToggleState();
    xy.holdPosition = holdPosition.getToggleState();

    for (size_t i = 0; i < (size_t) numSampleBanks; ++i)
    {
        core.samples.settings[i] = { (int) bankVelocity[i].getValue(), (TriggerMode) (bankMode[i].getSelectedId() - 1), (int) bankGate[i].getValue() };
        bankGate[i].setEnabled (core.samples.settings[i].mode == TriggerMode::oneShot);
    }
    const auto in = fields (core.input.filter), out = fields (core.output.filter);
    for (size_t i = 0; i < 5; ++i)
    {
        *in[i] = filterIn[i].getToggleState();
        *out[i] = filterOut[i].getToggleState();
    }
}

void SettingsPage::update()
{
    if (tab == Tab::connection)
    {
        if (core.devices->getInputs() != inList || core.devices->getOutputs() != outList) refreshPorts();

        const juce::ScopedLock sl (core.lock);
        using S = ConnectionMonitor::Status;
        const auto s = core.monitor.getStatus();
        setTextIfChanged (statusText, ConnectionMonitor::describe (s));
        statusText.setColour (juce::Label::textColourId, s == S::verified ? colours::good : s == S::lost ? colours::danger
                                                       : s == S::disconnected ? colours::dim : colours::warning);
        if (core.monitor.getTest() != ConnectionMonitor::Test::none) setTextIfChanged (testResult, core.monitor.describeTest());
        const auto last = [] (const juce::String& t) { return t.isEmpty() ? juce::String ("nothing yet") : t; };
        setTextIfChanged (lastIn,  "Last received:   " + last (core.diagnostics.getLastIn()));
        setTextIfChanged (lastOut, "Last sent:   " + last (core.diagnostics.getLastOut()));
    }
    else if (tab == Tab::diagnostics)
    {
        const auto& d = core.diagnostics;
        setTextIfChanged (counters, "Received " + juce::String (d.inCount.load()) + "    Sent " + juce::String (d.outCount.load())
                                      + "    Own echoes ignored " + juce::String (core.feedback.getNumEchoes()) + "    Not mapped " + juce::String (d.unmapped.load())
                                      + "    Filtered " + juce::String (d.filtered.load()) + "    Invalid " + juce::String (d.rejected.load())
                                      + "    Dropped " + juce::String (core.input.getNumDropped()));
        if (const auto serial = d.latestSerial(); serial != logSerial)
        {
            logSerial = serial;
            log = d.entries();
            std::reverse (log.begin(), log.end());
            logList.updateContent();
            logList.repaint();
        }
    }
}

void SettingsPage::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool)
{
    if (! juce::isPositiveAndBelow (row, (int) log.size())) return;
    const auto& e = log[(size_t) row];
    using D = DiagnosticsEngine::Direction;
    g.setFont (themeFont (13.0f));
    g.setColour (colours::dim);
    g.drawText (juce::String (e.timeMs / 1000.0, 3), 8, 0, 90, h, juce::Justification::centredLeft);
    g.setColour (e.direction == D::in ? colours::good : e.direction == D::out ? colours::accent : colours::warning);
    g.drawText (e.direction == D::in ? "IN" : e.direction == D::out ? "OUT" : "INFO", 104, 0, 46, h, juce::Justification::centredLeft);
    g.setColour (colours::text);
    g.drawText (e.text, 156, 0, w - 156 - (e.hex.isEmpty() ? 0 : 230), h, juce::Justification::centredLeft);
    g.setColour (colours::dim);
    g.drawText (e.hex, w - 226, 0, 220, h, juce::Justification::centredLeft);
}

//==============================================================================
void SettingsPage::refreshPresets()
{
    controllerKind.setToggleState (kind == PresetManager::Kind::controller, juce::dontSendNotification);
    performanceKind.setToggleState (kind == PresetManager::Kind::performance, juce::dontSendNotification);
    const auto previous = presetNames.items[presetList.getSelectedRow()];
    presetNames.items = core.presets.list (kind);
    presetList.updateContent();
    const auto i = presetNames.items.indexOf (previous);
    if (i >= 0) presetList.selectRow (i); else presetList.deselectAllRows();
    presetList.repaint();
    presetEmpty.setVisible (tab == Tab::presets && presetNames.items.isEmpty());
    presetHelp.setText (kind == PresetManager::Kind::controller
        ? "Controller presets store the setup: ports, channel, all assignments, pad settings, filters, clock and the automation library."
        : "Performance presets store what you play: program, pad position, FX Depth, Level Slider, Hold, bank settings and the selected pattern. "
          "Loading one sends these values as MIDI. Internal KP3 settings that MIDI cannot reach are not included.", juce::dontSendNotification);
}

void SettingsPage::report (const juce::Result& r, const juce::String& success)
{
    presetStatus.setColour (juce::Label::textColourId, r.wasOk() ? colours::accent : colours::danger);
    presetStatus.setText (r.wasOk() ? success : r.getErrorMessage(), juce::dontSendNotification);
    refreshPresets();
}

void SettingsPage::askName (const juce::String& title, const juce::String& initial, std::function<void (juce::String)> done)
{
    auto* w = new juce::AlertWindow (title, {}, juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("name", initial);
    w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer (this), w, done] (int r)
    {
        const auto name = w->getTextEditorContents ("name").trim();
        if (r == 1 && safe != nullptr && name.isNotEmpty()) done (name);
    }), true);
}

void SettingsPage::presetAction (int action)
{
    const auto selected = presetNames.items[presetList.getSelectedRow()];
    const bool needsSelection = action != 1 && action != 6;
    if (needsSelection && selected.isEmpty())
        return report (juce::Result::fail ("Select a preset first."), {});

    auto& p = core.presets;
    const auto current = [this] { return kind == PresetManager::Kind::controller ? core.controllerState() : core.performanceState(); };
    using FB = juce::FileBrowserComponent;

    switch (action)
    {
        case 0:
        {
            juce::var data;
            const auto r = p.load (kind, selected, data);
            if (r.wasOk())
            {
                if (kind == PresetManager::Kind::controller) core.applyControllerState (data, usesDirectPorts());
                else core.applyPerformanceState (data);
                settingsReplaced();
            }
            report (r, "Loaded \"" + selected + "\".");
            break;
        }
        case 1:
            askName ("Save preset as", "New preset", [this, current] (juce::String name)
            {
                if (core.presets.exists (kind, name)) return report (juce::Result::fail ("\"" + name + "\" already exists. Select it and choose Overwrite."), {});
                report (core.presets.save (kind, name, current()), "Saved \"" + name + "\".");
            });
            break;
        case 2: report (p.save (kind, selected, current()), "Overwritten \"" + selected + "\"."); break;
        case 3: askName ("Rename preset", selected, [this, selected] (juce::String name) { report (core.presets.rename (kind, selected, name), "Renamed."); }); break;
        case 4: { juce::String n; const auto r = p.duplicate (kind, selected, n); report (r, "Created \"" + n + "\"."); break; }
        case 5:
            juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::QuestionIcon)
                                            .withTitle ("Delete \"" + selected + "\"?").withMessage ("The preset file is moved to the trash.")
                                            .withButton ("Delete").withButton ("Cancel").withAssociatedComponent (this),
                                          [safe = juce::Component::SafePointer (this), selected] (int r)
                                          { if (r == 1 && safe != nullptr) safe->report (safe->core.presets.remove (safe->kind, selected), "Deleted."); });
            break;
        case 6:
            chooser = std::make_unique<juce::FileChooser> ("Import a preset", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.json");
            chooser->launchAsync (FB::openMode | FB::canSelectFiles, [safe = juce::Component::SafePointer (this)] (const juce::FileChooser& fc)
            {
                if (safe == nullptr || fc.getResult() == juce::File()) return;
                juce::String n;
                const auto r = safe->core.presets.importFile (safe->kind, fc.getResult(), n);
                safe->report (r, "Imported \"" + n + "\".");
            });
            break;
        case 7:
            chooser = std::make_unique<juce::FileChooser> ("Export the preset", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (selected + ".json"), "*.json");
            chooser->launchAsync (FB::saveMode | FB::canSelectFiles | FB::warnAboutOverwriting, [safe = juce::Component::SafePointer (this), selected] (const juce::FileChooser& fc)
            {
                if (safe != nullptr && fc.getResult() != juce::File())
                    safe->report (safe->core.presets.exportFile (safe->kind, selected, fc.getResult()), "Exported.");
            });
            break;
        default: break;
    }
}

//==============================================================================
void SettingsPage::paint (juce::Graphics& g)
{
    for (const auto& s : sections)
        if (s.tab == tab) drawPanel (g, s.bounds, s.title);
}

void SettingsPage::resized()
{
    constexpr int gap = 12;
    sections.clear();
    auto area = getLocalBounds().reduced (gap);
    auto top = area.removeFromTop (34);
    for (auto& t : tabs) { t.setBounds (top.removeFromLeft (180)); top.removeFromLeft (6); }
    area.removeFromTop (gap);

    const auto section = [this] (Tab t, const juce::String& title, juce::Rectangle<int> r)
    {
        sections.push_back ({ title, r, t });
        return r.withTrimmedTop (title.isEmpty() ? 10 : panelTitleHeight + 4).reduced (14, 0).withTrimmedBottom (10);
    };
    const auto labelled = [] (juce::Rectangle<int>& r, Text& label, juce::Component& c, int h = 28)
    {
        label.setBounds (r.removeFromTop (18));
        c.setBounds (r.removeFromTop (h));
        r.removeFromTop (8);
    };

    {   // connection
        auto a = area;
        auto left = a.removeFromLeft ((a.getWidth() - gap) * 56 / 100);
        a.removeFromLeft (gap);

        auto r = section (Tab::connection, "Ports", left);
        labelled (r, routeLabel, route);
        routeNote.setBounds (r.removeFromTop (core.isPlugin() ? 36 : 0));
        labelled (r, inLabel, inputPort);
        labelled (r, outLabel, outputPort);
        r.removeFromTop (4);
        auto b = r.removeFromTop (32);
        const auto w = b.getWidth() / 4;
        for (auto* x : { &rescan, &autoFind, &test, &resend }) x->setBounds (b.removeFromLeft (w).reduced (2, 0));
        r.removeFromTop (14);
        statusText.setBounds (r.removeFromTop (26));
        lastIn.setBounds (r.removeFromTop (22));
        lastOut.setBounds (r.removeFromTop (22));
        r.removeFromTop (6);
        testResult.setBounds (r.removeFromTop (54));

        auto c = section (Tab::connection, "Clock", a.withHeight (juce::jmin (a.getHeight(), 210)));
        labelled (c, clockLabel, clockSource);
        labelled (c, bpmLabel, bpm);
        sendClock.setBounds (c.removeFromTop (28));
    }

    {   // pad, banks, filters
        auto a = area;
        const auto w = (a.getWidth() - 2 * gap) / 3;
        auto c1 = a.removeFromLeft (w); a.removeFromLeft (gap);
        auto c2 = a.removeFromLeft (w); a.removeFromLeft (gap);

        auto r = section (Tab::pad, "XY pad", c1);
        labelled (r, smoothingLabel, smoothing);
        labelled (r, sensitivityLabel, sensitivity);
        labelled (r, rangeXLabel, rangeX);
        labelled (r, rangeYLabel, rangeY);
        for (auto* t : { &invertX, &invertY, &holdPosition }) t->setBounds (r.removeFromTop (30));

        const auto bankHeight = juce::jmin (c2.getHeight(), 4 * 92 + 48);
        r = section (Tab::pad, "Sample banks", c2.withHeight (bankHeight));
        for (size_t i = 0; i < (size_t) numSampleBanks; ++i)
        {
            auto b = r.removeFromTop (r.getHeight() / (numSampleBanks - (int) i));
            auto line = b.removeFromTop (28);
            bankLabels[i].setBounds (line.removeFromLeft (76));
            bankMode[i].setBounds (line.reduced (0, 1));
            b.removeFromTop (3);
            auto values = b.removeFromTop (28);
            bankVelocity[i].setBounds (values.removeFromLeft (values.getWidth() / 2).withTrimmedRight (6));
            bankGate[i].setBounds (values);
            if (i == 0)
            {
                auto names = b.removeFromTop (16);
                velocityLabel.setBounds (names.removeFromLeft (names.getWidth() / 2));
                gateLabel.setBounds (names);
            }
        }
        modeLabel.setBounds ({});

        auto filters = a.removeFromBottom (juce::jmin (222, a.getHeight() / 2));
        a.removeFromBottom (gap);
        r = section (Tab::pad, "Transmission", a);
        labelled (r, intervalLabel, interval);
        labelled (r, thresholdLabel, threshold);
        labelled (r, settleLabel, settle);

        r = section (Tab::pad, "MIDI filters", filters);
        auto in = r.removeFromLeft (r.getWidth() / 2);
        filterInLabel.setBounds (in.removeFromTop (20));
        filterOutLabel.setBounds (r.removeFromTop (20));
        const auto fh = juce::jmin (30, in.getHeight() / 5);
        for (size_t i = 0; i < 5; ++i)
        {
            filterIn[i].setBounds (in.removeFromTop (fh));
            filterOut[i].setBounds (r.removeFromTop (fh));
        }
    }

    {   // presets
        auto a = area;
        auto side = a.removeFromRight (300);
        a.removeFromRight (gap);
        auto r = section (Tab::presets, {}, a);
        auto kinds = r.removeFromTop (32);
        performanceKind.setBounds (kinds.removeFromLeft (180));
        kinds.removeFromLeft (6);
        controllerKind.setBounds (kinds.removeFromLeft (180));
        r.removeFromTop (8);
        presetHelp.setBounds (r.removeFromTop (54));
        presetStatus.setBounds (r.removeFromBottom (24));
        presetList.setBounds (r);
        presetEmpty.setBounds (r);

        r = section (Tab::presets, "Actions", side.removeFromTop (240));
        for (size_t i = 0; i < 8; i += 2)
        {
            auto line = r.removeFromTop (38);
            presetButtons[i].setBounds (line.removeFromLeft (line.getWidth() / 2).reduced (3));
            presetButtons[i + 1].setBounds (line.reduced (3));
        }
        r.removeFromTop (4);
        factory.setBounds (r.removeFromTop (34).reduced (3, 1));
        side.removeFromTop (gap);
        r = section (Tab::presets, "Window", side.removeFromTop (100));
        labelled (r, scaleLabel, scale);
    }

    {   // diagnostics
        auto a = area;
        auto bottom = a.removeFromBottom (96);
        a.removeFromBottom (gap);
        auto r = section (Tab::diagnostics, {}, a);
        auto head = r.removeFromTop (30);
        copyLog.setBounds (head.removeFromRight (90));
        head.removeFromRight (6);
        clearLog.setBounds (head.removeFromRight (70));
        counters.setBounds (head);
        r.removeFromTop (6);
        logList.setBounds (r);

        r = section (Tab::diagnostics, {}, bottom);
        sysexLabel.setBounds (r.removeFromTop (18));
        auto line = r.removeFromTop (30);
        sendSysex.setBounds (line.removeFromRight (80));
        line.removeFromRight (6);
        sysex.setBounds (line);
        sysexStatus.setBounds (r.removeFromTop (22));
    }
}
}
