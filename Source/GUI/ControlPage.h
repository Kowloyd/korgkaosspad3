#pragma once
#include "XYPadComponent.h"

namespace kp3::gui
{
/** Page 1: everything needed while performing. */
class ControlPage final : public Page
{
public:
    explicit ControlPage (ApplicationCore&);
    void update() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void triggerHold()                              { hold.onClick(); }

private:
    /** Button that reports press and release separately, as Note On / Note Off need. */
    struct SampleButton final : juce::Component, juce::SettableTooltipClient
    {
        std::function<void (bool down)> onPress;
        juce::String letter, note;
        bool lit = false;
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override   { if (onPress) onPress (true); }
        void mouseUp (const juce::MouseEvent&) override     { if (onPress) onPress (false); }
    };

    /** Shown during MIDI Learn: the next click chooses a control instead of operating it. */
    struct LearnOverlay final : juce::Component
    {
        explicit LearnOverlay (ControlPage& p) : page (p) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;
        ControlPage& page;
    };

    void addContinuous (juce::Slider&, ControlId);
    juce::String originText (ControlId) const;

    XYPadComponent padView;
    juce::Slider fxDepth { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox };
    juce::Slider level { juce::Slider::LinearVertical, juce::Slider::NoTextBox };
    Text fxValue { "-", 24, colours::text, true }, levelValue { "-", 24, colours::text, true };
    Text fxOrigin { {}, 11.5f }, levelOrigin { {}, 11.5f }, holdOrigin { {}, 11.5f };
    LitButton hold { "HOLD" };
    std::array<SampleButton, numSampleBanks> samples;
    std::array<LitButton, XYPadEngine::numMemorySlots> memory;
    LitButton store { "Store", colours::warning };
    Text memoryLabel { "Pad position" };

    LitButton previous { "<" }, next { ">" };
    Text programCode { "---", 34, colours::accent, true }, programName { {}, 17, colours::text, true }, programAxes { {}, 12.5f };

    LitButton play { "Play" }, stop { "Stop" }, record { "Rec", colours::danger };
    Text automationText;

    juce::Rectangle<int> programPanel, fxPanel, levelPanel, holdPanel, samplePanel, automationPanel;
    std::vector<std::pair<juce::Rectangle<int>, ControlId>> learnRegions;
    LearnOverlay learnOverlay { *this };
};
}
