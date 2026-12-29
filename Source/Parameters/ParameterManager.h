#pragma once
#include "../Core/Types.h"

namespace kp3
{
/** Lock-free store of the normalised state of all controls.

    Any thread may call set(). The engine thread picks up "dirty" controls and
    transmits them. Hardware-originated values are stored but never marked dirty:
    that is the primary guard against MIDI feedback loops. */
class ParameterManager
{
public:
    void set (ControlId id, float value, Origin origin, bool forceSend = false) noexcept
    {
        auto& s = slot (id);
        value = sanitise (value);
        const auto previous = s.value.exchange (value);
        s.origin.store ((int) origin);

        if (origin == Origin::hardware)
        {
            s.dirty.store (false);
        }
        else
        {
            if (forceSend)
                s.force.store (true);
            if (forceSend || ! juce::exactlyEqual (previous, value) || ! s.known.load())
                s.dirty.store (true);
        }

        s.known.store (true);
        s.revision.fetch_add (1);
    }

    /** Sets the displayed value without transmitting and without claiming it is the KP3's state. */
    void setSilently (ControlId id, float value) noexcept
    {
        slot (id).value.store (sanitise (value));
        slot (id).revision.fetch_add (1);
    }

    float  get (ControlId id) const noexcept          { return slot (id).value.load(); }
    bool   isOn (ControlId id) const noexcept         { return get (id) >= 0.5f; }
    Origin originOf (ControlId id) const noexcept     { return (Origin) slot (id).origin.load(); }
    juce::uint32 revision (ControlId id) const noexcept { return slot (id).revision.load(); }

    /** False until the value was sent or received at least once this session. */
    bool   isKnown (ControlId id) const noexcept      { return slot (id).known.load(); }

    /** Marks a control as being dragged on screen; hardware values are ignored meanwhile. */
    void   setGrabbed (ControlId id, bool b) noexcept { slot (id).grabbed.store (b); }
    bool   isGrabbed (ControlId id) const noexcept    { return slot (id).grabbed.load(); }

    bool   isDirty (ControlId id) const noexcept      { return slot (id).dirty.load(); }
    bool   takeDirty (ControlId id) noexcept          { return slot (id).dirty.exchange (false); }
    bool   takeForce (ControlId id) noexcept          { return slot (id).force.exchange (false); }
    void   markDirty (ControlId id, bool force) noexcept
    {
        if (force) slot (id).force.store (true);
        slot (id).dirty.store (true);
    }

private:
    struct Slot
    {
        std::atomic<float> value { 0.0f };
        std::atomic<bool> dirty { false }, force { false }, known { false }, grabbed { false };
        std::atomic<int> origin { 0 };
        std::atomic<juce::uint32> revision { 0 };
    };

    Slot& slot (ControlId id) noexcept              { return slots[(size_t) index (id)]; }
    const Slot& slot (ControlId id) const noexcept  { return slots[(size_t) index (id)]; }
    std::array<Slot, numControls> slots;
};
}
