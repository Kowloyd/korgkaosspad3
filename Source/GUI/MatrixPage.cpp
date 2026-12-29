#include "MatrixPage.h"

namespace kp3::gui
{
// Column positions as fractions of the table width.
static constexpr std::array<float, 12> columns { 0.0f, 0.125f, 0.22f, 0.32f, 0.405f, 0.49f, 0.575f, 0.65f, 0.72f, 0.79f, 0.86f, 0.935f };
static const std::array<const char*, 11> headings { "Control", "Type", "Channel", "Number", "Min", "Max", "Enabled", "Invert", "Receive", "Send", "Learn" };

static juce::Rectangle<int> column (juce::Rectangle<int> row, int i)
{
    const auto w = (float) row.getWidth();
    const auto x0 = juce::roundToInt (columns[(size_t) i] * w);
    const auto x1 = i + 1 < (int) columns.size() ? juce::roundToInt (columns[(size_t) i + 1] * w) : row.getWidth();
    return { row.getX() + x0, row.getY(), x1 - x0, row.getHeight() };
}

struct MatrixPage::Row final : juce::Component
{
    Row (MatrixPage& p, ControlId i) : page (p), id (i), name (info (i).name, 14.5f, colours::text, true)
    {
        addAndMakeVisible (name);

        type.addItemList ({ "CC", "Note", "Program" }, 1);
        type.setTitle (juce::String (info (id).name) + " type");
        type.onChange = [this] { push(); };
        addAndMakeVisible (type);

        channel.addItem ("Global", 1);
        for (int c = 1; c <= 16; ++c) channel.addItem (juce::String (c), c + 1);
        channel.onChange = [this] { push(); };
        addAndMakeVisible (channel);

        for (auto* s : { &number, &minimum, &maximum })
        {
            s->setRange (0, 127, 1);
            s->setSliderStyle (juce::Slider::IncDecButtons);
            s->setIncDecButtonsMode (juce::Slider::incDecButtonsDraggable_Vertical);
            s->setTextBoxStyle (juce::Slider::TextBoxLeft, false, 42, 26);
            s->onValueChange = [this] { push(); };
            addAndMakeVisible (s);
        }
        for (auto* t : { &enabled, &invert, &receive, &transmit })
        {
            t->onClick = [this] { push(); };
            t->setWantsKeyboardFocus (false);
            addAndMakeVisible (t);
        }

        learn.setTooltip ("Learn this assignment from the KP3");
        learn.onClick = [this]
        {
            const juce::ScopedLock sl (page.core.lock);
            if (page.core.learn.wantsMessages() && page.core.learn.getTarget() == id) page.core.learn.cancel();
            else page.core.learn.arm (id);
        };
        addAndMakeVisible (learn);

        reset.setTooltip ("Back to the KP3 factory assignment");
        reset.onClick = [this]
        {
            page.core.setMapping (id, MidiMapper::factoryTable()[(size_t) index (id)]);
            page.rowEdited();
        };
        addAndMakeVisible (reset);
        pull();
    }

    void pull()
    {
        {
            const juce::ScopedLock sl (page.core.lock);
            shown = page.core.mapper.get (id);
        }
        const auto quiet = juce::dontSendNotification;
        type.setSelectedId ((int) shown.type + 1, quiet);
        channel.setSelectedId (shown.channel + 1, quiet);
        number.setValue (shown.number, quiet);
        minimum.setValue (shown.minimum, quiet);
        maximum.setValue (shown.maximum, quiet);
        enabled.setToggleState (shown.enabled, quiet);
        invert.setToggleState (shown.invert, quiet);
        receive.setToggleState (shown.receive, quiet);
        transmit.setToggleState (shown.transmit, quiet);

        // Fields without effect for this type are disabled instead of silently ignored.
        const bool wholeProgram = id == ControlId::program && shown.type == MapType::programChange;
        number.setEnabled (! wholeProgram);
        invert.setEnabled (! wholeProgram);
        minimum.setEnabled (shown.type == MapType::controlChange || wholeProgram);
        maximum.setEnabled (minimum.isEnabled());
        repaint();
    }

    void push()
    {
        Mapping m;
        m.type = (MapType) (type.getSelectedId() - 1);
        m.channel = channel.getSelectedId() - 1;
        m.number = (int) number.getValue();
        m.minimum = (int) minimum.getValue();
        m.maximum = (int) maximum.getValue();
        m.enabled = enabled.getToggleState();
        m.invert = invert.getToggleState();
        m.receive = receive.getToggleState();
        m.transmit = transmit.getToggleState();
        page.core.setMapping (id, m);
        page.rowEdited();
    }

    void paint (juce::Graphics& g) override
    {
        if (conflict)
        {
            g.setColour (colours::warning.withAlpha (0.14f));
            g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (1.0f), 5.0f);
        }
        g.setColour (colours::line.withAlpha (0.4f));
        g.fillRect (0, getHeight() - 1, getWidth(), 1);
    }

    void resized() override
    {
        const auto r = getLocalBounds().withTrimmedLeft (8);
        const auto cell = [&r] (int i, int height) { const auto c = column (r, i); return c.withSizeKeepingCentre (c.getWidth() - 8, juce::jmin (height, c.getHeight() - 6)); };
        name.setBounds (cell (0, 24));
        type.setBounds (cell (1, 28));
        channel.setBounds (cell (2, 28));
        number.setBounds (cell (3, 26));
        minimum.setBounds (cell (4, 26));
        maximum.setBounds (cell (5, 26));
        enabled.setBounds (cell (6, 24));
        invert.setBounds (cell (7, 24));
        receive.setBounds (cell (8, 24));
        transmit.setBounds (cell (9, 24));
        learn.setBounds (cell (10, 28));
        reset.setBounds (cell (11, 28));
    }

    MatrixPage& page;
    const ControlId id;
    Mapping shown;
    bool conflict = false;
    Text name;
    juce::ComboBox type, channel;
    juce::Slider number, minimum, maximum;
    juce::ToggleButton enabled, invert, receive, transmit;
    LitButton learn { "Learn", colours::warning }, reset { "Reset" };
};

MatrixPage::MatrixPage (ApplicationCore& c) : Page (c)
{
    for (int ch = 1; ch <= 16; ++ch) channel.addItem ("Channel " + juce::String (ch), ch);
    channel.onChange = [this] { core.setGlobalChannel (channel.getSelectedId()); rowEdited(); };
    omni.onClick = [this] { const juce::ScopedLock sl (core.lock); core.mapper.receiveOmni = omni.getToggleState(); };
    resetAll.onClick = [this]
    {
        juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::QuestionIcon)
                                        .withTitle ("Reset all assignments?")
                                        .withMessage ("Every row goes back to the KP3 factory assignment. Save a controller preset first if you want to keep the current table.")
                                        .withButton ("Reset").withButton ("Cancel").withAssociatedComponent (this),
                                      [safe = juce::Component::SafePointer (this)] (int r)
                                      { if (r == 1 && safe != nullptr) { safe->core.resetMappings(); safe->reload(); } });
    };
    addAndMakeVisible (channelLabel);
    addAndMakeVisible (channel);
    addAndMakeVisible (omni);
    addAndMakeVisible (resetAll);
    addAndMakeVisible (warning);

    for (const auto& ci : controlTable)
    {
        rows.push_back (std::make_unique<Row> (*this, ci.id));
        addAndMakeVisible (*rows.back());
    }
    reload();
}

MatrixPage::~MatrixPage() = default;

void MatrixPage::reload()
{
    {
        const juce::ScopedLock sl (core.lock);
        channel.setSelectedId (core.mapper.getGlobalChannel(), juce::dontSendNotification);
        omni.setToggleState (core.mapper.receiveOmni, juce::dontSendNotification);
    }
    rowEdited();
}

void MatrixPage::rowEdited()
{
    juce::StringArray clashing;
    for (auto& r : rows)
    {
        r->pull();
        const juce::ScopedLock sl (core.lock);
        r->conflict = ! core.mapper.conflictsWith (r->id, r->shown).empty();
        if (r->conflict) clashing.add (info (r->id).name);
    }
    warning.setText (clashing.isEmpty() ? juce::String()
                                        : "Same assignment used by: " + clashing.joinIntoString (", ") + ". This is allowed, but they will react together.",
                     juce::dontSendNotification);
}

void MatrixPage::update()
{
    bool changed = false;
    {
        const juce::ScopedLock sl (core.lock);
        for (auto& r : rows)
        {
            r->learn.setToggleState (core.learn.isActive() && core.learn.getState() != MidiLearnEngine::State::selecting
                                         && core.learn.getTarget() == r->id, juce::dontSendNotification);
            changed = changed || ! (r->shown == core.mapper.get (r->id));
        }
        changed = changed || channel.getSelectedId() != core.mapper.getGlobalChannel();
    }
    if (changed) reload();          // MIDI Learn or a preset changed the table
}

void MatrixPage::paint (juce::Graphics& g)
{
    drawPanel (g, table);
    auto head = table.reduced (10, 0).withHeight (34).withTrimmedLeft (8);
    g.setFont (themeFont (12.5f, true));
    g.setColour (colours::dim);
    for (int i = 0; i < (int) headings.size(); ++i)
        g.drawText (headings[(size_t) i], column (head, i).reduced (4, 0), juce::Justification::centredLeft);
}

void MatrixPage::resized()
{
    constexpr int gap = 12;
    auto area = getLocalBounds().reduced (gap);
    auto top = area.removeFromTop (34);
    channelLabel.setBounds (top.removeFromLeft (142));
    channel.setBounds (top.removeFromLeft (130).reduced (0, 2));
    top.removeFromLeft (20);
    omni.setBounds (top.removeFromLeft (220));
    resetAll.setBounds (top.removeFromRight (200));
    area.removeFromTop (gap);
    warning.setBounds (area.removeFromBottom (24));
    area.removeFromBottom (4);

    const auto rowHeight = juce::jlimit (28, 46, (area.getHeight() - 42) / numControls);
    table = area.withHeight (34 + rowHeight * numControls + 8);
    auto r = table.reduced (10, 0).withTrimmedTop (34);
    for (auto& row : rows) row->setBounds (r.removeFromTop (rowHeight));
}
}
