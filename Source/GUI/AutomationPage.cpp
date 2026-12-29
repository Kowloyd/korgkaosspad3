#include "AutomationPage.h"

namespace kp3::gui
{
using State = XYAutomationEngine::State;

//==============================================================================
juce::Point<float> AutomationPage::Canvas::toPixels (float x, float y) const
{
    const auto a = area();
    return { a.getX() + x * a.getWidth(), a.getBottom() - y * a.getHeight() };
}

juce::Point<float> AutomationPage::Canvas::toUnits (juce::Point<float> p) const
{
    const auto a = area();
    return { sanitise ((p.x - a.getX()) / a.getWidth()), sanitise ((a.getBottom() - p.y) / a.getHeight()) };
}

int AutomationPage::Canvas::pointAt (juce::Point<float> p) const
{
    if (! pattern) return -1;
    int best = -1;
    float nearest = 12.0f;
    for (size_t i = 0; i < pattern->points.size(); ++i)
        if (const auto d = toPixels (pattern->points[i].x, pattern->points[i].y).getDistanceFrom (p); d < nearest)
        {
            nearest = d;
            best = (int) i;
        }
    return best;
}

void AutomationPage::Canvas::paint (juce::Graphics& g)
{
    g.setColour (juce::Colour (0xff0c0e10));
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 10.0f);
    const auto a = area();
    for (int i = 0; i <= 8; ++i)
    {
        g.setColour (i % 4 == 0 ? colours::line : colours::line.withAlpha (0.4f));
        g.drawVerticalLine (juce::roundToInt (a.getX() + a.getWidth() * (float) i / 8.0f), a.getY(), a.getBottom());
        g.drawHorizontalLine (juce::roundToInt (a.getY() + a.getHeight() * (float) i / 8.0f), a.getX(), a.getRight());
    }

    if (! drawing.empty())
    {
        juce::Path p;
        for (size_t i = 0; i < drawing.size(); ++i)
            i == 0 ? p.startNewSubPath (toPixels (drawing[i].x, drawing[i].y)) : p.lineTo (toPixels (drawing[i].x, drawing[i].y));
        g.setColour (colours::warning);
        g.strokePath (p, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        return;
    }

    if (! pattern || pattern->points.empty())
    {
        g.setColour (colours::dim);
        g.setFont (themeFont (17.0f));
        g.drawText ("Draw a movement here", getLocalBounds(), juce::Justification::centred);
        return;
    }

    // The curve is sampled from the engine's own interpolation, so it shows what will be sent.
    juce::Path p;
    bool pen = false;
    const auto steps = juce::jlimit (200, 1500, (int) pattern->points.size() * 8);
    for (int i = 0; i <= steps; ++i)
        if (const auto s = pattern->evaluate ((double) i / steps, interpolation))
        {
            const auto at = toPixels (s->x, s->y);
            pen && s->touch ? p.lineTo (at) : p.startNewSubPath (at);
            pen = s->touch;
        }
    g.setColour (colours::accent.withAlpha (0.9f));
    g.strokePath (p, juce::PathStrokeType (2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    if (! drawMode)
        for (size_t i = 0; i < pattern->points.size(); ++i)
        {
            const auto c = juce::Rectangle<float> (9, 9).withCentre (toPixels (pattern->points[i].x, pattern->points[i].y));
            g.setColour ((int) i == dragged ? colours::warning : colours::text);
            g.fillEllipse (c);
            g.setColour (colours::background);
            g.drawEllipse (c, 1.5f);
        }

    const auto start = toPixels (pattern->points.front().x, pattern->points.front().y);
    g.setColour (colours::good);
    g.drawEllipse (juce::Rectangle<float> (16, 16).withCentre (start), 2.0f);

    if (playhead)
    {
        const auto c = toPixels (playhead->x, playhead->y);
        g.setColour (colours::text);
        g.fillEllipse (juce::Rectangle<float> (18, 18).withCentre (c));
        g.setColour (colours::accent);
        g.drawEllipse (juce::Rectangle<float> (26, 26).withCentre (c), 2.5f);
    }
}

void AutomationPage::Canvas::mouseDown (const juce::MouseEvent& e)
{
    if (drawMode) { drawing = { toUnits (e.position) }; repaint(); return; }

    dragged = pointAt (e.position);
    if (dragged >= 0 && e.mods.isPopupMenu())
    {
        const auto i = dragged;
        dragged = -1;
        page.changePattern ([i] (AutomationPattern& p) { if (p.points.size() > 2) p.points.erase (p.points.begin() + i); });
    }
    repaint();
}

void AutomationPage::Canvas::mouseDrag (const juce::MouseEvent& e)
{
    const auto u = toUnits (e.position);
    if (drawMode)
    {
        if (! drawing.empty() && drawing.back().getDistanceFrom (u) > 0.002f && drawing.size() < 20000)
        {
            drawing.push_back (u);
            repaint();
        }
    }
    else if (dragged >= 0)
    {
        page.changePattern ([i = (size_t) dragged, u] (AutomationPattern& p)
                            { if (i < p.points.size()) { p.points[i].x = u.x; p.points[i].y = u.y; } });
    }
}

void AutomationPage::Canvas::mouseUp (const juce::MouseEvent&)
{
    dragged = -1;
    if (drawMode && drawing.size() >= 2)
    {
        {
            const juce::ScopedLock sl (page.core.lock);
            auto& a = page.core.automation;
            auto p = AutomationPattern::fromDrawing (drawing, "Pattern " + juce::String ((int) a.patterns.size() + 1));
            a.add (std::move (p));
        }
        page.reload();
    }
    drawing.clear();
    repaint();
}

void AutomationPage::Canvas::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (drawMode || ! pattern || pattern->points.size() < 2 || pointAt (e.position) >= 0)
        return;

    // Insert into the nearest place on the curve.
    const auto u = toUnits (e.position);
    float best = 10.0f, at = 0;
    for (int i = 0; i <= 1000; ++i)
        if (const auto s = pattern->evaluate (i / 1000.0, interpolation))
            if (const auto d = u.getDistanceFrom ({ s->x, s->y }); d < best) { best = d; at = (float) i / 1000.0f; }
    page.changePattern ([u, at] (AutomationPattern& p) { p.points.push_back ({ at, u.x, u.y, true }); p.sortPoints(); });
}

//==============================================================================
AutomationPage::AutomationPage (ApplicationCore& c) : Page (c)
{
    addAndMakeVisible (canvas);
    list.setRowHeight (32);
    list.setTitle ("Automation patterns");
    addAndMakeVisible (list);
    emptyList.setJustificationType (juce::Justification::centredTop);
    emptyList.setMinimumHorizontalScale (1.0f);
    addChildComponent (emptyList);

    drawButton.onClick  = [this] { setDrawMode (true); };
    editButton.onClick  = [this] { setDrawMode (false); };
    closeButton.setTooltip ("Adds a segment back to the starting point so that the loop has no jump");
    closeButton.onClick = [this] { changePattern ([] (AutomationPattern& p) { p.closeLoop(); }); };
    play.onClick   = [this] { const juce::ScopedLock sl (core.lock); core.automation.play(); };
    pause.onClick  = [this] { const juce::ScopedLock sl (core.lock); core.automation.pause(); };
    stop.onClick   = [this] { const juce::ScopedLock sl (core.lock); core.automation.stop(); };
    record.onClick = [this] { core.recordAutomation(); reload(); };
    record.setTooltip ("Records the pad on the Control page or the real KP3 pad. Starts with the first touch.");

    rename.onClick    = [this] { renamePattern(); };
    duplicate.onClick = [this]
    {
        { const juce::ScopedLock sl (core.lock);
          if (auto* p = core.automation.current()) { auto copy = *p; copy.name = (copy.name + " copy").substring (0, 64); core.automation.add (std::move (copy)); } }
        reload();
    };
    remove.onClick = [this]
    {
        juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::QuestionIcon)
                                        .withTitle ("Delete this pattern?").withMessage ("The pattern is removed from the library. This cannot be undone.")
                                        .withButton ("Delete").withButton ("Cancel").withAssociatedComponent (this),
                                      [safe = juce::Component::SafePointer (this)] (int r)
                                      {
                                          if (r != 1 || safe == nullptr) return;
                                          { const juce::ScopedLock sl (safe->core.lock); safe->core.automation.removeCurrent(); }
                                          safe->reload();
                                      });
    };
    import.onClick   = [this] { importPattern(); };
    exporter.onClick = [this] { exportPattern(); };

    for (auto* b : { &drawButton, &editButton, &closeButton, &play, &pause, &stop, &record, &rename, &duplicate, &remove, &import, &exporter })
        addAndMakeVisible (b);

    const auto settingsChanged = [this]
    {
        if (updating) return;
        {
            const juce::ScopedLock sl (core.lock);
            auto& s = core.automation.settings;
            s.loop = loop.getToggleState();
            s.syncToTempo = sync.getToggleState();
            s.sendTouch = touch.getToggleState();
            s.followTransport = follow.getToggleState();
            s.speed = speed.getValue();
            s.interpolation = (Interpolation) (interpolation.getSelectedId() - 1);
        }
        refreshPattern();
    };
    for (auto* t : { &loop, &sync, &touch, &follow }) { t->onClick = settingsChanged; addAndMakeVisible (t); }
    follow.setTooltip ("Incoming MIDI Start, Stop and Continue control the playback");

    const auto setup = [this] (juce::Slider& s, double lo, double hi, double step, double mid, const juce::String& suffix)
    {
        s.setSliderStyle (juce::Slider::LinearHorizontal);
        s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 66, 26);
        s.setRange (lo, hi, step);
        s.setSkewFactorFromMidPoint (mid);
        s.setTextValueSuffix (suffix);
        addAndMakeVisible (s);
    };
    setup (speed, 0.1, 4.0, 0.01, 1.0, " x");
    setup (beats, 0.25, 256.0, 0.25, 8.0, {});
    setup (seconds, 0.05, 600.0, 0.01, 6.0, {});
    speed.setDoubleClickReturnValue (true, 1.0);
    speed.onValueChange   = settingsChanged;
    beats.onValueChange   = [this] { if (! updating) changePattern ([v = beats.getValue()] (AutomationPattern& p) { p.lengthBeats = v; }); };
    seconds.onValueChange = [this] { if (! updating) changePattern ([v = seconds.getValue()] (AutomationPattern& p) { p.lengthSeconds = v; }); };

    interpolation.addItemList ({ "Linear", "Smooth", "Cubic" }, 1);
    interpolation.onChange = settingsChanged;
    addAndMakeVisible (interpolation);
    for (auto* t : { &hint, &speedLabel, &beatsLabel, &secondsLabel, &shapeLabel }) addAndMakeVisible (t);

    setDrawMode (true);
    reload();
}

void AutomationPage::setDrawMode (bool draw)
{
    canvas.drawMode = draw;
    drawButton.setToggleState (draw, juce::dontSendNotification);
    editButton.setToggleState (! draw, juce::dontSendNotification);
    hint.setText (draw ? "Drag on the canvas to draw a new pattern."
                       : "Drag a point to move it. Double-click the curve to add one, right-click a point to delete it.", juce::dontSendNotification);
    canvas.repaint();
}

void AutomationPage::changePattern (const std::function<void (AutomationPattern&)>& fn)
{
    {
        const juce::ScopedLock sl (core.lock);
        if (auto* p = core.automation.current()) fn (*p);
    }
    refreshPattern();
}

void AutomationPage::refreshPattern()
{
    {
        const juce::ScopedLock sl (core.lock);
        const auto* p = core.automation.current();
        canvas.pattern = p != nullptr ? std::optional (*p) : std::nullopt;
        canvas.interpolation = core.automation.settings.interpolation;
    }
    canvas.repaint();
}

void AutomationPage::reload()
{
    const juce::ScopedValueSetter<bool> guard (updating, true);
    refreshPattern();
    int selected;
    {
        const juce::ScopedLock sl (core.lock);
        const auto& a = core.automation;
        names.clear();
        for (const auto& p : a.patterns) names.add (p.name);
        selected = a.getSelected();
        const auto& s = a.settings;
        const auto quiet = juce::dontSendNotification;
        loop.setToggleState (s.loop, quiet);
        sync.setToggleState (s.syncToTempo, quiet);
        touch.setToggleState (s.sendTouch, quiet);
        follow.setToggleState (s.followTransport, quiet);
        speed.setValue (s.speed, quiet);
        interpolation.setSelectedId ((int) s.interpolation + 1, quiet);
    }
    if (canvas.pattern)
    {
        beats.setValue (canvas.pattern->lengthBeats, juce::dontSendNotification);
        seconds.setValue (canvas.pattern->lengthSeconds, juce::dontSendNotification);
    }
    list.updateContent();
    if (selected >= 0) list.selectRow (selected); else list.deselectAllRows();
    list.repaint();

    const bool any = canvas.pattern.has_value();
    emptyList.setVisible (! any);
    for (auto* b : { &closeButton, &play, &pause, &rename, &duplicate, &remove, &exporter }) b->setEnabled (any);
    beats.setEnabled (any);
    seconds.setEnabled (any);
}

void AutomationPage::update()
{
    State state;
    size_t count;
    int selected;
    std::optional<juce::Point<float>> head;
    bool synced;
    {
        const juce::ScopedLock sl (core.lock);
        const auto& a = core.automation;
        state = a.getState();
        count = a.patterns.size();
        selected = a.getSelected();
        synced = a.settings.syncToTempo;
        if (canvas.pattern && (state == State::playing || state == State::paused))
            if (const auto s = canvas.pattern->evaluate (a.getPosition(), a.settings.interpolation))
                head = juce::Point<float> { s->x, s->y };
    }
    if ((int) count != names.size() || selected != list.getSelectedRow()) reload();

    if (head != canvas.playhead) { canvas.playhead = head; canvas.repaint(); }
    play.setToggleState (state == State::playing, juce::dontSendNotification);
    pause.setToggleState (state == State::paused, juce::dontSendNotification);
    record.setToggleState (state == State::armed || state == State::recording, juce::dontSendNotification);
    record.setButtonText (state == State::armed ? "Armed" : state == State::recording ? "Finish" : "Record");
    beatsLabel.setColour (juce::Label::textColourId, synced ? colours::text : colours::dim);
    secondsLabel.setColour (juce::Label::textColourId, synced ? colours::dim : colours::text);
}

void AutomationPage::selectedRowsChanged (int row)
{
    if (updating || row < 0) return;
    { const juce::ScopedLock sl (core.lock); core.automation.select (row); }
    reload();
}

void AutomationPage::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    if (! juce::isPositiveAndBelow (row, names.size())) return;
    if (selected)
    {
        g.setColour (colours::accent.withAlpha (0.22f));
        g.fillRoundedRectangle (juce::Rectangle<int> (w, h).toFloat().reduced (2.0f, 1.0f), 4.0f);
    }
    g.setColour (colours::text);
    g.setFont (themeFont (14.5f, selected));
    g.drawText (names[row], 10, 0, w - 20, h, juce::Justification::centredLeft);
}

void AutomationPage::renamePattern()
{
    if (! canvas.pattern) return;
    auto* w = new juce::AlertWindow ("Rename pattern", {}, juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("name", canvas.pattern->name);
    w->addButton ("Rename", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer (this), w] (int r)
    {
        const auto name = w->getTextEditorContents ("name").trim().substring (0, 64);
        if (r == 1 && safe != nullptr && name.isNotEmpty())
        {
            safe->changePattern ([name] (AutomationPattern& p) { p.name = name; });
            safe->reload();
        }
    }), true);
}

void AutomationPage::importPattern()
{
    chooser = std::make_unique<juce::FileChooser> ("Import a pattern", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.kp3path");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [safe = juce::Component::SafePointer (this)] (const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (safe == nullptr || f == juce::File()) return;
            const auto p = AutomationPattern::fromVar (juce::JSON::parse (f));
            if (p.points.empty())
            {
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Import failed", f.getFileName() + " does not contain an XY pattern.");
                return;
            }
            { const juce::ScopedLock sl (safe->core.lock); safe->core.automation.add (p); }
            safe->reload();
        });
}

void AutomationPage::exportPattern()
{
    if (! canvas.pattern) return;
    chooser = std::make_unique<juce::FileChooser> ("Export the pattern", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                                                       .getChildFile (juce::File::createLegalFileName (canvas.pattern->name) + ".kp3path"), "*.kp3path");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting | juce::FileBrowserComponent::canSelectFiles,
        [data = canvas.pattern->toVar()] (const juce::FileChooser& fc)
        {
            if (const auto f = fc.getResult(); f != juce::File())
                if (const auto r = writeJson (f.withFileExtension ("kp3path"), data); r.failed())
                    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Export failed", r.getErrorMessage());
        });
}

void AutomationPage::paint (juce::Graphics& g)
{
    drawPanel (g, libraryPanel, "Library");
    drawPanel (g, settingsPanel, "Playback");
}

void AutomationPage::resized()
{
    constexpr int gap = 12;
    auto area = getLocalBounds().reduced (gap);
    auto side = area.removeFromRight (300);
    area.removeFromRight (gap);

    auto tools = area.removeFromTop (34);
    for (auto [b, w] : { std::pair { &drawButton, 70 }, { &editButton, 100 }, { &closeButton, 96 } })
    {
        b->setBounds (tools.removeFromLeft (w));
        tools.removeFromLeft (6);
    }
    for (auto [b, w] : { std::pair { &record, 80 }, { &stop, 64 }, { &pause, 68 }, { &play, 64 } })
    {
        b->setBounds (tools.removeFromRight (w));
        tools.removeFromRight (6);
    }
    area.removeFromTop (8);
    hint.setBounds (area.removeFromBottom (22));
    area.removeFromBottom (4);
    canvas.setBounds (area);

    settingsPanel = side.removeFromBottom (364);
    side.removeFromBottom (gap);
    libraryPanel = side;

    auto l = libraryPanel.withTrimmedTop (panelTitleHeight + 2).reduced (10, 0).withTrimmedBottom (10);
    const auto buttons = [&l] (std::initializer_list<juce::Component*> row)
    {
        auto r = l.removeFromBottom (30);
        l.removeFromBottom (6);
        const auto w = r.getWidth() / (int) row.size();
        for (auto* b : row) b->setBounds (r.removeFromLeft (w).reduced (2, 0));
    };
    buttons ({ &import, &exporter });
    buttons ({ &rename, &duplicate, &remove });
    list.setBounds (l);
    emptyList.setBounds (l.reduced (8, 10));

    auto s = settingsPanel.withTrimmedTop (panelTitleHeight + 2).reduced (12, 0).withTrimmedBottom (8);
    for (auto* t : { &loop, &sync, &touch, &follow }) t->setBounds (s.removeFromTop (29));
    s.removeFromTop (4);
    for (auto [t, c] : { std::pair<Text*, juce::Component*> { &speedLabel, &speed }, { &beatsLabel, &beats }, { &secondsLabel, &seconds } })
    {
        t->setBounds (s.removeFromTop (18));
        c->setBounds (s.removeFromTop (29));
    }
    s.removeFromTop (6);
    auto last = s.removeFromTop (28);
    shapeLabel.setBounds (last.removeFromLeft (96));
    interpolation.setBounds (last);
}
}
