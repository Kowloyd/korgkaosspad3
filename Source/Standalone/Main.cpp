#include "../GUI/MainComponent.h"
#include <BinaryData.h>

namespace kp3
{
class StandaloneApplication final : public juce::JUCEApplication, private juce::Timer
{
public:
    const juce::String getApplicationName() override     { return "KP3 Control Center"; }
    const juce::String getApplicationVersion() override  { return JUCE_APPLICATION_VERSION_STRING; }
    bool moreThanOneInstanceAllowed() override           { return false; }

    void initialise (const juce::String&) override
    {
        ApplicationCore::Options o;
        o.programsJson = juce::String::fromUTF8 (BinaryData::kp3_programs_json, BinaryData::kp3_programs_jsonSize);
        core = std::make_unique<ApplicationCore> (std::move (o));
        core->startEngine();
        window = std::make_unique<Window> (*core);
        startTimer (1000);
    }

    void shutdown() override                              { stopTimer(); window.reset(); core.reset(); }
    void systemRequestedQuit() override                   { quit(); }
    void anotherInstanceStarted (const juce::String&) override { if (window != nullptr) window->toFront (true); }

private:
    void timerCallback() override                         { core->service(); }

    struct Window final : juce::DocumentWindow
    {
        explicit Window (ApplicationCore& c)
            : DocumentWindow ("KP3 Control Center", gui::colours::background, DocumentWindow::allButtons), core (c)
        {
            setUsingNativeTitleBar (true);
            auto* m = new gui::MainComponent (c);
            m->onScaleChanged = [this] { applyLimits(); };
            setContentOwned (m, true);
            setResizable (true, false);
            applyLimits();
            const auto user = usableScreen();
            setSize (juce::jmin (getWidth(), user.getWidth()), juce::jmin (getHeight(), user.getHeight() - 30));
            centreWithSize (getWidth(), getHeight());
            setVisible (true);
            m->grabKeyboardFocus();
        }

        static juce::Rectangle<int> usableScreen()
        {
            const auto* screen = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();
            return screen != nullptr ? screen->userBounds.toNearestInt() : juce::Rectangle<int> (1280, 800);
        }

        void applyLimits()
        {
            // The minimum also has to fit on small screens at a large interface size.
            const auto user = usableScreen();
            setResizeLimits (juce::jmin (user.getWidth(), juce::roundToInt (gui::MainComponent::minWidth * core.uiScale)),
                             juce::jmin (user.getHeight() - 30, juce::roundToInt (gui::MainComponent::minHeight * core.uiScale)), 8192, 8192);
        }

        void closeButtonPressed() override                { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }
        ApplicationCore& core;
    };

    std::unique_ptr<ApplicationCore> core;
    std::unique_ptr<Window> window;
};
}

START_JUCE_APPLICATION (kp3::StandaloneApplication)
