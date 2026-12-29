#include "XYPadComponent.h"

namespace kp3::gui
{
XYPadEngine::Point XYPadComponent::toScreenUnits (juce::Point<float> p) const
{
    const auto a = area();
    return { sanitise ((p.x - a.getX()) / a.getWidth()), sanitise (1.0f - (p.y - a.getY()) / a.getHeight()) };
}

void XYPadComponent::mouseDown (const juce::MouseEvent& e)
{
    if (activeSource >= 0)
        return;                                         // the KP3 pad reports one finger
    activeSource = e.source.getIndex();
    core.pad.touch (toScreenUnits (e.position), settings);
}

void XYPadComponent::mouseDrag (const juce::MouseEvent& e)
{
    if (e.source.getIndex() == activeSource)
        core.pad.drag (toScreenUnits (e.position), settings);
}

void XYPadComponent::mouseUp (const juce::MouseEvent& e)
{
    if (e.source.getIndex() != activeSource)
        return;
    activeSource = -1;
    core.pad.release (settings);
}

void XYPadComponent::update()
{
    {
        const juce::ScopedLock sl (core.lock);
        settings = core.pad.settings;
    }

    const XYPadEngine::Point value { core.params.get (ControlId::padX), core.params.get (ControlId::padY) };
    const auto screen = XYPadEngine::toScreen (value, settings);
    const bool touch = core.params.isOn (ControlId::padTouch);
    const bool hw = core.params.originOf (ControlId::padX) == Origin::hardware;
    const auto mx = toMidi7 (value.x), my = toMidi7 (value.y);

    const bool moved = screen != cursor;
    if (moved && touch)
    {
        trail.push_back (screen);
        if (trail.size() > 40) trail.pop_front();
        fade = 0;
    }
    else if (! trail.empty() && ++fade > 1)
    {
        trail.pop_front();
    }

    if (moved || touch != touching || hw != fromHardware || mx != midiX || my != midiY || ! trail.empty() || fade > 0)
    {
        if (trail.empty()) fade = 0;
        cursor = screen;
        touching = touch;
        fromHardware = hw;
        midiX = mx;
        midiY = my;
        repaint();
    }
}

void XYPadComponent::paint (juce::Graphics& g)
{
    const auto outer = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (juce::Colour (0xff0c0e10));
    g.fillRoundedRectangle (outer, 10.0f);
    g.setColour (touching ? colours::accent : colours::line);
    g.drawRoundedRectangle (outer.reduced (0.5f), 10.0f, touching ? 2.0f : 1.0f);

    const auto a = area();
    const auto at = [&a] (XYPadEngine::Point p) { return juce::Point<float> (a.getX() + p.x * a.getWidth(), a.getBottom() - p.y * a.getHeight()); };
    const auto c = at (cursor);

    // 8 x 8 cells, lit around the finger
    constexpr int cells = 8;
    const auto cw = a.getWidth() / cells, ch = a.getHeight() / cells;
    for (int y = 0; y < cells; ++y)
        for (int x = 0; x < cells; ++x)
        {
            const juce::Rectangle<float> cell (a.getX() + (float) x * cw, a.getY() + (float) y * ch, cw, ch);
            const auto d = cell.getCentre().getDistanceFrom (c) / juce::jmax (cw, ch);
            const auto glow = touching ? juce::jmax (0.0f, 1.0f - d / 2.6f) : 0.0f;
            g.setColour (juce::Colour (0xff1b1f23).interpolatedWith (colours::accent, glow * glow * 0.55f));
            g.fillRoundedRectangle (cell.reduced (2.0f), 3.0f);
        }

    if (settings.minX > 0 || settings.maxX < 1 || settings.minY > 0 || settings.maxY < 1)
    {
        g.setColour (colours::warning.withAlpha (0.6f));
        g.drawRect (juce::Rectangle<float> (at ({ settings.minX, settings.maxY }), at ({ settings.maxX, settings.minY })), 1.0f);
    }

    for (size_t i = 1; i < trail.size(); ++i)
    {
        g.setColour (colours::accent.withAlpha (0.65f * (float) i / (float) trail.size()));
        g.drawLine ({ at (trail[i - 1]), at (trail[i]) }, 1.0f + 3.0f * (float) i / (float) trail.size());
    }

    g.setColour (colours::text.withAlpha (touching ? 0.35f : 0.18f));
    g.drawHorizontalLine (juce::roundToInt (c.y), a.getX(), a.getRight());
    g.drawVerticalLine (juce::roundToInt (c.x), a.getY(), a.getBottom());

    const auto r = touching ? 15.0f : 11.0f;
    g.setColour (touching ? colours::accent : colours::background);
    g.fillEllipse (juce::Rectangle<float> (r * 2, r * 2).withCentre (c));
    g.setColour (touching ? colours::text : colours::accent);
    g.drawEllipse (juce::Rectangle<float> (r * 2, r * 2).withCentre (c), 2.5f);

    // numeric read-out keeps out of the cursor's way
    const bool top = cursor.y < 0.5f;
    auto box = juce::Rectangle<float> (a.getX() + 10, top ? a.getY() + 10 : a.getBottom() - 44, 188, 34);
    g.setColour (juce::Colour (0xe0101214));
    g.fillRoundedRectangle (box, 5.0f);
    g.setColour (colours::text);
    g.setFont (themeFont (18.0f, true));
    g.drawText ("X " + juce::String (midiX), box.withWidth (64).withTrimmedLeft (10), juce::Justification::centredLeft);
    g.drawText ("Y " + juce::String (midiY), box.withTrimmedLeft (68).withWidth (56), juce::Justification::centredLeft);
    g.setFont (themeFont (11.5f, true));
    g.setColour (fromHardware ? colours::good : colours::dim);
    g.drawText (fromHardware ? "FROM KP3" : "SCREEN", box.withTrimmedLeft (122).withTrimmedRight (6), juce::Justification::centredRight);
}
}
