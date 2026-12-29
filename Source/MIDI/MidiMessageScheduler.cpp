#include "MidiMessageScheduler.h"

namespace kp3
{
void MidiMessageScheduler::flush (double nowMs)
{
    if (params.isDirty (ControlId::program))
        if (transmit (ControlId::program, nowMs, true))
            blockedUntilMs = nowMs + settings.programSettleMs;      // let the KP3 load the program

    if (nowMs < blockedUntilMs)
        return;

    // The position belonging to a touch or a release must arrive before the touch message itself.
    const bool touchPending = params.isDirty (ControlId::padTouch);
    if (touchPending && params.isOn (ControlId::padTouch))
    {
        params.markDirty (ControlId::padX, true);
        params.markDirty (ControlId::padY, true);
    }

    for (auto id : { ControlId::padX, ControlId::padY })
        if (params.isDirty (id))
            transmit (id, nowMs, touchPending);

    for (auto id : { ControlId::level, ControlId::fxDepth })
        if (params.isDirty (id))
            transmit (id, nowMs, false);

    for (auto id : { ControlId::hold, ControlId::padTouch })
        if (params.isDirty (id))
            transmit (id, nowMs, true);
}

bool MidiMessageScheduler::transmit (ControlId id, double nowMs, bool urgent)
{
    const auto i = (size_t) index (id);

    if (const auto r = params.revision (id); r != seenRevision[i])
    {
        seenRevision[i] = r;
        lastMovedMs[i] = nowMs;
    }

    if (! urgent && nowMs - lastSentMs[i] < settings.intervalMs)
        return false;                                               // stays dirty, retried next tick

    params.takeDirty (id);                                          // before reading, so a newer value is never lost
    const bool force = params.takeForce (id);
    const auto message = mapper.toMidi (id, params.get (id));
    if (! message)
        return false;

    const auto value = dataByte (*message);

    if (! force && lastSynced[i] >= 0)
    {
        const auto change = std::abs (value - lastSynced[i]);
        if (change == 0)
            return false;

        if (! urgent && change < settings.threshold && nowMs - lastMovedMs[i] < 60.0)
        {
            params.markDirty (id, false);                           // sent once the movement stops
            return false;
        }
    }

    if (! output.send (*message, nowMs))
        return false;

    lastSynced[i] = value;
    lastSentMs[i] = nowMs;
    return true;
}
}
