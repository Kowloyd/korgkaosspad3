#pragma once
#include "PluginProcessor.h"
#include "../GUI/MainComponent.h"

namespace kp3
{
class PluginEditor final : public juce::AudioProcessorEditor
{
public:
    explicit PluginEditor (PluginProcessor& p) : AudioProcessorEditor (p), core (p.getCore()), main (p.getCore())
    {
        addAndMakeVisible (main);
        main.onScaleChanged = [this] { applyScale(); };
        setResizable (true, true);
        applyScale();
    }

    void resized() override { main.setBounds (getLocalBounds()); }

private:
    void applyScale()
    {
        using M = gui::MainComponent;
        const auto s = core.uiScale;
        setResizeLimits (juce::roundToInt (M::minWidth * s), juce::roundToInt (M::minHeight * s), 8192, 8192);
        setSize (juce::roundToInt (M::designWidth * s), juce::roundToInt (M::designHeight * s));
    }

    ApplicationCore& core;
    gui::MainComponent main;
};
}
