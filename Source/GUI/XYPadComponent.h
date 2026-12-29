#pragma once
#include "Page.h"

namespace kp3::gui
{
/** The large touch surface. Writes to the lock-free pad engine, so MIDI never delays the GUI. */
class XYPadComponent final : public juce::Component
{
public:
    explicit XYPadComponent (ApplicationCore& c) : core (c)
    {
        setMouseCursor (juce::MouseCursor::CrosshairCursor);
        setWantsKeyboardFocus (false);
    }

    void update();
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    juce::Rectangle<float> area() const { return getLocalBounds().toFloat().reduced (10.0f); }
    XYPadEngine::Point toScreenUnits (juce::Point<float>) const;

    ApplicationCore& core;
    XYSettings settings;
    XYPadEngine::Point cursor { 0.5f, 0.5f };
    int midiX = -1, midiY = -1;
    bool touching = false, fromHardware = false;
    int activeSource = -1;
    std::deque<XYPadEngine::Point> trail;
    int fade = 0;
};
}
