#pragma once
#include "AutomationPage.h"
#include "BrowserPage.h"
#include "ControlPage.h"
#include "MatrixPage.h"
#include "SettingsPage.h"

namespace kp3::gui
{
/** Persistent status line above all pages. */
class StatusBar final : public juce::Component
{
public:
    explicit StatusBar (ApplicationCore& c) : core (c) {}
    void update();
    void paint (juce::Graphics&) override;

private:
    struct State
    {
        juce::String connection, program, channel, bpm, mode;
        ConnectionMonitor::Status status = ConnectionMonitor::Status::disconnected;
        bool in = false, out = false, clockWarning = false;
        bool operator== (const State&) const = default;
    };
    ApplicationCore& core;
    State state;
};

/** Root of the interface, identical in the standalone application and all plug-in formats. */
class MainComponent final : public juce::Component, private juce::Timer
{
public:
    static constexpr int designWidth = 1180, designHeight = 780, minWidth = 1000, minHeight = 700;

    explicit MainComponent (ApplicationCore&);
    ~MainComponent() override;

    void showPage (int);
    void resized() override;
    void paint (juce::Graphics&) override;
    bool keyPressed (const juce::KeyPress&) override;
    bool keyStateChanged (bool) override;
    void refreshNow()                       { timerCallback(); }

    /** The owner adapts its window limits when the user picks another interface size. */
    std::function<void()> onScaleChanged;

private:
    struct Content;
    void timerCallback() override;
    void updateBanner();

    ApplicationCore& core;
    juce::SharedResourcePointer<Theme> theme;
    std::unique_ptr<Content> content;
    juce::TooltipWindow tooltips { this, 600 };
    std::array<bool, numSampleBanks> keysDown {};
    int page = 0;
};
}
