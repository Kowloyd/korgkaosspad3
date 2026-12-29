#pragma once
#include "AutomationPattern.h"

namespace kp3
{
struct AutomationSettings
{
    bool loop = true;
    bool syncToTempo = true;
    bool followTransport = false;      // obey incoming Start / Stop / Continue
    bool sendTouch = true;             // hold Pad Touch on while playing
    double speed = 1.0;                // 0.1..4
    Interpolation interpolation = Interpolation::linear;

    juce::var toVar() const
    {
        return json::Object().set ("loop", loop).set ("sync", syncToTempo).set ("followTransport", followTransport)
            .set ("sendTouch", sendTouch).set ("speed", speed).set ("interpolation", (int) interpolation);
    }
    void fromVar (const juce::var& v)
    {
        loop            = json::boolean (v, "loop", true);
        syncToTempo     = json::boolean (v, "sync", true);
        followTransport = json::boolean (v, "followTransport", false);
        sendTouch       = json::boolean (v, "sendTouch", true);
        speed           = json::number (v, "speed", 1, 0.1, 4);
        interpolation   = (Interpolation) json::integer (v, "interpolation", 0, 0, 2);
    }
};

/** Records and plays XY movements. All methods are called with the core lock held. */
class XYAutomationEngine
{
public:
    enum class State { stopped, playing, paused, armed, recording };

    void play();
    void pause();
    void stop();
    void arm()                                      { stop(); recorded.clear(); state = State::armed; }

    State  getState() const                         { return state; }
    double getPosition() const                      { return position; }

    struct Output { std::optional<AutomationPattern::Sample> sample; bool finished = false; };

    /** Advances playback and returns the position to transmit, if any. */
    Output advance (double elapsedMs, double beatDelta);

    /** Feeds the live pad state while armed or recording. Recording starts with the first touch. */
    void capture (float x, float y, bool touch, double nowMs);

    /** Ends recording and adds the result to the library. */
    bool finishRecording (double nowMs, double bpm);

    // ---- library ----
    std::vector<AutomationPattern> patterns;
    int  getSelected() const                        { return selected; }
    void select (int i)                             { selected = juce::isPositiveAndBelow (i, (int) patterns.size()) ? i : (patterns.empty() ? -1 : 0); position = juce::jmin (position, 1.0); }
    AutomationPattern* current()                    { return juce::isPositiveAndBelow (selected, (int) patterns.size()) ? &patterns[(size_t) selected] : nullptr; }
    void add (AutomationPattern);
    void removeCurrent();

    juce::var libraryToVar() const;
    void libraryFromVar (const juce::var&);

    AutomationSettings settings;

private:
    struct Raw { double ms; float x, y; bool touch; };
    std::vector<Raw> recorded;
    State state = State::stopped;
    double position = 0, recordStartMs = 0;
    int selected = -1;
};
}
