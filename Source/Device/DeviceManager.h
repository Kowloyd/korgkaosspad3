#pragma once
#include "MidiBackend.h"

namespace kp3
{
/** Finds, opens, watches and reopens MIDI ports. Message thread only. */
class DeviceManager
{
public:
    enum class PortState { none, open, missing, failed };

    DeviceManager (std::unique_ptr<IMidiBackend> b, IMidiBackend::InputCallback cb)
        : backend (std::move (b)), callback (std::move (cb)) {}

    ~DeviceManager() { input.reset(); }

    /** Called when the output changes; the receiver must release notes on the old one. */
    std::function<void (std::shared_ptr<IMidiSink>)> onOutputChanged;
    std::function<void (const juce::String&)> onEvent;
    std::function<void()> onConnectionChanged;

    /** Rescans the system: closes vanished ports and reopens wanted ones that came back. */
    void refresh();

    /** An empty port means "none". */
    void selectInput (const PortInfo&);
    void selectOutput (const PortInfo&);
    void closeAll();

    /** Selects the KP3 only when exactly one input and one output look like it. */
    bool autoSelect();

    const std::vector<PortInfo>& getInputs() const    { return inputs; }
    const std::vector<PortInfo>& getOutputs() const   { return outputs; }
    const PortInfo& getWantedInput() const            { return wantedIn; }
    const PortInfo& getWantedOutput() const           { return wantedOut; }
    PortState getInputState() const                   { return inState; }
    PortState getOutputState() const                  { return outState; }

    static bool looksLikeKp3 (const juce::String& name)
    {
        return name.containsIgnoreCase ("kp3") || name.containsIgnoreCase ("kaoss");
    }

private:
    void openInput();
    void openOutput();
    void setInput (std::unique_ptr<IMidiBackend::InputPort>, PortState);
    void setOutput (std::shared_ptr<IMidiSink>, PortState);
    void event (const juce::String& s) const          { if (onEvent) onEvent (s); }
    static const PortInfo* match (const std::vector<PortInfo>&, const PortInfo& wanted);

    std::unique_ptr<IMidiBackend> backend;
    IMidiBackend::InputCallback callback;
    std::vector<PortInfo> inputs, outputs;
    PortInfo wantedIn, wantedOut;
    PortState inState = PortState::none, outState = PortState::none;
    std::unique_ptr<IMidiBackend::InputPort> input;
};
}
