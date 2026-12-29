#include "MidiMapper.h"
#include "../Utilities/Json.h"

namespace kp3
{
MappingTable MidiMapper::factoryTable()
{
    // KP3 Owner's Manual, "Messages transmitted and received" (factory settings).
    MappingTable t;
    const auto put = [&t] (ControlId id, MapType type, int number)
    {
        t[(size_t) index (id)].type = type;
        t[(size_t) index (id)].number = number;
    };

    put (ControlId::padX,     MapType::controlChange, 12);
    put (ControlId::padY,     MapType::controlChange, 13);
    put (ControlId::padTouch, MapType::controlChange, 92);
    put (ControlId::level,    MapType::controlChange, 93);
    put (ControlId::fxDepth,  MapType::controlChange, 94);
    put (ControlId::hold,     MapType::controlChange, 95);
    put (ControlId::program,  MapType::programChange, 0);
    put (ControlId::sampleA,  MapType::note, 36);
    put (ControlId::sampleB,  MapType::note, 37);
    put (ControlId::sampleC,  MapType::note, 38);
    put (ControlId::sampleD,  MapType::note, 39);
    return t;
}

void MidiMapper::set (ControlId id, Mapping m)
{
    m.channel = juce::jlimit (0, 16, m.channel);
    m.number  = juce::jlimit (0, 127, m.number);
    m.minimum = juce::jlimit (0, 127, m.minimum);
    m.maximum = juce::jlimit (0, 127, m.maximum);
    if (m.minimum > m.maximum)
        std::swap (m.minimum, m.maximum);
    table[(size_t) index (id)] = m;
}

std::optional<juce::MidiMessage> MidiMapper::toMidi (ControlId id, float value, int velocity) const
{
    const auto& m = get (id);
    if (! m.enabled || ! m.transmit)
        return {};

    const auto ch = effectiveChannel (m);
    value = sanitise (value);

    // The Program control carries a program number, so it is limited to the range, not scaled into it.
    if (id == ControlId::program && m.type == MapType::programChange)
        return juce::MidiMessage::programChange (ch, juce::jlimit (m.minimum, m.maximum, toMidi7 (value)));

    const auto v = m.invert ? 1.0f - value : value;

    switch (m.type)
    {
        case MapType::controlChange:
            return juce::MidiMessage::controllerEvent (ch, m.number,
                                                       m.minimum + juce::roundToInt (v * (float) (m.maximum - m.minimum)));
        case MapType::note:
            if (v >= 0.5f)
                return juce::MidiMessage::noteOn (ch, m.number, (juce::uint8) juce::jlimit (1, 127, velocity));
            return juce::MidiMessage::noteOff (ch, m.number, (juce::uint8) 64);

        case MapType::programChange:
            if (v >= 0.5f)
                return juce::MidiMessage::programChange (ch, m.number);
            return {};
    }
    return {};
}

std::vector<MidiMapper::Hit> MidiMapper::fromMidi (const ParsedMessage& p) const
{
    std::vector<Hit> hits;

    for (const auto& c : controlTable)
    {
        const auto& m = get (c.id);
        if (! m.enabled || ! m.receive)
            continue;
        if (p.channel != effectiveChannel (m) && ! (receiveOmni && m.channel == 0))
            continue;

        if (p.kind == MessageKind::controlChange && m.type == MapType::controlChange && p.number == m.number)
        {
            const auto span = m.maximum - m.minimum;
            auto v = span > 0 ? sanitise ((float) (p.value - m.minimum) / (float) span)
                              : (p.value >= m.minimum ? 1.0f : 0.0f);
            if (m.invert) v = 1.0f - v;
            hits.push_back ({ c.id, c.continuous ? v : (v >= 0.5f ? 1.0f : 0.0f) });
        }
        else if ((p.kind == MessageKind::noteOn || p.kind == MessageKind::noteOff)
                 && m.type == MapType::note && p.number == m.number)
        {
            const bool on = (p.kind == MessageKind::noteOn) != m.invert;
            hits.push_back ({ c.id, on ? 1.0f : 0.0f });
        }
        else if (p.kind == MessageKind::programChange && m.type == MapType::programChange)
        {
            if (c.id == ControlId::program)
                hits.push_back ({ c.id, fromMidi7 (p.number) });
            else if (p.number == m.number)
                hits.push_back ({ c.id, 1.0f });
        }
    }
    return hits;
}

std::vector<ControlId> MidiMapper::conflictsWith (ControlId id, const Mapping& m) const
{
    std::vector<ControlId> result;
    if (! m.enabled)
        return result;

    for (const auto& c : controlTable)
    {
        const auto& o = get (c.id);
        if (c.id == id || ! o.enabled || o.type != m.type || effectiveChannel (o) != effectiveChannel (m))
            continue;

        // The Program control responds to every program number on its channel.
        const bool wholeRange = m.type == MapType::programChange && (id == ControlId::program || c.id == ControlId::program);
        if (wholeRange || o.number == m.number)
            result.push_back (c.id);
    }
    return result;
}

juce::String MidiMapper::describe (const Mapping& m)
{
    return juce::String (typeName (m.type)) + " " + juce::String (m.number)
         + (m.channel == 0 ? juce::String (" / global ch") : " / ch " + juce::String (m.channel));
}

juce::var MidiMapper::toVar() const
{
    json::Object maps;
    for (const auto& c : controlTable)
    {
        const auto& m = get (c.id);
        maps.set (c.key, json::Object().set ("type", typeName (m.type)).set ("channel", m.channel).set ("number", m.number)
                                       .set ("min", m.minimum).set ("max", m.maximum).set ("invert", m.invert)
                                       .set ("enabled", m.enabled).set ("receive", m.receive).set ("transmit", m.transmit));
    }
    return json::Object().set ("globalChannel", globalChannel).set ("receiveOmni", receiveOmni).set ("controls", maps);
}

void MidiMapper::fromVar (const juce::var& v)
{
    setGlobalChannel (json::integer (v, "globalChannel", 1, 1, 16));
    receiveOmni = json::boolean (v, "receiveOmni", false);
    const auto maps = v.getProperty ("controls", {});
    const auto factory = factoryTable();

    for (const auto& c : controlTable)
    {
        auto m = factory[(size_t) index (c.id)];
        if (const auto o = maps.getProperty (c.key, {}); o.isObject())
        {
            const auto type = json::string (o, "type", typeName (m.type));
            m.type     = type == "Note" ? MapType::note : type == "Program" ? MapType::programChange : MapType::controlChange;
            m.channel  = json::integer (o, "channel", m.channel, 0, 16);
            m.number   = json::integer (o, "number", m.number, 0, 127);
            m.minimum  = json::integer (o, "min", m.minimum, 0, 127);
            m.maximum  = json::integer (o, "max", m.maximum, 0, 127);
            m.invert   = json::boolean (o, "invert", m.invert);
            m.enabled  = json::boolean (o, "enabled", m.enabled);
            m.receive  = json::boolean (o, "receive", m.receive);
            m.transmit = json::boolean (o, "transmit", m.transmit);
        }
        set (c.id, m);
    }
}
}
