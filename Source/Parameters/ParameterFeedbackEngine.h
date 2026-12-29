#pragma once
#include "ParameterManager.h"
#include <juce_audio_basics/juce_audio_basics.h>

namespace kp3
{
/** Applies incoming hardware values to the parameters and recognises echoes
    (our own messages coming back through a MIDI thru, merger or DAW track). */
class ParameterFeedbackEngine
{
public:
    explicit ParameterFeedbackEngine (ParameterManager& p) : params (p) {}

    void noteSent (const juce::MidiMessage& m, double nowMs) noexcept
    {
        if (m.getRawDataSize() > 3) return;
        ring[(size_t) head] = { pack (m), nowMs };
        head = (head + 1) % (int) ring.size();
    }

    /** True if this message is identical to one sent a moment ago. Each sent message matches once. */
    bool isEcho (const juce::MidiMessage& m, double nowMs) noexcept
    {
        if (m.getRawDataSize() > 3) return false;
        const auto key = pack (m);
        for (auto& e : ring)
        {
            if (e.key == key && nowMs - e.timeMs >= 0.0 && nowMs - e.timeMs <= echoWindowMs)
            {
                e.key = 0;
                ++echoes;
                return true;
            }
        }
        return false;
    }

    bool apply (ControlId id, float value) noexcept
    {
        if (params.isGrabbed (id))
            return false;
        params.set (id, value, Origin::hardware);
        return true;
    }

    int getNumEchoes() const noexcept { return echoes.load(); }

    static constexpr double echoWindowMs = 150.0;

private:
    static juce::uint32 pack (const juce::MidiMessage& m) noexcept
    {
        const auto* d = m.getRawData();
        const auto n = m.getRawDataSize();
        return 0x01000000u | ((juce::uint32) d[0] << 16)
             | ((juce::uint32) (n > 1 ? d[1] : 0) << 8) | (juce::uint32) (n > 2 ? d[2] : 0);
    }

    struct Entry { juce::uint32 key = 0; double timeMs = 0; };
    ParameterManager& params;
    std::array<Entry, 256> ring;
    int head = 0;
    std::atomic<int> echoes { 0 };
};
}
