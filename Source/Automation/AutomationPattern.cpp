#include "AutomationPattern.h"

namespace kp3
{
static constexpr size_t maxPoints = 20000;

std::optional<AutomationPattern::Sample> AutomationPattern::evaluate (double position, Interpolation mode) const
{
    if (points.empty())
        return {};

    const auto t = (float) juce::jlimit (0.0, 1.0, position);
    const auto next = std::upper_bound (points.begin(), points.end(), t,
                                        [] (float v, const AutomationPoint& p) { return v < p.t; });

    if (next == points.begin()) return Sample { next->x, next->y, next->touch };
    if (next == points.end())   return Sample { points.back().x, points.back().y, points.back().touch };

    const auto i = (size_t) std::distance (points.begin(), next);
    const auto& a = points[i - 1];
    const auto& b = points[i];
    if (! a.touch)                                      // finger lifted: stay until the next touch
        return Sample { a.x, a.y, false };

    auto u = juce::jlimit (0.0f, 1.0f, (t - a.t) / juce::jmax (1.0e-6f, b.t - a.t));

    if (mode == Interpolation::cubic)
    {
        // Cubic Hermite with tangents scaled by the real time spacing of the points.
        const auto& p0 = i >= 2 ? points[i - 2] : a;
        const auto& p3 = i + 1 < points.size() ? points[i + 1] : b;
        const auto h = b.t - a.t;
        const auto curve = [&] (float AutomationPoint::* m)
        {
            const auto m1 = b.t - p0.t > 1.0e-6f ? (b.*m - p0.*m) / (b.t - p0.t) * h : 0.0f;
            const auto m2 = p3.t - a.t > 1.0e-6f ? (p3.*m - a.*m) / (p3.t - a.t) * h : 0.0f;
            const auto u2 = u * u, u3 = u2 * u;
            return sanitise ((2 * u3 - 3 * u2 + 1) * (a.*m) + (u3 - 2 * u2 + u) * m1
                             + (-2 * u3 + 3 * u2) * (b.*m) + (u3 - u2) * m2);
        };
        return Sample { curve (&AutomationPoint::x), curve (&AutomationPoint::y), true };
    }

    if (mode == Interpolation::smooth)
        u = u * u * (3.0f - 2.0f * u);                  // eases in and out of every point

    return Sample { a.x + (b.x - a.x) * u, a.y + (b.y - a.y) * u, true };
}

AutomationPattern AutomationPattern::fromDrawing (const std::vector<juce::Point<float>>& path, const juce::String& name)
{
    AutomationPattern p;
    p.name = name;

    float total = 0;
    for (size_t i = 1; i < path.size(); ++i)
        total += path[i].getDistanceFrom (path[i - 1]);

    float done = 0;
    for (size_t i = 0; i < path.size(); ++i)
    {
        if (i > 0) done += path[i].getDistanceFrom (path[i - 1]);
        p.points.push_back ({ total > 0 ? done / total : 0.0f, sanitise (path[i].x), sanitise (path[i].y), true });
    }

    p.sortPoints();
    p.simplify (0.003f);
    return p;
}

void AutomationPattern::simplify (float tolerance)
{
    if (points.size() < 3)
        return;

    std::vector<bool> keep (points.size(), false);
    keep.front() = keep.back() = true;
    for (size_t i = 1; i < points.size(); ++i)
        if (points[i].touch != points[i - 1].touch)
            keep[i] = keep[i - 1] = true;

    std::vector<std::pair<size_t, size_t>> stack;
    size_t from = 0;
    for (size_t i = 1; i < points.size(); ++i)
        if (keep[i]) { stack.push_back ({ from, i }); from = i; }

    while (! stack.empty())
    {
        const auto [lo, hi] = stack.back();
        stack.pop_back();
        const auto& a = points[lo];
        const auto& b = points[hi];
        float worst = 0;
        size_t at = lo;

        for (auto i = lo + 1; i < hi; ++i)
        {
            const auto u = b.t > a.t ? (points[i].t - a.t) / (b.t - a.t) : 0.0f;
            const auto error = juce::jmax (std::abs (points[i].x - (a.x + (b.x - a.x) * u)),
                                           std::abs (points[i].y - (a.y + (b.y - a.y) * u)));
            if (error > worst) { worst = error; at = i; }
        }

        if (worst > tolerance)
        {
            keep[at] = true;
            stack.push_back ({ lo, at });
            stack.push_back ({ at, hi });
        }
    }

    std::vector<AutomationPoint> kept;
    for (size_t i = 0; i < points.size(); ++i)
        if (keep[i]) kept.push_back (points[i]);
    points = std::move (kept);
}

void AutomationPattern::sortPoints()
{
    std::stable_sort (points.begin(), points.end(), [] (const auto& a, const auto& b) { return a.t < b.t; });
}

void AutomationPattern::closeLoop()
{
    if (points.size() < 2)
        return;
    const auto start = points.front();
    if (juce::exactlyEqual (points.back().x, start.x) && juce::exactlyEqual (points.back().y, start.y))
        return;
    const auto scale = (float) points.size() / (float) (points.size() + 1);
    for (auto& p : points) p.t *= scale;
    points.back().touch = true;
    points.push_back ({ 1.0f, start.x, start.y, start.touch });
}

juce::var AutomationPattern::toVar() const
{
    juce::Array<juce::var> list;
    for (const auto& p : points)
        list.add (juce::Array<juce::var> { p.t, p.x, p.y, p.touch ? 1 : 0 });
    return json::Object().set ("name", name).set ("lengthBeats", lengthBeats)
                         .set ("lengthSeconds", lengthSeconds).set ("points", list);
}

AutomationPattern AutomationPattern::fromVar (const juce::var& v)
{
    AutomationPattern p;
    p.name = json::string (v, "name", "Pattern").substring (0, 64);
    p.lengthBeats = json::number (v, "lengthBeats", 4, 0.25, 256);
    p.lengthSeconds = json::number (v, "lengthSeconds", 2, 0.05, 600);

    if (const auto* list = v.getProperty ("points", {}).getArray())
        for (const auto& item : *list)
            if (const auto* a = item.getArray(); a != nullptr && a->size() >= 3 && p.points.size() < maxPoints)
                p.points.push_back ({ sanitise ((float) (double) (*a)[0]), sanitise ((float) (double) (*a)[1]),
                                      sanitise ((float) (double) (*a)[2]), a->size() < 4 || (int) (*a)[3] != 0 });
    p.sortPoints();
    return p;
}
}
