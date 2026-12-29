#include "MidiClockEngine.h"

namespace kp3
{
double MidiClockEngine::getBpm() const noexcept
{
    if (source == ClockSource::external && everLocked)
        return externalBpm;
    if (source == ClockSource::host && hostBpm.load() > 0)
        return juce::jlimit (20.0, 999.0, hostBpm.load());
    return internalBpm;
}

void MidiClockEngine::onClock (double t) noexcept
{
    // A pause means a new stream: old intervals must not distort the tempo.
    if (t - lastClockMs > lossTimeoutMs || t < lastClockMs)
    {
        numTimes = head = 0;
        rebase = true;
    }

    lastClockMs = t;
    ++externalTicks;
    times[(size_t) head] = t;
    head = (head + 1) % (int) times.size();
    numTimes = juce::jmin (numTimes + 1, (int) times.size());

    if (numTimes >= 7)      // a quarter of a beat is enough for a first estimate
    {
        const auto oldest = times[(size_t) ((head - numTimes + (int) times.size()) % (int) times.size())];
        const auto interval = (t - oldest) / (numTimes - 1);
        const auto bpm = interval > 0 ? 60000.0 / (interval * ppqn) : 0.0;
        if (bpm >= 15.0 && bpm <= 400.0)
        {
            externalBpm = bpm;
            externalPresent = everLocked = true;
        }
    }
}

MidiClockEngine::Tick MidiClockEngine::advance (double nowMs) noexcept
{
    Tick result;
    const auto elapsed = lastMs < 0 ? 0.0 : juce::jlimit (0.0, 250.0, nowMs - lastMs);   // no burst after a stall
    lastMs = nowMs;

    if (nowMs - lastClockMs > lossTimeoutMs)
        externalPresent = false;

    result.beatDelta = elapsed * getBpm() / 60000.0;

    if (source == ClockSource::external && externalPresent)
    {
        const auto interval = 60000.0 / (externalBpm * ppqn);
        const auto beats = ((double) externalTicks + juce::jlimit (0.0, 1.0, (nowMs - lastClockMs) / interval)) / ppqn;
        if (rebase)
        {
            lastExternalBeats = beats;
            rebase = false;
        }
        result.beatDelta = juce::jmax (0.0, beats - lastExternalBeats);
        lastExternalBeats = juce::jmax (lastExternalBeats, beats);
    }
    else if (source != ClockSource::external)
    {
        rebase = true;
    }

    sendPhase += result.beatDelta * ppqn;
    result.clocksToSend = (int) sendPhase;
    sendPhase -= result.clocksToSend;
    return result;
}
}
