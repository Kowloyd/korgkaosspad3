#include "MidiLearnEngine.h"

namespace kp3
{
bool MidiLearnEngine::handle (const ParsedMessage& p, double nowMs)
{
    if (! wantsMessages())
        return false;

    if (p.kind == MessageKind::noteOff)
        return true;

    MapType type;
    if (p.kind == MessageKind::controlChange)      type = MapType::controlChange;
    else if (p.kind == MessageKind::noteOn)        type = MapType::note;
    else if (p.kind == MessageKind::programChange) type = MapType::programChange;
    else return false;

    if (state == State::waiting)
    {
        state = State::collecting;
        startedMs = nowMs;
    }

    auto it = std::find_if (seen.begin(), seen.end(), [&] (const Seen& s)
                            { return s.type == type && s.channel == p.channel && s.number == p.number; });
    if (it == seen.end())
    {
        seen.push_back ({ type, p.channel, p.number });
        it = std::prev (seen.end());
    }

    const auto v = (size_t) juce::jlimit (0, 127, p.value);
    if (! it->values[v])
    {
        it->values[v] = true;
        ++it->distinct;
    }
    if (type == MapType::controlChange && v != 0 && v != 127)
        it->onlyExtremes = false;

    return true;
}

const MidiLearnEngine::Seen* MidiLearnEngine::pickBest() const
{
    const Seen* best = nullptr;
    int bestScore = -1;

    for (const auto& s : seen)
    {
        int score = 0;
        if (target == ControlId::program)
            score = s.type == MapType::programChange ? 1000 : s.distinct;
        else if (info (target).continuous)
            score = s.type == MapType::controlChange ? 100 + s.distinct : 0;      // moved the most
        else if (isSample (target))
            score = s.type == MapType::note ? 1000 : (s.onlyExtremes ? 100 : 0);
        else
            score = s.type != MapType::controlChange ? 500 : (s.onlyExtremes ? 1000 : 0);

        if (score > bestScore)
        {
            best = &s;
            bestScore = score;
        }
    }
    return best;
}

bool MidiLearnEngine::advance (double nowMs)
{
    if (state != State::collecting || nowMs - startedMs < windowMs)
        return false;

    const auto* best = pickBest();
    if (best == nullptr)
    {
        reset (State::waiting);
        return false;
    }

    candidate = mapper.get (target);          // keeps range, inversion and direction switches
    candidate.type = best->type;
    candidate.number = best->number;
    candidate.channel = best->channel == mapper.getGlobalChannel() ? 0 : best->channel;
    candidate.enabled = true;

    conflicts = mapper.conflictsWith (target, candidate);
    if (! conflicts.empty())
    {
        state = State::confirming;            // never overwrite or duplicate silently
        return false;
    }

    mapper.set (target, candidate);
    state = State::done;
    return true;
}

bool MidiLearnEngine::confirm (bool accept)
{
    if (state != State::confirming)
        return false;
    if (accept)
        mapper.set (target, candidate);
    state = accept ? State::done : State::idle;
    return accept;
}
}
