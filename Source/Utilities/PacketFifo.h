#pragma once
#include <juce_audio_basics/juce_audio_basics.h>

namespace kp3
{
/** Lock-free, allocation-free single-producer/single-consumer queue.
    Used on both sides of the host's audio thread, which must never wait. */
class PacketFifo
{
public:
    static constexpr int maxBytes = 256;

    bool push (const juce::uint8* data, int size, double timeMs) noexcept
    {
        if (size <= 0 || size > maxBytes)
        {
            ++dropped;
            return false;
        }

        const auto scope = fifo.write (1);
        if (scope.blockSize1 + scope.blockSize2 == 0)
        {
            ++dropped;
            return false;
        }

        auto& p = packets[(size_t) (scope.blockSize1 > 0 ? scope.startIndex1 : scope.startIndex2)];
        std::copy (data, data + size, p.data.begin());
        p.size = size;
        p.timeMs = timeMs;
        return true;
    }

    /** Calls fn (const uint8*, int size, double timeMs) for each queued packet. */
    template <typename Fn>
    void drain (Fn&& fn)
    {
        const auto scope = fifo.read (fifo.getNumReady());
        scope.forEach ([&] (int i) { const auto& p = packets[(size_t) i]; fn (p.data.data(), p.size, p.timeMs); });
    }

    int getNumDropped() const noexcept { return dropped.load(); }

private:
    struct Packet { std::array<juce::uint8, maxBytes> data; int size = 0; double timeMs = 0; };
    static constexpr int capacity = 1024;
    juce::AbstractFifo fifo { capacity };
    std::vector<Packet> packets { (size_t) capacity };
    std::atomic<int> dropped { 0 };
};
}
