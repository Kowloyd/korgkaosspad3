#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <iostream>

int main()
{
    juce::ScopedJuceInitialiser_GUI juce;
    struct Runner final : juce::UnitTestRunner { void logMessage (const juce::String& m) override { std::cout << m << std::endl; } } runner;
    runner.setAssertOnFailure (false);
    runner.runTestsInCategory ("KP3");

    int passes = 0, failures = 0;
    for (int i = 0; i < runner.getNumResults(); ++i)
    {
        passes += runner.getResult (i)->passes;
        failures += runner.getResult (i)->failures;
    }
    std::cout << "\nChecks passed: " << passes << ", failed: " << failures << std::endl;
    return failures > 0 || passes == 0 ? 1 : 0;
}
