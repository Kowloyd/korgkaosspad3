#pragma once
#include "../Core/Types.h"
#include "../Utilities/Json.h"
#include <juce_graphics/juce_graphics.h>

namespace kp3
{
enum class Interpolation : int { linear, smooth, cubic };

struct AutomationPoint
{
    float t = 0, x = 0.5f, y = 0.5f;    // all 0..1; t is the position in the pattern
    bool touch = true;                  // finger on the pad from here to the next point
    bool operator== (const AutomationPoint&) const = default;
};

/** One recorded or drawn movement. Points are always sorted by time. */
struct AutomationPattern
{
    juce::String name { "Pattern" };
    std::vector<AutomationPoint> points;
    double lengthBeats = 4.0;           // used when synchronised to tempo
    double lengthSeconds = 2.0;         // used when free-running

    struct Sample { float x, y; bool touch; };
    std::optional<Sample> evaluate (double position, Interpolation) const;

    /** Builds a constant-speed pattern from a freehand drawing. */
    static AutomationPattern fromDrawing (const std::vector<juce::Point<float>>&, const juce::String& name);

    /** Removes points that lie on a straight line in time and space (Ramer-Douglas-Peucker). */
    void simplify (float tolerance);

    void sortPoints();
    void closeLoop();                   // appends the start position at the end

    juce::var toVar() const;
    static AutomationPattern fromVar (const juce::var&);
};
}
