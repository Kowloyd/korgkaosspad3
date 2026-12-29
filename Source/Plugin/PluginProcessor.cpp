#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <BinaryData.h>

namespace kp3
{
/** Host-automatable view of one control. Values set by the host are transmitted like user input. */
class PluginProcessor::HostParameter final : public juce::AudioProcessorParameterWithID
{
public:
    HostParameter (ApplicationCore& c, ControlId i)
        : AudioProcessorParameterWithID ({ info (i).key, 1 }, info (i).name), core (c), id (i), lastValue (c.params.get (i)) {}

    float getValue() const override                                     { return lastValue.load(); }
    float getDefaultValue() const override                              { return id == ControlId::padX || id == ControlId::padY ? 0.5f : 0.0f; }
    int   getNumSteps() const override                                  { return info (id).continuous ? 128 : 2; }
    bool  isDiscrete() const override                                   { return true; }
    bool  isBoolean() const override                                    { return ! info (id).continuous; }
    float getValueForText (const juce::String& t) const override        { return isBoolean() ? (t.equalsIgnoreCase ("on") ? 1.0f : 0.0f) : fromMidi7 (t.getIntValue()); }
    juce::String getText (float v, int) const override                  { return isBoolean() ? juce::String (v >= 0.5f ? "On" : "Off") : juce::String (toMidi7 (v)); }

    void setValue (float v) override                                    // any thread, including audio
    {
        v = sanitise (v);
        if (reporting.load() || toMidi7 (v) == toMidi7 (lastValue.exchange (v)))
            return;
        core.params.set (id, v, Origin::host);
    }

    /** Message thread: tells the host about changes made on screen, by automation or on the KP3. */
    void report()
    {
        const auto v = core.params.get (id);
        if (toMidi7 (v) == toMidi7 (lastValue.load()) || core.params.originOf (id) == Origin::host)
            return;
        lastValue.store (v);
        reporting.store (true);
        beginChangeGesture();                                           // lets hosts record it in touch/latch mode
        sendValueChangedMessageToListeners (v);
        endChangeGesture();
        reporting.store (false);
    }

private:
    ApplicationCore& core;
    const ControlId id;
    std::atomic<float> lastValue;
    std::atomic<bool> reporting { false };
};

juce::AudioProcessor::BusesProperties PluginProcessor::buses()
{
    // An AU MIDI Effect has no audio. Most VST3 hosts insert a plug-in only if it has audio,
    // so the VST3 passes a stereo signal through unchanged.
    if (juce::PluginHostType::getPluginLoadedAs() == wrapperType_VST3)
        return BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo()).withOutput ("Output", juce::AudioChannelSet::stereo());
    return {};
}

PluginProcessor::PluginProcessor() : AudioProcessor (buses())
{
    ApplicationCore::Options o;
    o.isPlugin = true;
    o.programsJson = juce::String::fromUTF8 (BinaryData::kp3_programs_json, BinaryData::kp3_programs_jsonSize);
    core = std::make_unique<ApplicationCore> (std::move (o));
    core->applyControllerState ({}, false);

    for (auto id : { ControlId::padX, ControlId::padY, ControlId::padTouch, ControlId::fxDepth, ControlId::level, ControlId::hold, ControlId::program })
    {
        auto* p = new HostParameter (*core, id);
        hostParameters.push_back (p);
        addParameter (p);
    }
    core->startEngine();
    startTimerHz (30);
}

PluginProcessor::~PluginProcessor() { stopTimer(); }

bool PluginProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    return in == out && (in.isDisabled() || in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
}

void PluginProcessor::handleMidi (juce::MidiBuffer& midi) noexcept
{
    double bpm = 0;
    bool playing = false;
    if (auto* head = getPlayHead())
        if (const auto pos = head->getPosition())
        {
            bpm = pos->getBpm().orFallback (0.0);
            playing = pos->getIsPlaying();
        }
    core->hostProcess (midi, bpm, playing);
}

// Audio is passed through untouched: input and output share the same buffer.
void PluginProcessor::processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer& m)  { handleMidi (m); }
void PluginProcessor::processBlock (juce::AudioBuffer<double>&, juce::MidiBuffer& m) { handleMidi (m); }

void PluginProcessor::timerCallback()
{
    for (auto* p : hostParameters) p->report();
    if (++servicePhase >= 30)
    {
        servicePhase = 0;
        core->service();
    }
}

juce::AudioProcessorEditor* PluginProcessor::createEditor() { return new PluginEditor (*this); }

void PluginProcessor::getStateInformation (juce::MemoryBlock& block)
{
    juce::MemoryOutputStream (block, false).writeText (juce::JSON::toString (core->sessionState(), true), false, false, nullptr);
}

void PluginProcessor::setStateInformation (const void* data, int size)
{
    juce::var state;
    if (juce::JSON::parse (juce::String::fromUTF8 (static_cast<const char*> (data), size), state).wasOk())
        core->applySessionState (state);
}
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new kp3::PluginProcessor(); }
