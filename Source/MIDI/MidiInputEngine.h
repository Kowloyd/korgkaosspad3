#pragma once
#include "MidiFilters.h"
#include "../Utilities/PacketFifo.h"

namespace kp3
{
/** Collects incoming MIDI from any thread and hands it to the engine thread.
    Hardware callbacks use a short lock; the host's audio thread uses the lock-free FIFO. */
class MidiInputEngine
{
public:
    void pushFromDevice (const juce::MidiMessage& m, double timeMs)
    {
        const juce::ScopedLock sl (lock);
        if (pending.size() < maxPending)
            pending.push_back ({ m, timeMs });
        else
            ++overflow;
    }

    void pushFromHostRaw (const juce::uint8* data, int size, double timeMs) noexcept
    {
        hostFifo.push (data, size, timeMs);
    }

    template <typename Fn>
    void drain (Fn&& fn)
    {
        {
            const juce::ScopedLock sl (lock);
            working.swap (pending);
        }
        for (const auto& t : working)
            fn (t.message, t.timeMs);
        working.clear();

        hostFifo.drain ([&] (const juce::uint8* d, int n, double t) { fn (juce::MidiMessage (d, n), t); });
    }

    int getNumDropped() const noexcept { return overflow.load() + hostFifo.getNumDropped(); }

    MidiFilter filter;     // guarded by the core lock

private:
    struct Timed { juce::MidiMessage message; double timeMs; };
    static constexpr size_t maxPending = 4096;
    juce::CriticalSection lock;
    std::vector<Timed> pending, working;
    std::atomic<int> overflow { 0 };
    PacketFifo hostFifo;
};
}
