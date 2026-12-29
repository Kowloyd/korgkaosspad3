#pragma once
#include "DiagnosticsEngine.h"
#include "MidiFilters.h"
#include "../Parameters/ParameterFeedbackEngine.h"
#include "../Utilities/PacketFifo.h"
#include <bitset>

namespace kp3
{
/** Destination of outgoing MIDI. */
struct IMidiSink
{
    virtual ~IMidiSink() = default;
    virtual void send (const juce::MidiMessage&) = 0;
};

/** The only place where MIDI leaves the application.
    Validates, filters, logs, remembers messages for echo detection and tracks sounding notes.
    All methods are called with the core lock held. */
class MidiOutputEngine
{
public:
    MidiOutputEngine (DiagnosticsEngine& d, ParameterFeedbackEngine& f) : diagnostics (d), feedback (f) {}

    /** Active notes are released on the old sink before it is replaced. */
    void setSink (std::shared_ptr<IMidiSink> newSink, double nowMs)
    {
        releaseActiveNotes (nowMs);
        sink = std::move (newSink);
    }

    bool hasDestination() const noexcept { return sink != nullptr; }

    bool send (const juce::MidiMessage& m, double nowMs)
    {
        if (! MidiProtocolParser::isValid (m))
        {
            ++diagnostics.rejected;
            return false;
        }

        const auto p = MidiProtocolParser::parse (m);
        const bool closesActiveNote = p.kind == MessageKind::noteOff && isActive (p.channel, p.number);

        // A Note Off for a sounding note always goes out, even if notes were filtered meanwhile.
        if (! filter.passes (p.kind) && ! closesActiveNote)
        {
            ++diagnostics.filtered;
            return false;
        }

        if (sink == nullptr)
            return false;

        if (p.kind == MessageKind::noteOn)   active[(size_t) (p.channel - 1)].set ((size_t) p.number);
        if (p.kind == MessageKind::noteOff)  active[(size_t) (p.channel - 1)].reset ((size_t) p.number);

        feedback.noteSent (m, nowMs);
        sink->send (m);
        diagnostics.message (DiagnosticsEngine::Direction::out, m, nowMs);
        return true;
    }

    void releaseActiveNotes (double nowMs)
    {
        for (int ch = 1; ch <= 16; ++ch)
            for (int n = 0; n < 128; ++n)
                if (isActive (ch, n))
                    send (juce::MidiMessage::noteOff (ch, n, (juce::uint8) 64), nowMs);
        for (auto& a : active) a.reset();
    }

    bool isActive (int channel, int note) const
    {
        return channel >= 1 && channel <= 16 && active[(size_t) (channel - 1)].test ((size_t) note);
    }

    MidiFilter filter;

private:
    DiagnosticsEngine& diagnostics;
    ParameterFeedbackEngine& feedback;
    std::shared_ptr<IMidiSink> sink;
    std::array<std::bitset<128>, 16> active;
};
}
