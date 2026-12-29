#include "ControlPage.h"

namespace kp3::gui
{
void ControlPage::SampleButton::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    const auto base = lit ? colours::accent : colours::raised;
    g.setGradientFill ({ base.brighter (0.12f), 0, r.getY(), base.darker (0.15f), 0, r.getBottom(), false });
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (lit ? colours::text : colours::line);
    g.drawRoundedRectangle (r, 8.0f, lit ? 2.0f : 1.0f);
    g.setColour (lit ? colours::background : colours::text);
    g.setFont (themeFont (juce::jmin (32.0f, r.getHeight() * 0.42f), true));
    g.drawText (letter, r.withTrimmedBottom (r.getHeight() * 0.3f), juce::Justification::centred);
    g.setColour (lit ? colours::background : colours::dim);
    g.setFont (themeFont (11.5f));
    g.drawText (note, r.withTrimmedTop (r.getHeight() * 0.62f), juce::Justification::centred);
}

ControlPage::ControlPage (ApplicationCore& c) : Page (c), padView (c)
{
    addAndMakeVisible (padView);
    addContinuous (fxDepth, ControlId::fxDepth);
    addContinuous (level, ControlId::level);
    fxDepth.setTooltip ("FX DEPTH: depth of the effect on the KP3. Double-click for the centre.");
    level.setTooltip ("LEVEL slider of the KP3: playback volume of all sample banks. It is not a master volume.");

    for (auto* t : { &fxValue, &levelValue, &fxOrigin, &levelOrigin, &holdOrigin })
    {
        t->setJustificationType (juce::Justification::centred);
        addAndMakeVisible (t);
    }

    hold.setTooltip ("Sends the HOLD message (key: H)");
    hold.onClick = [this] { core.params.set (ControlId::hold, core.params.isOn (ControlId::hold) ? 0.0f : 1.0f, Origin::user, true); };
    addAndMakeVisible (hold);

    for (int i = 0; i < numSampleBanks; ++i)
    {
        auto& s = samples[(size_t) i];
        s.letter = juce::String::charToString ((juce::juce_wchar) ('A' + i));
        s.setTooltip ("Triggers sample bank " + s.letter + " (key: " + juce::String (i + 1) + ")");
        s.onPress = [this, i] (bool down) { down ? core.samples.press (i) : core.samples.release (i); };
        addAndMakeVisible (s);
    }

    for (int i = 0; i < XYPadEngine::numMemorySlots; ++i)
    {
        auto& b = memory[(size_t) i];
        b.setButtonText (juce::String (i + 1));
        b.setTooltip ("Recall pad position " + juce::String (i + 1) + ". Shift-click, or Store and then click, saves the current one.");
        b.onClick = [this, i]
        {
            const bool save = store.getToggleState() || juce::ModifierKeys::currentModifiers.isShiftDown();
            const juce::ScopedLock sl (core.lock);
            auto& slot = core.pad.memory[(size_t) i];
            if (save)
                slot = { core.params.get (ControlId::padX), core.params.get (ControlId::padY) };
            else if (slot)
                core.pad.setValue (*slot, Origin::user);
            store.setToggleState (false, juce::dontSendNotification);
        };
        addAndMakeVisible (b);
    }
    store.onClick = [this] { store.setToggleState (! store.getToggleState(), juce::dontSendNotification); };
    addAndMakeVisible (store);
    addAndMakeVisible (memoryLabel);

    previous.onClick = [this] { core.selectProgram ((core.getProgram() + 127) % 128); };
    next.onClick     = [this] { core.selectProgram (core.params.isKnown (ControlId::program) ? (core.getProgram() + 1) % 128 : 0); };
    previous.setTooltip ("Previous effect program");
    next.setTooltip ("Next effect program");
    for (auto* b : { &previous, &next }) addAndMakeVisible (b);
    for (auto* t : { &programCode, &programName, &programAxes })
    {
        t->setJustificationType (juce::Justification::centred);
        addAndMakeVisible (t);
    }

    play.onClick   = [this] { const juce::ScopedLock sl (core.lock);
                              if (core.automation.getState() == XYAutomationEngine::State::playing) core.automation.pause();
                              else core.automation.play(); };
    stop.onClick   = [this] { const juce::ScopedLock sl (core.lock); core.automation.stop(); };
    record.onClick = [this] { core.recordAutomation(); };
    record.setTooltip ("Records the pad, on screen or on the KP3. Starts with the first touch.");
    for (auto* b : { &play, &stop, &record }) addAndMakeVisible (b);
    addAndMakeVisible (automationText);

    addChildComponent (learnOverlay);
}

void ControlPage::addContinuous (juce::Slider& s, ControlId id)
{
    s.setRange (0.0, 1.0);
    s.setDoubleClickReturnValue (true, 0.5);
    s.setMouseDragSensitivity (220);
    s.setWantsKeyboardFocus (false);
    s.onDragStart   = [this, id] { core.params.setGrabbed (id, true); };
    s.onDragEnd     = [this, id] { core.params.setGrabbed (id, false); };
    s.onValueChange = [this, &s, id] { core.params.set (id, (float) s.getValue(), Origin::user); };
    addAndMakeVisible (s);
}

juce::String ControlPage::originText (ControlId id) const
{
    if (! core.params.isKnown (id))
        return "not set yet";
    return core.params.originOf (id) == Origin::hardware ? "from KP3" : "sent";
}

void ControlPage::update()
{
    padView.update();

    const auto show = [this] (juce::Slider& s, Text& value, Text& origin, ControlId id)
    {
        if (! core.params.isGrabbed (id) && std::abs (s.getValue() - (double) core.params.get (id)) > 0.0005)
            s.setValue (core.params.get (id), juce::dontSendNotification);
        setTextIfChanged (value, core.params.isKnown (id) ? juce::String (toMidi7 (core.params.get (id))) : "-");
        setTextIfChanged (origin, originText (id));
        origin.setColour (juce::Label::textColourId, core.params.originOf (id) == Origin::hardware ? colours::good : colours::dim);
    };
    show (fxDepth, fxValue, fxOrigin, ControlId::fxDepth);
    show (level, levelValue, levelOrigin, ControlId::level);

    const bool on = core.params.isOn (ControlId::hold);
    hold.setToggleState (on, juce::dontSendNotification);
    hold.setButtonText (on ? "HOLD ON" : "HOLD");
    setTextIfChanged (holdOrigin, originText (ControlId::hold));
    holdOrigin.setColour (juce::Label::textColourId, core.params.originOf (ControlId::hold) == Origin::hardware ? colours::good : colours::dim);

    const auto* p = core.params.isKnown (ControlId::program) ? core.programs.find (core.getProgram()) : nullptr;
    setTextIfChanged (programCode, p != nullptr ? p->code : "---");
    setTextIfChanged (programName, p != nullptr ? p->name : "No program selected yet");
    setTextIfChanged (programAxes, p != nullptr ? "X: " + p->xAxis + "    Y: " + p->yAxis : juce::String());

    const juce::ScopedLock sl (core.lock);

    for (int i = 0; i < numSampleBanks; ++i)
    {
        auto& s = samples[(size_t) i];
        const bool lit = core.params.isOn (sampleControl (i));
        const auto& m = core.mapper.get (sampleControl (i));
        const auto note = juce::String (MidiMapper::typeName (m.type)) + " " + juce::String (m.number);
        if (lit != s.lit || note != s.note)
        {
            s.lit = lit;
            s.note = note;
            s.repaint();
        }
    }

    for (int i = 0; i < XYPadEngine::numMemorySlots; ++i)
        memory[(size_t) i].setColour (juce::TextButton::textColourOffId,
                                      core.pad.memory[(size_t) i] ? colours::accent : colours::dim);

    using S = XYAutomationEngine::State;
    const auto state = core.automation.getState();
    const auto* pattern = core.automation.current();
    play.setButtonText (state == S::playing ? "Pause" : "Play");
    play.setToggleState (state == S::playing, juce::dontSendNotification);
    play.setEnabled (pattern != nullptr);
    record.setToggleState (state == S::armed || state == S::recording, juce::dontSendNotification);
    setTextIfChanged (automationText,
                      state == S::armed ? "Touch the pad to start recording"
                    : state == S::recording ? "Recording... press Rec to finish"
                    : pattern == nullptr ? "No pattern yet" : pattern->name);

    using L = MidiLearnEngine::State;
    const auto l = core.learn.getState();
    const bool learning = l == L::selecting || l == L::waiting || l == L::collecting;
    if (learnOverlay.isVisible() != learning)
        learnOverlay.setVisible (learning);
    if (learning)
        learnOverlay.repaint();
}

void ControlPage::resized()
{
    constexpr int gap = 12;
    auto area = getLocalBounds().reduced (gap);
    auto right = area.removeFromRight (juce::jlimit (370, 560, area.getWidth() * 38 / 100));
    area.removeFromRight (gap);

    // ---- left: pad and its strip ----
    auto strip = area.removeFromBottom (38);
    area.removeFromBottom (gap);
    padView.setBounds (area);
    memoryLabel.setBounds (strip.removeFromLeft (88));
    store.setBounds (strip.removeFromRight (70));
    strip.removeFromRight (6);
    const auto slotWidth = strip.getWidth() / XYPadEngine::numMemorySlots;
    for (auto& b : memory)
        b.setBounds (strip.removeFromLeft (slotWidth).reduced (3, 0));

    // ---- right column ----
    programPanel = right.removeFromTop (juce::jlimit (118, 150, right.getHeight() * 21 / 100));
    right.removeFromTop (gap);
    automationPanel = right.removeFromBottom (54);
    right.removeFromBottom (gap);
    samplePanel = right.removeFromBottom (juce::jlimit (110, 180, right.getHeight() * 30 / 100));
    right.removeFromBottom (gap);

    auto p = programPanel.reduced (12, 8);
    previous.setBounds (p.removeFromLeft (44).withSizeKeepingCentre (44, 56));
    next.setBounds (p.removeFromRight (44).withSizeKeepingCentre (44, 56));
    p.reduce (8, 0);
    programCode.setBounds (p.removeFromTop (p.getHeight() * 44 / 100));
    programName.setBounds (p.removeFromTop (p.getHeight() / 2));
    programAxes.setBounds (p);

    auto a = automationPanel.reduced (10, 10);
    for (auto* b : { &play, &stop, &record })
    {
        b->setBounds (a.removeFromLeft (62));
        a.removeFromLeft (6);
    }
    automationText.setBounds (a.withTrimmedLeft (6));

    auto s = samplePanel.withTrimmedTop (panelTitleHeight).reduced (10, 0).withTrimmedBottom (10);
    const auto sw = s.getWidth() / numSampleBanks;
    for (auto& b : samples) b.setBounds (s.removeFromLeft (sw).reduced (4, 0));

    levelPanel = right.removeFromRight (right.getWidth() * 36 / 100);
    right.removeFromRight (gap);
    holdPanel = right.removeFromBottom (88);
    right.removeFromBottom (gap);
    fxPanel = right;

    auto h = holdPanel.reduced (10);
    holdOrigin.setBounds (h.removeFromBottom (16));
    hold.setBounds (h.withTrimmedBottom (4));

    auto f = fxPanel.withTrimmedTop (panelTitleHeight).reduced (8, 4);
    fxOrigin.setBounds (f.removeFromBottom (16));
    fxValue.setBounds (f.removeFromBottom (28));
    fxDepth.setBounds (f);

    auto l = levelPanel.withTrimmedTop (panelTitleHeight + 14).reduced (8, 4);
    levelOrigin.setBounds (l.removeFromBottom (16));
    levelValue.setBounds (l.removeFromBottom (28));
    level.setBounds (l);

    learnOverlay.setBounds (getLocalBounds());
    const auto pad = padView.getBounds();
    learnRegions = { { pad.withTrimmedTop (pad.getHeight() * 2 / 3), ControlId::padX },
                     { pad.withTrimmedBottom (pad.getHeight() / 3).withTrimmedRight (pad.getWidth() / 2), ControlId::padY },
                     { pad.withTrimmedBottom (pad.getHeight() / 3).withTrimmedLeft (pad.getWidth() / 2), ControlId::padTouch },
                     { programPanel, ControlId::program }, { fxPanel, ControlId::fxDepth },
                     { levelPanel, ControlId::level }, { holdPanel, ControlId::hold } };
    for (int i = 0; i < numSampleBanks; ++i)
        learnRegions.push_back ({ samples[(size_t) i].getBounds(), sampleControl (i) });
}

void ControlPage::paint (juce::Graphics& g)
{
    drawPanel (g, programPanel);
    drawPanel (g, automationPanel);
    drawPanel (g, holdPanel);
    drawPanel (g, fxPanel, "FX Depth");
    drawPanel (g, levelPanel, "Level Slider");
    drawPanel (g, samplePanel, "Sample banks");
    g.setColour (colours::dim);
    g.setFont (themeFont (11.5f));
    g.drawText ("Sample bank volume", levelPanel.reduced (14, 0).withTrimmedTop (panelTitleHeight - 4).withHeight (16), juce::Justification::centredLeft);
}

void ControlPage::LearnOverlay::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xe6101214));
    const juce::ScopedLock sl (page.core.lock);
    const auto& learn = page.core.learn;
    const bool armed = learn.wantsMessages();

    for (const auto& [r, id] : page.learnRegions)
    {
        const bool target = armed && learn.getTarget() == id;
        const auto box = r.toFloat().reduced (3.0f);
        g.setColour (target ? colours::warning.withAlpha (0.35f) : colours::accent.withAlpha (0.12f));
        g.fillRoundedRectangle (box, 8.0f);
        g.setColour (target ? colours::warning : colours::accent);
        g.drawRoundedRectangle (box, 8.0f, 1.5f);
        g.setColour (colours::text);
        g.setFont (themeFont (15.0f, true));
        g.drawFittedText (info (id).name, r.reduced (6), juce::Justification::centred, 2);
    }
}

void ControlPage::LearnOverlay::mouseUp (const juce::MouseEvent& e)
{
    for (const auto& [r, id] : page.learnRegions)
        if (r.contains (e.getPosition()))
        {
            const juce::ScopedLock sl (page.core.lock);
            page.core.learn.arm (id);
            return;
        }
}
}
