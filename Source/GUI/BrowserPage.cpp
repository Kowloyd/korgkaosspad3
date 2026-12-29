#include "BrowserPage.h"

namespace kp3::gui
{
static constexpr int starWidth = 44;

BrowserPage::BrowserPage (ApplicationCore& c) : Page (c)
{
    search.setTextToShowWhenEmpty ("Search by name, code or parameter", colours::dim);
    search.setFont (themeFont (15.0f));
    search.setIndents (10, 8);
    search.onTextChange = [this] { refresh(); };
    search.onEscapeKey = [this] { search.clear(); refresh(); };
    addAndMakeVisible (search);

    using V = ProgramManager::View;
    all.onClick        = [this] { setView (V::all); };
    favourites.onClick = [this] { setView (V::favourites); };
    recent.onClick     = [this] { setView (V::recent); };
    for (auto* b : { &all, &favourites, &recent }) addAndMakeVisible (b);

    auto names = core.programs.categories();
    names.insert (0, {});
    for (const auto& n : names)
    {
        auto b = std::make_unique<LitButton> (n.isEmpty() ? juce::String ("All categories") : n);
        b->onClick = [this, n] { category = n; refresh(); };
        b->getProperties().set ("category", n);
        addAndMakeVisible (*b);
        categories.push_back (std::move (b));
    }

    list.setRowHeight (40);
    list.setTitle ("Effect programs");
    addAndMakeVisible (list);
    addAndMakeVisible (count);
    empty.setJustificationType (juce::Justification::centred);
    addChildComponent (empty);
    refresh();
}

void BrowserPage::setView (ProgramManager::View v)
{
    view = v;
    refresh();
}

void BrowserPage::refresh()
{
    using V = ProgramManager::View;
    shown = core.programs.search (search.getText(), category, view);
    all.setToggleState (view == V::all, juce::dontSendNotification);
    favourites.setToggleState (view == V::favourites, juce::dontSendNotification);
    recent.setToggleState (view == V::recent, juce::dontSendNotification);
    for (auto& b : categories)
        b->setToggleState (b->getProperties()["category"].toString() == category, juce::dontSendNotification);
    list.updateContent();
    list.repaint();
    count.setText (juce::String (shown.size()) + (shown.size() == 1 ? " program" : " programs"), juce::dontSendNotification);
    empty.setVisible (shown.empty());
    empty.setText (view == V::favourites && search.isEmpty() ? "No favourites here yet. Click the star next to a program to add it."
                 : view == V::recent && search.isEmpty() ? "Programs you select will be listed here."
                 : "Nothing matches. Clear the search or choose another category.", juce::dontSendNotification);
}

void BrowserPage::update()
{
    const auto now = core.params.isKnown (ControlId::program) ? core.getProgram() : -1;
    if (now != current)
    {
        current = now;
        list.repaint();
    }
}

void BrowserPage::select (int row)
{
    if (juce::isPositiveAndBelow (row, (int) shown.size()))
        core.selectProgram (shown[(size_t) row]);
}

void BrowserPage::listBoxItemClicked (int row, const juce::MouseEvent& e)
{
    if (! juce::isPositiveAndBelow (row, (int) shown.size()))
        return;
    if (e.x < starWidth)
    {
        core.programs.toggleFavourite (shown[(size_t) row]);
        if (view == ProgramManager::View::favourites) refresh(); else list.repaintRow (row);
    }
    else
    {
        select (row);
    }
}

void BrowserPage::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    if (! juce::isPositiveAndBelow (row, (int) shown.size()))
        return;
    const auto* p = core.programs.find (shown[(size_t) row]);
    if (p == nullptr) return;

    const bool active = p->number == current;
    auto r = juce::Rectangle<int> (w, h);
    if (active)         { g.setColour (colours::accent.withAlpha (0.20f)); g.fillRect (r); }
    else if (selected)  { g.setColour (colours::raised); g.fillRect (r); }
    g.setColour (colours::line.withAlpha (0.4f));
    g.fillRect (0, h - 1, w, 1);

    juce::Path star;
    star.addStar (r.removeFromLeft (starWidth).toFloat().getCentre(), 5, 4.0f, 9.0f);
    const bool fav = core.programs.isFavourite (p->number);
    g.setColour (fav ? colours::warning : colours::dim.withAlpha (0.6f));
    if (fav) g.fillPath (star); else g.strokePath (star, juce::PathStrokeType (1.2f));

    g.setFont (themeFont (13.0f));
    g.setColour (colours::dim);
    g.drawText (juce::String (p->number), r.removeFromLeft (36), juce::Justification::centredLeft);
    g.setFont (themeFont (15.0f, true));
    g.setColour (colours::accent);
    g.drawText (p->code, r.removeFromLeft (70), juce::Justification::centredLeft);
    g.setColour (colours::text);
    r.removeFromRight (10);
    const auto cat = r.removeFromRight (90);
    const auto axes = w > 760 ? r.removeFromRight (r.getWidth() * 54 / 100) : juce::Rectangle<int>();
    g.drawText (p->name, r, juce::Justification::centredLeft);
    g.setFont (themeFont (12.5f));
    g.setColour (colours::dim);
    if (! axes.isEmpty())
        g.drawText ("X " + p->xAxis + "   /   Y " + p->yAxis, axes.withTrimmedRight (10), juce::Justification::centredLeft);
    g.drawText (p->category, cat, juce::Justification::centredRight);
}

void BrowserPage::paint (juce::Graphics& g)
{
    drawPanel (g, sidePanel, "Category");
    drawPanel (g, listPanel);
}

void BrowserPage::resized()
{
    constexpr int gap = 12;
    auto area = getLocalBounds().reduced (gap);
    auto top = area.removeFromTop (36);
    area.removeFromTop (gap);

    recent.setBounds (top.removeFromRight (90));
    top.removeFromRight (6);
    favourites.setBounds (top.removeFromRight (104));
    top.removeFromRight (6);
    all.setBounds (top.removeFromRight (60));
    top.removeFromRight (gap);
    count.setBounds (top.removeFromRight (100));
    search.setBounds (top.withTrimmedRight (gap));

    sidePanel = area.removeFromLeft (168);
    area.removeFromLeft (gap);
    listPanel = area;
    list.setBounds (area.reduced (4, 6));
    empty.setBounds (area.reduced (20));

    auto s = sidePanel.withTrimmedTop (panelTitleHeight + 4).reduced (10, 0).withTrimmedBottom (8);
    const auto rowHeight = juce::jmin (36, s.getHeight() / juce::jmax (1, (int) categories.size()));
    for (auto& b : categories)
        b->setBounds (s.removeFromTop (rowHeight).reduced (0, 2));
}
}
