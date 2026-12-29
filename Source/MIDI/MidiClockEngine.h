#pragma once
#include <juce_core/juce_core.h>
#include <array>

namespace kp3
{
enum class ClockSource : int { internal, external, host };

/** Tempo and beat position from the internal generator, incoming MIDI Clock (24 ppqn) or the DAW. */
class MidiClockEngine
{
public:
    static constexpr int ppqn = 24;
    static constexpr double lossTimeoutMs = 500.0;

    struct Tick { int clocksToSend = 0; double beatDelta = 0; };

    void setSource (ClockSource s) noexcept           { if (s != source) { source = s; rebase = true; } }
    ClockSource getSource() const noexcept            { return source; }

    void setInternalBpm (double b) noexcept           { internalBpm = juce::jlimit (20.0, 300.0, std::isfinite (b) ? b : 120.0); }
    double getInternalBpm() const noexcept            { return internalBpm; }

    /** Effective tempo. After an external clock is lost, its last tempo is kept. */
    double getBpm() const noexcept;

    bool isExternalPresent() const noexcept           { return externalPresent; }
    bool isExternalLost() const noexcept              { return source == ClockSource::external && everLocked && ! externalPresent; }
    double getExternalBpm() const noexcept            { return externalBpm; }
    bool isHostPresent() const noexcept               { return hostBpm.load() > 0; }
    bool isHostPlaying() const noexcept               { return hostPlaying.load(); }

    void onClock (double timeMs) noexcept;

    /** Called from the audio thread; no locks. */
    void setHostTransport (double bpm, bool playing) noexcept { hostBpm.store (bpm); hostPlaying.store (playing); }

    Tick advance (double nowMs) noexcept;

private:
    ClockSource source = ClockSource::internal;
    double internalBpm = 120.0;
    double lastMs = -1, sendPhase = 0;
    bool rebase = true;

    std::array<double, ppqn + 1> times {};
    int numTimes = 0, head = 0;
    juce::int64 externalTicks = 0;
    double lastClockMs = -1.0e9, externalBpm = 0, lastExternalBeats = 0;
    bool externalPresent = false, everLocked = false;

    std::atomic<double> hostBpm { 0 };
    std::atomic<bool> hostPlaying { false };
};
}
