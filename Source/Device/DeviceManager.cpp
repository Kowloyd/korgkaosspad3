#include "DeviceManager.h"

namespace kp3
{
const PortInfo* DeviceManager::match (const std::vector<PortInfo>& list, const PortInfo& wanted)
{
    if (wanted.name.isEmpty() && wanted.id.isEmpty())
        return nullptr;
    for (const auto& p : list) if (p.id == wanted.id) return &p;
    // Identifiers can change when the interface is plugged into another USB port.
    for (const auto& p : list) if (p.name == wanted.name) return &p;
    return nullptr;
}

void DeviceManager::refresh()
{
    inputs = backend->listInputs();
    outputs = backend->listOutputs();

    const auto* in = match (inputs, wantedIn);
    if (in == nullptr && (inState == PortState::open || inState == PortState::failed))
    {
        event ("MIDI input disconnected: " + wantedIn.name);
        setInput (nullptr, PortState::missing);
    }
    else if (in != nullptr && inState == PortState::missing)
    {
        wantedIn = *in;
        openInput();
    }

    const auto* out = match (outputs, wantedOut);
    if (out == nullptr && (outState == PortState::open || outState == PortState::failed))
    {
        event ("MIDI output disconnected: " + wantedOut.name);
        setOutput (nullptr, PortState::missing);
    }
    else if (out != nullptr && outState == PortState::missing)
    {
        wantedOut = *out;
        openOutput();
    }
}

void DeviceManager::selectInput (const PortInfo& p)
{
    wantedIn = p;
    setInput (nullptr, PortState::none);
    if (p.name.isNotEmpty() || p.id.isNotEmpty())
    {
        if (const auto* found = match (inputs, p)) { wantedIn = *found; openInput(); }
        else setInput (nullptr, PortState::missing);
    }
}

void DeviceManager::selectOutput (const PortInfo& p)
{
    wantedOut = p;
    setOutput (nullptr, PortState::none);
    if (p.name.isNotEmpty() || p.id.isNotEmpty())
    {
        if (const auto* found = match (outputs, p)) { wantedOut = *found; openOutput(); }
        else setOutput (nullptr, PortState::missing);
    }
}

void DeviceManager::closeAll()
{
    setInput (nullptr, wantedIn.name.isEmpty() ? PortState::none : PortState::missing);
    setOutput (nullptr, wantedOut.name.isEmpty() ? PortState::none : PortState::missing);
}

bool DeviceManager::autoSelect()
{
    const auto unique = [] (const std::vector<PortInfo>& list) -> const PortInfo*
    {
        const PortInfo* found = nullptr;
        for (const auto& p : list)
            if (looksLikeKp3 (p.name))
            {
                if (found != nullptr) return nullptr;       // ambiguous: the user has to choose
                found = &p;
            }
        return found;
    };

    const auto* in = unique (inputs);
    const auto* out = unique (outputs);
    if (in == nullptr || out == nullptr)
        return false;

    const auto i = *in, o = *out;
    selectInput (i);
    selectOutput (o);
    return inState == PortState::open && outState == PortState::open;
}

void DeviceManager::openInput()
{
    auto port = backend->openInput (wantedIn.id, callback);
    const bool ok = port != nullptr;
    event (ok ? "MIDI input opened: " + wantedIn.name
              : "Could not open MIDI input: " + wantedIn.name + " (is another program using it?)");
    setInput (std::move (port), ok ? PortState::open : PortState::failed);
}

void DeviceManager::openOutput()
{
    auto sink = backend->openOutput (wantedOut.id);
    const bool ok = sink != nullptr;
    event (ok ? "MIDI output opened: " + wantedOut.name
              : "Could not open MIDI output: " + wantedOut.name + " (is another program using it?)");
    setOutput (std::move (sink), ok ? PortState::open : PortState::failed);
}

void DeviceManager::setInput (std::unique_ptr<IMidiBackend::InputPort> p, PortState s)
{
    input.reset();
    input = std::move (p);
    inState = s;
    if (onConnectionChanged) onConnectionChanged();
}

void DeviceManager::setOutput (std::shared_ptr<IMidiSink> sink, PortState s)
{
    if (onOutputChanged) onOutputChanged (std::move (sink));
    outState = s;
    if (onConnectionChanged) onConnectionChanged();
}
}
