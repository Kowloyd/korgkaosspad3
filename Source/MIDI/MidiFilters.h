#pragma once
#include "MidiProtocolParser.h"
#include "../Utilities/Json.h"

namespace kp3
{
/** Software-side message filter. The KP3 has its own, separate MIDI FILTER setting. */
struct MidiFilter
{
    bool controlChange = true, note = true, programChange = true, clock = true, sysex = true;

    bool passes (MessageKind k) const noexcept
    {
        switch (k)
        {
            case MessageKind::controlChange: return controlChange;
            case MessageKind::noteOn:
            case MessageKind::noteOff:       return note;
            case MessageKind::programChange: return programChange;
            case MessageKind::clock:
            case MessageKind::start:
            case MessageKind::stop:
            case MessageKind::continue_:     return clock;
            case MessageKind::sysex:         return sysex;
            case MessageKind::activeSense:
            case MessageKind::other:         return true;
        }
        return true;
    }

    juce::var toVar() const
    {
        return json::Object().set ("cc", controlChange).set ("note", note).set ("program", programChange)
                             .set ("clock", clock).set ("sysex", sysex);
    }

    void fromVar (const juce::var& v)
    {
        controlChange = json::boolean (v, "cc", true);
        note          = json::boolean (v, "note", true);
        programChange = json::boolean (v, "program", true);
        clock         = json::boolean (v, "clock", true);
        sysex         = json::boolean (v, "sysex", true);
    }
};
}
