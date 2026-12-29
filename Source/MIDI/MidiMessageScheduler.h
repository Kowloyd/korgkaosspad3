#pragma once
#include "MidiMapper.h"
#include "MidiOutputEngine.h"

namespace kp3
{
struct TransmissionSettings
{
    int intervalMs = 10;              // minimum spacing per continuous control
    int threshold = 1;                // minimum change in MIDI steps while moving
    int programSettleMs = 50;         // pause after a Program Change
};

/** Turns dirty parameters into a limited stream of MIDI messages.

    Only the newest value of a control is ever sent, so a fast drag cannot build up a
    backlog on a 31250-baud DIN connection. The final value of a movement is always sent. */
class MidiMessageScheduler
{
public:
    MidiMessageScheduler (ParameterManager& p, MidiMapper& m, MidiOutputEngine& o) : params (p), mapper (m), output (o)
    {
        invalidate();
    }

    void flush (double nowMs);

    /** Records a value the hardware reported, so it is not sent back as a "change". */
    void noteReceived (ControlId id)      { if (auto m = mapper.toMidi (id, params.get (id))) lastSynced[(size_t) index (id)] = dataByte (*m); }

    /** Forgets what the device is believed to hold (after reconnecting or remapping). */
    void invalidate()                     { lastSynced.fill (-1); }

    TransmissionSettings settings;

private:
    bool transmit (ControlId, double nowMs, bool urgent);
    static int dataByte (const juce::MidiMessage& m) noexcept
    {
        return m.isProgramChange() ? m.getProgramChangeNumber() : m.isNoteOff() ? 0 : m.getRawData()[2];
    }

    ParameterManager& params;
    MidiMapper& mapper;
    MidiOutputEngine& output;
    std::array<int, numControls> lastSynced;
    std::array<double, numControls> lastSentMs {}, lastMovedMs {};
    std::array<juce::uint32, numControls> seenRevision {};
    double blockedUntilMs = 0;
};
}
