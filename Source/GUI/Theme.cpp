#include "Theme.h"

namespace kp3::gui
{
Theme::Theme()
{
    using namespace colours;
    setColour (juce::ResizableWindow::backgroundColourId, background);
    setColour (juce::DocumentWindow::textColourId, text);
    setColour (juce::Label::textColourId, text);
    setColour (juce::TextButton::buttonColourId, raised);
    setColour (juce::TextButton::buttonOnColourId, accent);
    setColour (juce::TextButton::textColourOffId, text);
    setColour (juce::TextButton::textColourOnId, background);
    setColour (juce::ComboBox::backgroundColourId, raised);
    setColour (juce::ComboBox::textColourId, text);
    setColour (juce::ComboBox::outlineColourId, line);
    setColour (juce::ComboBox::arrowColourId, dim);
    setColour (juce::PopupMenu::backgroundColourId, raised);
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, accent);
    setColour (juce::PopupMenu::highlightedTextColourId, background);
    setColour (juce::TextEditor::backgroundColourId, background);
    setColour (juce::TextEditor::textColourId, text);
    setColour (juce::TextEditor::outlineColourId, line);
    setColour (juce::TextEditor::focusedOutlineColourId, accent);
    setColour (juce::TextEditor::highlightColourId, accent.withAlpha (0.35f));
    setColour (juce::CaretComponent::caretColourId, accent);
    setColour (juce::Slider::textBoxTextColourId, text);
    setColour (juce::Slider::textBoxBackgroundColourId, background);
    setColour (juce::Slider::textBoxOutlineColourId, line);
    setColour (juce::ToggleButton::textColourId, text);
    setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::ScrollBar::thumbColourId, line.brighter (0.2f));
    setColour (juce::AlertWindow::backgroundColourId, panel);
    setColour (juce::AlertWindow::textColourId, text);
    setColour (juce::AlertWindow::outlineColourId, line);
    setColour (juce::TooltipWindow::backgroundColourId, raised);
    setColour (juce::TooltipWindow::textColourId, text);
    setColour (juce::TooltipWindow::outlineColourId, line);
}

void Theme::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    const auto size = (float) juce::jmin (w, h);
    const auto c = juce::Rectangle<int> (x, y, w, h).toFloat().getCentre();
    const auto radius = size * 0.5f - 6.0f;
    const auto angle = a0 + pos * (a1 - a0);
    const auto width = juce::jmax (4.0f, size * 0.045f);
    const juce::PathStrokeType stroke (width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

    juce::Path track, value;
    track.addCentredArc (c.x, c.y, radius, radius, 0, a0, a1, true);
    g.setColour (colours::background);
    g.strokePath (track, stroke);
    if (pos > 0.001f)
    {
        value.addCentredArc (c.x, c.y, radius, radius, 0, a0, angle, true);
        g.setColour (s.isEnabled() ? colours::accent : colours::line);
        g.strokePath (value, stroke);
    }

    const auto r = radius - width * 1.8f;
    const auto body = juce::Rectangle<float> (r * 2, r * 2).withCentre (c);
    g.setGradientFill ({ juce::Colour (0xff4a5058), c.x, body.getY(), juce::Colour (0xff23262b), c.x, body.getBottom(), false });
    g.fillEllipse (body);
    g.setColour (juce::Colour (0xff0e1012));
    g.drawEllipse (body, 1.5f);
    g.setGradientFill ({ juce::Colour (0xff2c3036), c.x, body.getY(), juce::Colour (0xff383d44), c.x, body.getBottom(), false });
    g.fillEllipse (body.reduced (r * 0.13f));

    juce::Path pointer;
    pointer.addRoundedRectangle (-2.0f, -r * 0.82f, 4.0f, r * 0.34f, 2.0f);
    g.setColour (colours::text);
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (c));
}

void Theme::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float lo, float hi,
                              juce::Slider::SliderStyle style, juce::Slider& s)
{
    const auto area = juce::Rectangle<int> (x, y, w, h).toFloat();

    if (style == juce::Slider::LinearVertical)
    {
        const auto track = area.withSizeKeepingCentre (6.0f, area.getHeight());
        g.setColour (colours::background);
        g.fillRoundedRectangle (track, 3.0f);
        for (int i = 0; i <= 10; ++i)
        {
            const auto ty = area.getY() + area.getHeight() * (float) i / 10.0f;
            const auto len = i % 5 == 0 ? 11.0f : 6.0f;
            g.setColour (i % 5 == 0 ? colours::dim : colours::line);
            g.fillRect (track.getX() - 22.0f - len, ty, len, 1.0f);
            g.fillRect (track.getRight() + 22.0f, ty, len, 1.0f);
        }
        g.setColour (colours::accent);
        g.fillRoundedRectangle (track.withTop (pos), 3.0f);

        const auto cap = juce::Rectangle<float> (38.0f, 24.0f).withCentre ({ area.getCentreX(), pos });
        g.setGradientFill ({ juce::Colour (0xff59606a), cap.getX(), cap.getY(), juce::Colour (0xff2a2e34), cap.getX(), cap.getBottom(), false });
        g.fillRoundedRectangle (cap, 4.0f);
        g.setColour (juce::Colour (0xff0e1012));
        g.drawRoundedRectangle (cap, 4.0f, 1.0f);
        g.setColour (colours::text);
        g.fillRect (cap.withSizeKeepingCentre (28.0f, 2.0f));
        return;
    }

    if (style == juce::Slider::LinearHorizontal)
    {
        const auto track = area.withSizeKeepingCentre (area.getWidth(), 4.0f);
        g.setColour (colours::background);
        g.fillRoundedRectangle (track, 2.0f);
        g.setColour (s.isEnabled() ? colours::accent : colours::line);
        g.fillRoundedRectangle (track.withRight (pos), 2.0f);
        g.setColour (s.isEnabled() ? colours::text : colours::dim);
        g.fillEllipse (juce::Rectangle<float> (14.0f, 14.0f).withCentre ({ pos, area.getCentreY() }));
        return;
    }

    LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, pos, lo, hi, style, s);
}

void Theme::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = b.getToggleState();
    auto c = on ? b.findColour (juce::TextButton::buttonOnColourId) : b.findColour (juce::TextButton::buttonColourId);
    if (! b.isEnabled())  c = c.withMultipliedAlpha (0.4f);
    else if (down)        c = c.darker (0.25f);
    else if (over)        c = c.brighter (0.12f);
    g.setColour (c);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (on ? c.brighter (0.3f) : colours::line);
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
}

void Theme::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool)
{
    auto r = b.getLocalBounds().toFloat();
    const auto box = r.removeFromLeft (34.0f).withSizeKeepingCentre (32.0f, 18.0f);
    const bool on = b.getToggleState();
    const auto alpha = b.isEnabled() ? 1.0f : 0.4f;
    g.setColour ((on ? colours::accent : over ? colours::line : colours::raised).withMultipliedAlpha (alpha));
    g.fillRoundedRectangle (box, 9.0f);
    g.setColour (colours::line.withMultipliedAlpha (alpha));
    g.drawRoundedRectangle (box, 9.0f, 1.0f);
    g.setColour ((on ? colours::background : colours::dim).withMultipliedAlpha (alpha));
    g.fillEllipse (juce::Rectangle<float> (12.0f, 12.0f).withCentre ({ on ? box.getRight() - 9.0f : box.getX() + 9.0f, box.getCentreY() }));
    g.setColour (colours::text.withMultipliedAlpha (alpha));
    g.setFont (themeFont (13.5f));
    g.drawFittedText (b.getButtonText(), r.withTrimmedLeft (8.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.85f);
}

void Theme::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    const auto r = juce::Rectangle<int> (w, h).toFloat().reduced (0.5f);
    g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (box.hasKeyboardFocus (true) ? colours::accent : colours::line);
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
    juce::Path arrow;
    const auto cx = (float) w - 14.0f, cy = (float) h * 0.5f;
    arrow.startNewSubPath (cx - 4, cy - 2);
    arrow.lineTo (cx, cy + 2.5f);
    arrow.lineTo (cx + 4, cy - 2);
    g.setColour (colours::dim);
    g.strokePath (arrow, juce::PathStrokeType (1.6f));
}

void drawPanel (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& title)
{
    const auto r = area.toFloat().reduced (0.5f);
    g.setColour (colours::panel);
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (colours::line.withAlpha (0.7f));
    g.drawRoundedRectangle (r, 8.0f, 1.0f);
    if (title.isNotEmpty())
    {
        g.setColour (colours::text);
        g.setFont (themeFont (14.5f, true));
        g.drawText (title, area.reduced (14, 0).removeFromTop (panelTitleHeight + 4), juce::Justification::centredLeft);
    }
}
}
