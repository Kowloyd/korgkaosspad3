#pragma once
#include "../MIDI/MidiOutputEngine.h"
#include <juce_audio_devices/juce_audio_devices.h>

namespace kp3
{
struct PortInfo
{
    juce::String id, name;
    bool operator== (const PortInfo&) const = default;
};

/** Access to MIDI ports. Injected so that tests can run without any hardware. */
struct IMidiBackend
{
    using InputCallback = std::function<void (const juce::MidiMessage&, double timeMs)>;

    /** Destroying the object closes the port; no callback may run afterwards. */
    struct InputPort { virtual ~InputPort() = default; };

    virtual ~IMidiBackend() = default;
    virtual std::vector<PortInfo> listInputs() = 0;
    virtual std::vector<PortInfo> listOutputs() = 0;
    virtual std::unique_ptr<InputPort> openInput (const juce::String& id, InputCallback) = 0;
    virtual std::shared_ptr<IMidiSink> openOutput (const juce::String& id) = 0;
};

/** CoreMIDI / Windows MIDI / ALSA through JUCE. */
class JuceMidiBackend final : public IMidiBackend
{
public:
    std::vector<PortInfo> listInputs() override   { return convert (juce::MidiInput::getAvailableDevices()); }
    std::vector<PortInfo> listOutputs() override  { return convert (juce::MidiOutput::getAvailableDevices()); }

    std::unique_ptr<InputPort> openInput (const juce::String& id, InputCallback cb) override
    {
        auto port = std::make_unique<Input> (std::move (cb));
        port->device = juce::MidiInput::openDevice (id, port.get());
        if (port->device == nullptr)
            return {};
        port->device->start();
        return port;
    }

    std::shared_ptr<IMidiSink> openOutput (const juce::String& id) override
    {
        auto sink = std::make_shared<Output>();
        sink->device = juce::MidiOutput::openDevice (id);
        return sink->device != nullptr ? sink : nullptr;
    }

private:
    static std::vector<PortInfo> convert (const juce::Array<juce::MidiDeviceInfo>& list)
    {
        std::vector<PortInfo> r;
        for (const auto& d : list) r.push_back ({ d.identifier, d.name });
        return r;
    }

    struct Input final : InputPort, juce::MidiInputCallback
    {
        explicit Input (InputCallback c) : callback (std::move (c)) {}
        ~Input() override { if (device != nullptr) device->stop(); device.reset(); }
        void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& m) override
        {
            // JUCE stamps messages in seconds on the same clock as getMillisecondCounterHiRes().
            callback (m, m.getTimeStamp() > 0 ? m.getTimeStamp() * 1000.0 : juce::Time::getMillisecondCounterHiRes());
        }
        InputCallback callback;
        std::unique_ptr<juce::MidiInput> device;
    };

    struct Output final : IMidiSink
    {
        void send (const juce::MidiMessage& m) override { device->sendMessageNow (m); }
        std::unique_ptr<juce::MidiOutput> device;
    };
};
}
