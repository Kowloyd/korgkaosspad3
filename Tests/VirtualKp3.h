#pragma once
#include "../Source/Core/ApplicationCore.h"

/** A pair of fake MIDI ports. Time is driven by the test, so results are repeatable. */
struct VirtualPorts
{
    std::vector<kp3::PortInfo> inputs  { { "in-1", "KP3 MIDI" }, { "in-2", "Keyboard" } };
    std::vector<kp3::PortInfo> outputs { { "out-1", "KP3 MIDI" }, { "out-2", "Synth" } };
    std::vector<juce::MidiMessage> sent;
    kp3::IMidiBackend::InputCallback callback;
    bool inputOpen = false, thru = false, refuse = false, answersIdentity = false;
    double timeMs = 0;

    void receive (const juce::MidiMessage& m) { if (inputOpen) callback (m, timeMs); }

    int count (std::function<bool (const juce::MidiMessage&)> f) const { return (int) std::count_if (sent.begin(), sent.end(), f); }
    int countCC (int cc) const { return count ([cc] (auto& m) { return m.isControllerOfType (cc); }); }
    int lastCC (int cc) const
    {
        for (auto it = sent.rbegin(); it != sent.rend(); ++it) if (it->isControllerOfType (cc)) return it->getControllerValue();
        return -1;
    }
};

struct VirtualBackend final : kp3::IMidiBackend
{
    explicit VirtualBackend (std::shared_ptr<VirtualPorts> p) : ports (std::move (p)) {}
    std::vector<kp3::PortInfo> listInputs() override  { return ports->inputs; }
    std::vector<kp3::PortInfo> listOutputs() override { return ports->outputs; }

    std::unique_ptr<InputPort> openInput (const juce::String&, InputCallback cb) override
    {
        if (ports->refuse) return {};
        struct Port final : InputPort { explicit Port (std::shared_ptr<VirtualPorts> v) : p (std::move (v)) { p->inputOpen = true; }
                                        ~Port() override { p->inputOpen = false; } std::shared_ptr<VirtualPorts> p; };
        ports->callback = std::move (cb);
        return std::make_unique<Port> (ports);
    }

    std::shared_ptr<kp3::IMidiSink> openOutput (const juce::String&) override
    {
        if (ports->refuse) return {};
        struct Sink final : kp3::IMidiSink
        {
            explicit Sink (std::shared_ptr<VirtualPorts> v) : p (std::move (v)) {}
            void send (const juce::MidiMessage& m) override
            {
                p->sent.push_back (m);
                if (p->thru) p->receive (m);
                if (p->answersIdentity && m.isSysEx())
                {
                    const juce::uint8 reply[] { 0x7E, 0x00, 0x06, 0x02, 0x42, 0x01, 0x02, 0x03, 0x04, 0, 0, 1, 0 };
                    p->receive (juce::MidiMessage::createSysExMessage (reply, 13));
                }
            }
            std::shared_ptr<VirtualPorts> p;
        };
        return std::make_shared<Sink> (ports);
    }

    std::shared_ptr<VirtualPorts> ports;
};

/** A complete engine connected to virtual ports, with its data in a temporary folder. */
struct Rig
{
    explicit Rig (bool connect = true, bool plugin = false, juce::File existingFolder = {})
        : folder (existingFolder != juce::File() ? existingFolder
                                                 : juce::File::createTempFile ("kp3test")), ownsFolder (existingFolder == juce::File())
    {
        kp3::ApplicationCore::Options o;
        o.dataFolder = folder;
        o.isPlugin = plugin;
        o.backend = std::make_unique<VirtualBackend> (ports);
        o.programsJson = programsJson();
        core = std::make_unique<kp3::ApplicationCore> (std::move (o));
        if (connect) core->service();                   // finds the single KP3 by name
        run (5);
        ports->sent.clear();
    }

    ~Rig() { core.reset(); if (ownsFolder) folder.deleteRecursively(); }

    static juce::String programsJson();

    void run (double ms, double step = 1.0)
    {
        for (const auto end = time + ms; time < end;)
        {
            time += step;
            ports->timeMs = time;
            core->tick (time);
        }
    }

    juce::File folder;
    bool ownsFolder;
    std::shared_ptr<VirtualPorts> ports = std::make_shared<VirtualPorts>();
    std::unique_ptr<kp3::ApplicationCore> core;
    double time = 1000;
};
