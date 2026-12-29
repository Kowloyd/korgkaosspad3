#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace kp3::gui
{
namespace colours
{
    inline const juce::Colour background { 0xff15171a }, panel { 0xff1f2226 }, raised { 0xff2b2f35 }, line { 0xff3a4047 },
                              text { 0xffe8ebee }, dim { 0xff9aa3ac }, accent { 0xff2fd0d8 }, warning { 0xfff0a43c },
                              danger { 0xffe5605a }, good { 0xff57c98a };
}

inline juce::Font themeFont (float height, bool bold = false)
{
    return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain));
}

class Theme final : public juce::LookAndFeel_V4
{
public:
    Theme();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
    void drawComboBox (juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    juce::Font getTextButtonFont (juce::TextButton&, int h) override   { return themeFont (juce::jlimit (12.0f, 15.0f, (float) h * 0.45f), true); }
    juce::Font getComboBoxFont (juce::ComboBox&) override              { return themeFont (14.0f); }
    juce::Font getPopupMenuFont() override                             { return themeFont (14.5f); }
    juce::Font getLabelFont (juce::Label& l) override                  { return l.getFont(); }
};

/** Rounded panel with an optional heading. */
void drawPanel (juce::Graphics&, juce::Rectangle<int>, const juce::String& title = {});
inline constexpr int panelTitleHeight = 30;

/** Text label with the theme's sizes. */
struct Text final : juce::Label
{
    explicit Text (const juce::String& s = {}, float size = 13.5f, juce::Colour c = colours::dim, bool bold = false)
        : juce::Label ({}, s)
    {
        setFont (themeFont (size, bold));
        setColour (juce::Label::textColourId, c);
        setBorderSize ({});
        setInterceptsMouseClicks (false, false);
        setMinimumHorizontalScale (0.8f);
    }
};

/** Button that lights up; on/off state is set from the engine, not by clicking. */
struct LitButton final : juce::TextButton
{
    explicit LitButton (const juce::String& s = {}, juce::Colour c = colours::accent) : juce::TextButton (s)
    {
        setColour (juce::TextButton::buttonOnColourId, c);
        setWantsKeyboardFocus (false);
    }
};

inline void setTextIfChanged (juce::Label& l, const juce::String& s)   { if (l.getText() != s) l.setText (s, juce::dontSendNotification); }
}
