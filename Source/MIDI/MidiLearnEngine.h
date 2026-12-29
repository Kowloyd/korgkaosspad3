#pragma once
#include "MidiMapper.h"

namespace kp3
{
/** MIDI Learn state machine.

    Touching the real pad sends X, Y and Touch at the same time, so taking the first
    message would often learn the wrong one. Instead messages are collected for a moment
    and the one that behaves like the armed control is chosen. */
class MidiLearnEngine
{
public:
    enum class State { idle, selecting, waiting, collecting, confirming, done };

    explicit MidiLearnEngine (MidiMapper& m) : mapper (m) {}

    void beginSelecting()                 { reset (State::selecting); }
    void arm (ControlId id)               { reset (State::waiting); target = id; }
    void cancel()                         { reset (State::idle); }
    bool isActive() const                 { return state != State::idle && state != State::done; }
    bool wantsMessages() const            { return state == State::waiting || state == State::collecting; }

    State getState() const                { return state; }
    ControlId getTarget() const           { return target; }
    const Mapping& getCandidate() const   { return candidate; }
    const std::vector<ControlId>& getConflicts() const { return conflicts; }

    /** Returns true if the message was used for learning and must not move any control. */
    bool handle (const ParsedMessage&, double nowMs);

    /** Finishes the collecting window. Returns true when a mapping was written. */
    bool advance (double nowMs);

    /** Answers the conflict question; accepting keeps both assignments. */
    bool confirm (bool accept);

    static constexpr double windowMs = 900.0;

private:
    struct Seen { MapType type; int channel, number; std::array<bool, 128> values {}; int distinct = 0; bool onlyExtremes = true; };

    void reset (State s)                  { state = s; seen.clear(); conflicts.clear(); }
    const Seen* pickBest() const;

    MidiMapper& mapper;
    State state = State::idle;
    ControlId target = ControlId::padX;
    double startedMs = 0;
    std::vector<Seen> seen;
    Mapping candidate;
    std::vector<ControlId> conflicts;
};
}
