#include "MainComponent.h"

namespace kp3::gui
{
void StatusBar::update()
{
    State s;
    const auto t = core.now();
    s.in  = t - core.diagnostics.lastInMs.load()  < 120.0;
    s.out = t - core.diagnostics.lastOutMs.load() < 120.0;

    const auto* p = core.params.isKnown (ControlId::program) ? core.programs.find (core.getProgram()) : nullptr;
    s.program = p != nullptr ? p->code + "  " + p->name : "No program";
    {
        const juce::ScopedLock sl (core.lock);
        s.status = core.monitor.getStatus();
        s.connection = core.getRoute() == Route::hostMidi && s.status != ConnectionMonitor::Status::verified
                     ? juce::String ("Routed through the DAW") : ConnectionMonitor::describe (s.status);
        s.channel = "Ch " + juce::String (core.mapper.getGlobalChannel());
        const auto source = core.clock.getSource();
        s.clockWarning = source == ClockSource::external && ! core.clock.isExternalPresent();
        s.bpm = juce::String (core.clock.getBpm(), 1) + (source == ClockSource::internal ? " INT"
                  : source == ClockSource::host ? " DAW" : core.clock.isExternalPresent() ? " EXT" : core.clock.isExternalLost() ? " EXT lost" : " EXT waiting");
        using A = XYAutomationEngine::State;
        const auto a = core.automation.getState();
        s.mode = core.learn.isActive() ? "MIDI Learn" : a == A::playing ? "Automation" : a == A::paused ? "Paused"
               : a == A::armed ? "Armed" : a == A::recording ? "Recording" : "Live";
    }
    if (! (s == state)) { state = s; repaint(); }
}

void StatusBar::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff101214));
    auto r = getLocalBounds().reduced (14, 0);

    const auto dot = [&g] (juce::Rectangle<int>& area, juce::Colour c)
    {
        g.setColour (c);
        g.fillEllipse (area.removeFromLeft (10).toFloat().withSizeKeepingCentre (9, 9));
        area.removeFromLeft (7);
    };
    const auto text = [&g] (juce::Rectangle<int> area, const juce::String& s, juce::Colour c, bool bold = false)
    {
        g.setColour (c);
        g.setFont (themeFont (13.5f, bold));
        g.drawText (s, area, juce::Justification::centredLeft);
    };

    using S = ConnectionMonitor::Status;
    auto a = r.removeFromLeft (212);
    dot (a, state.status == S::verified ? colours::good : state.status == S::lost ? colours::danger
          : state.status == S::disconnected ? colours::line : colours::warning);
    text (a, state.connection, colours::text, true);

    for (const auto& [name, lit] : { std::pair { "MIDI IN", state.in }, { "MIDI OUT", state.out } })
    {
        a = r.removeFromLeft (92);
        dot (a, lit ? colours::accent : colours::line);
        text (a, name, colours::dim);
    }
    text (r.removeFromRight (90), state.mode, state.mode == "Live" ? colours::dim : colours::warning, true);
    text (r.removeFromRight (138), state.bpm, state.clockWarning ? colours::warning : colours::text);
    text (r.removeFromRight (54), state.channel, colours::text);
    text (r.withTrimmedLeft (8), state.program, colours::accent, true);
}

//==============================================================================
struct MainComponent::Content final : juce::Component
{
    Content (ApplicationCore& c, MainComponent& owner)
        : status (c), control (c), browser (c), matrix (c), automation (c),
          settings (c, [this] { for (auto* p : pages) p->reload(); }, [&owner] { owner.resized(); if (owner.onScaleChanged) owner.onScaleChanged(); }),
          pages { &control, &browser, &matrix, &automation, &settings }
    {
        addAndMakeVisible (status);
        const std::array<const char*, 5> names { "Control", "Effects", "MIDI Matrix", "XY Automation", "Settings" };
        for (int i = 0; i < 5; ++i)
        {
            tabs[(size_t) i].setButtonText (names[(size_t) i]);
            tabs[(size_t) i].onClick = [&owner, i] { owner.showPage (i); };
            addAndMakeVisible (tabs[(size_t) i]);
            addChildComponent (pages[(size_t) i]);
        }
        learn.onClick = [&c, &owner]
        {
            {
                const juce::ScopedLock sl (c.lock);
                if (c.learn.isActive()) { c.learn.cancel(); return; }
                c.learn.beginSelecting();
            }
            owner.showPage (0);
        };
        panic.setTooltip ("Stops automation and releases every note and the pad (key: Esc)");
        panic.onClick = [&c] { c.panic(); };
        accept.onClick = [&c] { c.answerLearnConflict (true); };
        decline.onClick = [&c] { c.answerLearnConflict (false); };
        for (auto* b : { &learn, &panic }) addAndMakeVisible (b);
        for (auto* x : std::initializer_list<juce::Component*> { &banner, &accept, &decline }) addChildComponent (x);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (colours::background);
        if (banner.isVisible())
        {
            g.setColour (colours::warning.withAlpha (0.18f));
            g.fillRect (bannerArea);
        }
    }

    void resized() override
    {
        auto r = getLocalBounds();
        status.setBounds (r.removeFromTop (34));
        auto bar = r.removeFromTop (46).reduced (12, 6);
        for (auto& t : tabs) { t.setBounds (bar.removeFromLeft (124)); bar.removeFromLeft (6); }
        panic.setBounds (bar.removeFromRight (76));
        bar.removeFromRight (6);
        learn.setBounds (bar.removeFromRight (110));

        bannerArea = banner.isVisible() ? r.removeFromTop (40) : juce::Rectangle<int>();
        auto b = bannerArea.reduced (14, 6);
        if (accept.isVisible())
        {
            decline.setBounds (b.removeFromRight (90));
            b.removeFromRight (6);
            accept.setBounds (b.removeFromRight (120));
        }
        banner.setBounds (b);
        for (auto* p : pages) p->setBounds (r);
    }

    StatusBar status;
    ControlPage control;
    BrowserPage browser;
    MatrixPage matrix;
    AutomationPage automation;
    SettingsPage settings;
    std::array<Page*, 5> pages;
    std::array<LitButton, 5> tabs;
    LitButton learn { "MIDI Learn", colours::warning }, panic { "Panic", colours::danger }, accept { "Assign anyway", colours::warning }, decline { "Cancel" };
    Text banner { {}, 15, colours::text, true };
    juce::Rectangle<int> bannerArea;
    double learnDoneMs = -1;
};

MainComponent::MainComponent (ApplicationCore& c) : core (c)
{
    setLookAndFeel (&*theme);
    juce::LookAndFeel::setDefaultLookAndFeel (&*theme);
    content = std::make_unique<Content> (c, *this);
    addAndMakeVisible (*content);
    setWantsKeyboardFocus (true);
    showPage (0);
    setSize (juce::roundToInt (designWidth * c.uiScale), juce::roundToInt (designHeight * c.uiScale));
    startTimerHz (45);
}

MainComponent::~MainComponent()
{
    stopTimer();
    for (int i = 0; i < numSampleBanks; ++i)
        if (keysDown[(size_t) i]) core.samples.release (i);
    for (const auto& ci : controlTable) core.params.setGrabbed (ci.id, false);
    content.reset();
    juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

void MainComponent::showPage (int i)
{
    page = juce::jlimit (0, 4, i);
    for (int n = 0; n < 5; ++n)
    {
        content->pages[(size_t) n]->setVisible (n == page);
        content->tabs[(size_t) n].setToggleState (n == page, juce::dontSendNotification);
    }
    content->pages[(size_t) page]->reload();
    content->pages[(size_t) page]->update();
}

void MainComponent::timerCallback()
{
    content->status.update();
    content->pages[(size_t) page]->update();
    updateBanner();
}

void MainComponent::updateBanner()
{
    using L = MidiLearnEngine::State;
    juce::String message;
    bool question = false;
    {
        const juce::ScopedLock sl (core.lock);
        auto& l = core.learn;
        const auto target = juce::String (info (l.getTarget()).name);
        switch (l.getState())
        {
            case L::idle:       content->learnDoneMs = -1; break;
            case L::selecting:  message = "MIDI Learn: click the control you want to assign."; break;
            case L::waiting:    message = "Now operate " + target + " on the KP3" + (info (l.getTarget()).continuous && l.getTarget() != ControlId::program ? " and move it over a wide range." : "."); break;
            case L::collecting: message = "Listening..."; break;
            case L::confirming:
            {
                juce::StringArray others;
                for (auto id : l.getConflicts()) others.add (info (id).name);
                message = MidiMapper::describe (l.getCandidate()) + " is already used by " + others.joinIntoString (", ") + ". Assign it to " + target + " as well?";
                question = true;
                break;
            }
            case L::done:
                if (content->learnDoneMs < 0) content->learnDoneMs = core.now();
                message = target + " is now " + MidiMapper::describe (l.getCandidate()) + ".";
                if (core.now() - content->learnDoneMs > 3000.0) l.cancel();
                break;
        }
        content->learn.setToggleState (l.isActive(), juce::dontSendNotification);
        content->learn.setButtonText (l.isActive() ? "Cancel Learn" : "MIDI Learn");
    }

    setTextIfChanged (content->banner, message);
    if (content->banner.isVisible() != message.isNotEmpty() || content->accept.isVisible() != question)
    {
        content->banner.setVisible (message.isNotEmpty());
        content->accept.setVisible (question);
        content->decline.setVisible (question);
        content->resized();
        content->repaint();
    }
}

void MainComponent::resized()
{
    if (content == nullptr) return;
    const auto s = juce::jlimit (0.5f, 2.5f, core.uiScale);
    content->setTransform (juce::AffineTransform::scale (s));
    content->setBounds (0, 0, juce::roundToInt ((float) getWidth() / s), juce::roundToInt ((float) getHeight() / s));
}

void MainComponent::paint (juce::Graphics& g) { g.fillAll (colours::background); }

bool MainComponent::keyPressed (const juce::KeyPress& k)
{
    if (k.getModifiers().isCommandDown() || k.getModifiers().isAltDown())
        return false;
    if (k.isKeyCode (juce::KeyPress::escapeKey)) { core.panic(); return true; }
    if (k.isKeyCode ('H')) { content->control.triggerHold(); return true; }
    if (k.isKeyCode (juce::KeyPress::spaceKey))
    {
        const juce::ScopedLock sl (core.lock);
        core.automation.getState() == XYAutomationEngine::State::playing ? core.automation.stop() : core.automation.play();
        return true;
    }
    return juce::isPositiveAndBelow (k.getKeyCode() - '1', numSampleBanks);    // handled in keyStateChanged
}

bool MainComponent::keyStateChanged (bool)
{
    bool used = false;
    for (int i = 0; i < numSampleBanks; ++i)
    {
        const bool down = juce::KeyPress::isKeyCurrentlyDown ('1' + i) && hasKeyboardFocus (true)
                          && dynamic_cast<juce::TextEditor*> (juce::Component::getCurrentlyFocusedComponent()) == nullptr;
        auto& was = keysDown[(size_t) i];
        if (down == was) continue;
        was = down;
        down ? core.samples.press (i) : core.samples.release (i);
        used = true;
    }
    return used;
}
}
