#pragma once
#include "../Parameters/ParameterManager.h"
#include "../Utilities/Json.h"

namespace kp3
{
struct XYSettings
{
    float smoothingMs = 0.0f;                                   // 0..500, time constant
    float sensitivity = 1.0f;                                   // 0.1..2, around the pad centre
    bool  invertX = false, invertY = false;
    float minX = 0.0f, maxX = 1.0f, minY = 0.0f, maxY = 1.0f;   // calibration of the on-screen area
    bool  holdPosition = true;                                  // false: return to centre on release

    juce::var toVar() const
    {
        return json::Object().set ("smoothingMs", smoothingMs).set ("sensitivity", sensitivity)
            .set ("invertX", invertX).set ("invertY", invertY)
            .set ("minX", minX).set ("maxX", maxX).set ("minY", minY).set ("maxY", maxY)
            .set ("holdPosition", holdPosition);
    }

    void fromVar (const juce::var& v)
    {
        smoothingMs  = (float) json::number (v, "smoothingMs", 0, 0, 500);
        sensitivity  = (float) json::number (v, "sensitivity", 1, 0.1, 2);
        invertX      = json::boolean (v, "invertX", false);
        invertY      = json::boolean (v, "invertY", false);
        minX = (float) json::number (v, "minX", 0, 0, 0.45);
        maxX = (float) json::number (v, "maxX", 1, 0.55, 1);
        minY = (float) json::number (v, "minY", 0, 0, 0.45);
        maxY = (float) json::number (v, "maxY", 1, 0.55, 1);
        holdPosition = json::boolean (v, "holdPosition", true);
    }
};

/** Converts on-screen positions (0..1, Y upwards) to the values of Pad X, Pad Y and Pad Touch. */
class XYPadEngine
{
public:
    static constexpr int numMemorySlots = 8;
    using Point = juce::Point<float>;

    explicit XYPadEngine (ParameterManager& p) : params (p) {}

    // ---- called by the GUI thread; atomics only ----
    void touch (Point screen, const XYSettings& s) noexcept    { params.setGrabbed (ControlId::padX, true);
                                                                 params.setGrabbed (ControlId::padY, true);
                                                                 setTarget (toValue (screen, s), Origin::user, true);
                                                                 params.set (ControlId::padTouch, 1.0f, Origin::user); }
    void drag (Point screen, const XYSettings& s) noexcept     { setTarget (toValue (screen, s), Origin::user, false); }
    void release (const XYSettings& s) noexcept
    {
        snapToTarget();
        params.set (ControlId::padTouch, 0.0f, Origin::user);
        params.setGrabbed (ControlId::padX, false);
        params.setGrabbed (ControlId::padY, false);
        if (! s.holdPosition)
            pendingCentre.store (true);
    }

    /** Moves directly to a value (preset, memory slot, automation). */
    void setValue (Point v, Origin o) noexcept                 { setTarget (v, o, true); }

    // ---- called by the engine thread ----
    void advance (double elapsedMs, const XYSettings& s) noexcept
    {
        // The release was transmitted first, so centring cannot be heard as a jump.
        if (pendingCentre.load() && ! params.isDirty (ControlId::padTouch))
        {
            pendingCentre.store (false);
            setTarget ({ 0.5f, 0.5f }, Origin::user, true);
        }

        if (! moving.load())
            return;

        const Point target { targetX.load(), targetY.load() };
        Point now { params.get (ControlId::padX), params.get (ControlId::padY) };
        const auto k = s.smoothingMs <= 0.0f ? 1.0f : 1.0f - (float) std::exp (-elapsedMs / s.smoothingMs);
        now += (target - now) * k;

        if (std::abs (now.x - target.x) < 0.002f && std::abs (now.y - target.y) < 0.002f)
        {
            now = target;
            moving.store (false);
        }
        write (now, (Origin) origin.load());
    }

    /** Hardware moved the pad: abandon any smoothing still in progress. */
    void cancelMovement() noexcept                             { moving.store (false); }

    static Point toValue (Point p, const XYSettings& s) noexcept
    {
        const auto axis = [&s] (float v, float lo, float hi, bool inv)
        {
            v = sanitise ((v - lo) / juce::jmax (0.01f, hi - lo));
            v = sanitise (0.5f + (v - 0.5f) * s.sensitivity);
            return inv ? 1.0f - v : v;
        };
        return { axis (p.x, s.minX, s.maxX, s.invertX), axis (p.y, s.minY, s.maxY, s.invertY) };
    }

    /** Inverse of toValue(), used to draw the cursor under the finger. */
    static Point toScreen (Point v, const XYSettings& s) noexcept
    {
        const auto axis = [&s] (float x, float lo, float hi, bool inv)
        {
            if (inv) x = 1.0f - x;
            x = sanitise (0.5f + (x - 0.5f) / juce::jmax (0.01f, s.sensitivity));
            return lo + x * (hi - lo);
        };
        return { axis (v.x, s.minX, s.maxX, s.invertX), axis (v.y, s.minY, s.maxY, s.invertY) };
    }

    XYSettings settings;                                       // guarded by the core lock
    std::array<std::optional<Point>, numMemorySlots> memory;   // guarded by the core lock

private:
    void write (Point p, Origin o) noexcept
    {
        params.set (ControlId::padX, p.x, o);
        params.set (ControlId::padY, p.y, o);
    }

    void setTarget (Point v, Origin o, bool immediately) noexcept
    {
        targetX.store (sanitise (v.x));
        targetY.store (sanitise (v.y));
        origin.store ((int) o);
        if (immediately)
        {
            moving.store (false);
            write (v, o);
        }
        else
        {
            moving.store (true);
        }
    }

    void snapToTarget() noexcept
    {
        if (moving.exchange (false))
            write ({ targetX.load(), targetY.load() }, Origin::user);
    }

    ParameterManager& params;
    std::atomic<float> targetX { 0.5f }, targetY { 0.5f };
    std::atomic<int> origin { 0 };
    std::atomic<bool> moving { false }, pendingCentre { false };
};
}
