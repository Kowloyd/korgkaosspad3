#include "XYAutomationEngine.h"

namespace kp3
{
void XYAutomationEngine::play()
{
    if (current() == nullptr || current()->points.empty())
        return;
    if (state != State::paused)
        position = 0;
    state = State::playing;
}

void XYAutomationEngine::pause()
{
    if (state == State::playing)      state = State::paused;
    else if (state == State::paused)  state = State::playing;
}

void XYAutomationEngine::stop()
{
    state = State::stopped;
    position = 0;
}

XYAutomationEngine::Output XYAutomationEngine::advance (double elapsedMs, double beatDelta)
{
    if (state != State::playing)
        return {};

    const auto* p = current();
    if (p == nullptr || p->points.empty())
    {
        stop();
        return { {}, true };
    }

    const auto step = settings.syncToTempo ? beatDelta / juce::jmax (0.25, p->lengthBeats)
                                           : elapsedMs / (1000.0 * juce::jmax (0.05, p->lengthSeconds));
    position += step * settings.speed;

    if (position >= 1.0)
    {
        if (! settings.loop)
        {
            const auto last = p->evaluate (1.0, settings.interpolation);
            stop();
            return { last, true };
        }
        position = std::fmod (position, 1.0);
    }
    return { p->evaluate (position, settings.interpolation), false };
}

void XYAutomationEngine::capture (float x, float y, bool touch, double nowMs)
{
    if (state == State::armed && touch)
    {
        state = State::recording;
        recordStartMs = nowMs;
    }
    if (state != State::recording)
        return;

    constexpr double maxLengthMs = 600000.0;
    if (nowMs - recordStartMs > maxLengthMs)
        return;

    if (! recorded.empty())
    {
        const auto& l = recorded.back();
        if (l.touch == touch && juce::exactlyEqual (l.x, x) && juce::exactlyEqual (l.y, y))
            return;
        if (l.touch == touch && nowMs - l.ms < 5.0)
            return;
        // A pause in the movement must stay a pause, not become a slow slide.
        if (nowMs - l.ms > 30.0)
            recorded.push_back ({ nowMs - 1.0, l.x, l.y, l.touch });
    }
    recorded.push_back ({ nowMs, x, y, touch });
}

bool XYAutomationEngine::finishRecording (double nowMs, double bpm)
{
    const bool usable = state == State::recording && recorded.size() >= 2;
    if (usable)
    {
        auto endMs = juce::jmin (nowMs, recordStartMs + 600000.0);
        // Drop the idle time after the finger was lifted for the last time.
        if (! recorded.back().touch)
            endMs = recorded.back().ms;
        const auto length = juce::jmax (50.0, endMs - recordStartMs);

        AutomationPattern p;
        for (const auto& r : recorded)
            p.points.push_back ({ sanitise ((float) ((r.ms - recordStartMs) / length)), r.x, r.y, r.touch });
        p.sortPoints();
        p.simplify (0.004f);
        p.name = "Recording " + juce::String ((int) patterns.size() + 1);
        p.lengthSeconds = length / 1000.0;
        p.lengthBeats = juce::jlimit (0.25, 256.0, std::round (length / 60000.0 * bpm * 4.0) / 4.0);
        add (std::move (p));
    }
    recorded.clear();
    stop();
    return usable;
}

void XYAutomationEngine::add (AutomationPattern p)
{
    if (patterns.size() >= 256)
        return;
    patterns.push_back (std::move (p));
    selected = (int) patterns.size() - 1;
    position = 0;
}

void XYAutomationEngine::removeCurrent()
{
    if (current() == nullptr)
        return;
    stop();
    patterns.erase (patterns.begin() + selected);
    selected = juce::jmin (selected, (int) patterns.size() - 1);
}

juce::var XYAutomationEngine::libraryToVar() const
{
    juce::Array<juce::var> list;
    for (const auto& p : patterns) list.add (p.toVar());
    return json::Object().set ("selected", selected).set ("settings", settings.toVar()).set ("patterns", list);
}

void XYAutomationEngine::libraryFromVar (const juce::var& v)
{
    stop();
    patterns.clear();
    if (const auto* list = v.getProperty ("patterns", {}).getArray())
        for (const auto& p : *list)
            if (patterns.size() < 256)
                patterns.push_back (AutomationPattern::fromVar (p));
    settings.fromVar (v.getProperty ("settings", {}));
    selected = patterns.empty() ? -1 : json::integer (v, "selected", 0, 0, (int) patterns.size() - 1);
}
}
