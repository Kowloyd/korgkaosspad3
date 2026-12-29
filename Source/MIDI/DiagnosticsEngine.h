#pragma once
#include "MidiProtocolParser.h"
#include <deque>

namespace kp3
{
/** Bounded message log and counters. MIDI Clock is counted but not logged. */
class DiagnosticsEngine
{
public:
    enum class Direction { in, out, event };
    struct Entry { juce::uint64 serial; double timeMs; Direction direction; juce::String text, hex; };

    void message (Direction d, const juce::MidiMessage& m, double nowMs)
    {
        const auto kind = MidiProtocolParser::parse (m).kind;
        (d == Direction::in ? inCount : outCount).fetch_add (1);

        if (kind == MessageKind::clock || kind == MessageKind::activeSense)
            return;

        (d == Direction::in ? lastInMs : lastOutMs).store (nowMs);
        const auto text = MidiProtocolParser::describe (m);
        const juce::ScopedLock sl (lock);
        (d == Direction::in ? lastIn : lastOut) = text;
        append ({ 0, nowMs, d, text, MidiProtocolParser::toHex (m) });
    }

    void event (const juce::String& text, double nowMs)
    {
        const juce::ScopedLock sl (lock);
        append ({ 0, nowMs, Direction::event, text, {} });
    }

    std::vector<Entry> entries() const          { const juce::ScopedLock sl (lock); return { log.begin(), log.end() }; }
    juce::uint64 latestSerial() const           { const juce::ScopedLock sl (lock); return serial; }
    juce::String getLastIn() const              { const juce::ScopedLock sl (lock); return lastIn; }
    juce::String getLastOut() const             { const juce::ScopedLock sl (lock); return lastOut; }
    void clear()                                { const juce::ScopedLock sl (lock); log.clear(); ++serial; }
    juce::String toText() const;

    std::atomic<double> lastInMs { -1.0e9 }, lastOutMs { -1.0e9 };
    std::atomic<juce::int64> inCount { 0 }, outCount { 0 }, rejected { 0 }, filtered { 0 }, unmapped { 0 };

private:
    void append (Entry e)
    {
        e.serial = ++serial;
        log.push_back (std::move (e));
        if (log.size() > 500) log.pop_front();
    }

    mutable juce::CriticalSection lock;
    std::deque<Entry> log;
    juce::uint64 serial = 0;
    juce::String lastIn, lastOut;
};

inline juce::String DiagnosticsEngine::toText() const
{
    juce::String s;
    s << "KP3 Control Center - MIDI log" << juce::newLine
      << "in " << inCount.load() << ", out " << outCount.load() << ", rejected " << rejected.load()
      << ", filtered " << filtered.load() << ", unmapped " << unmapped.load() << juce::newLine;
    for (const auto& e : entries())
        s << juce::String (e.timeMs / 1000.0, 3).paddedLeft (' ', 12)
          << (e.direction == Direction::in ? "  IN   " : e.direction == Direction::out ? "  OUT  " : "  --   ")
          << e.text << (e.hex.isEmpty() ? juce::String() : "   [" + e.hex + "]") << juce::newLine;
    return s;
}
}
