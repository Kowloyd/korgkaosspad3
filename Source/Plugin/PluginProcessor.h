#pragma once
#include "../Core/ApplicationCore.h"
#include <juce_audio_processors/juce_audio_processors.h>

namespace kp3
{
/** Thin wrapper: every feature lives in ApplicationCore. Also offers the KP3 controls
    as host parameters, so they can be automated like any other plug-in. */
class PluginProcessor final : public juce::AudioProcessor, private juce::Timer
{
public:
    PluginProcessor();
    ~PluginProcessor() override;

    const juce::String getName() const override                         { return JucePlugin_Name; }
    bool acceptsMidi() const override                                   { return true; }
    bool producesMidi() const override                                  { return true; }
    bool isMidiEffect() const override                                  { return JucePlugin_IsMidiEffect; }
    double getTailLengthSeconds() const override                        { return 0; }

    int getNumPrograms() override                                       { return 1; }
    int getCurrentProgram() override                                    { return 0; }
    void setCurrentProgram (int) override                               {}
    const juce::String getProgramName (int) override                    { return "Current"; }
    void changeProgramName (int, const juce::String&) override          {}

    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void prepareToPlay (double, int) override                           {}
    void releaseResources() override                                    {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlock (juce::AudioBuffer<double>&, juce::MidiBuffer&) override;
    bool supportsDoublePrecisionProcessing() const override             { return true; }

    bool hasEditor() const override                                     { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    ApplicationCore& getCore()                                          { return *core; }

private:
    class HostParameter;
    static BusesProperties buses();
    void handleMidi (juce::MidiBuffer&) noexcept;
    void timerCallback() override;

    std::unique_ptr<ApplicationCore> core;
    std::vector<HostParameter*> hostParameters;     // owned by AudioProcessor
    int servicePhase = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginProcessor)
};
}
