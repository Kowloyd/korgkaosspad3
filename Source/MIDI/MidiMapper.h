#pragma once
#include "MidiProtocolParser.h"

namespace kp3
{
enum class MapType : int { controlChange, note, programChange };

struct Mapping
{
    MapType type = MapType::controlChange;
    int  channel = 0;        // 0 = follow the global channel, 1..16 = fixed
    int  number = 0;         // CC / note / program number
    int  minimum = 0, maximum = 127;
    bool invert = false;
    bool enabled = true;
    bool receive = true;     // hardware -> software
    bool transmit = true;    // software -> hardware

    bool operator== (const Mapping&) const = default;
};

using MappingTable = std::array<Mapping, numControls>;

/** Translates between controls and MIDI messages with a fully editable table. */
class MidiMapper
{
public:
    MidiMapper() : table (factoryTable()) {}

    static MappingTable factoryTable();

    const Mapping& get (ControlId id) const            { return table[(size_t) index (id)]; }
    void set (ControlId id, Mapping m);
    const MappingTable& getTable() const               { return table; }
    void setTable (const MappingTable& t)              { for (auto& c : controlTable) set (c.id, t[(size_t) index (c.id)]); }
    void resetToFactory()                              { table = factoryTable(); }
    void resetToFactory (ControlId id)                 { table[(size_t) index (id)] = factoryTable()[(size_t) index (id)]; }

    void setGlobalChannel (int ch)                     { globalChannel = juce::jlimit (1, 16, ch); }
    int  getGlobalChannel() const                      { return globalChannel; }
    int  effectiveChannel (const Mapping& m) const     { return m.channel == 0 ? globalChannel : m.channel; }

    /** When set, mappings that follow the global channel accept every incoming channel. */
    bool receiveOmni = false;

    /** velocity is used only for Note mappings. Returns nothing if disabled or not applicable. */
    std::optional<juce::MidiMessage> toMidi (ControlId, float value, int velocity = 100) const;

    struct Hit { ControlId id; float value; };
    std::vector<Hit> fromMidi (const ParsedMessage&) const;

    /** Controls whose assignment collides with the given mapping (excluding the control itself). */
    std::vector<ControlId> conflictsWith (ControlId, const Mapping&) const;

    juce::var toVar() const;
    void fromVar (const juce::var&);

    static juce::String describe (const Mapping&);
    static const char* typeName (MapType t)
    {
        return t == MapType::controlChange ? "CC" : t == MapType::note ? "Note" : "Program";
    }

private:
    MappingTable table;
    int globalChannel = 1;
};
}
