#pragma once
#include "../MIDI/MidiProtocolParser.h"

namespace kp3
{
/** Separates "ports are open" from "the device really answered". Core lock held. */
class ConnectionMonitor
{
public:
    enum class Status { disconnected, partial, portsOpen, verified, lost };
    enum class Test { none, waiting, passed, noReply };

    static constexpr double testTimeoutMs = 2000.0;

    void setPorts (bool inOpen, bool outOpen, bool missing)
    {
        if (inOpen != in || outOpen != out)
            received = false;
        in = inOpen; out = outOpen; anyMissing = missing;
    }

    void beginTest (double nowMs)            { test = Test::waiting; testStartMs = nowMs; testDetail.clear(); }

    /** Any message that is not our own echo proves that the input path works. */
    void onReceived (const juce::MidiMessage& m)
    {
        received = true;
        if (m.isSysEx())
            if (const auto s = MidiProtocolParser::parseSysEx (m); s.isIdentityReply)
            {
                identity = s.description;
                if (test == Test::waiting) { test = Test::passed; testDetail = s.description; }
            }
    }

    void advance (double nowMs)
    {
        if (test == Test::waiting && nowMs - testStartMs > testTimeoutMs)
            test = Test::noReply;
    }

    Status getStatus() const
    {
        if (anyMissing)   return Status::lost;
        if (! in && ! out) return Status::disconnected;
        if (received)     return Status::verified;
        return in && out ? Status::portsOpen : Status::partial;
    }

    static juce::String describe (Status s)
    {
        switch (s)
        {
            case Status::disconnected: return "Not connected";
            case Status::partial:      return "One port open";
            case Status::portsOpen:    return "Ports open, no reply yet";
            case Status::verified:     return "Receiving MIDI";
            case Status::lost:         return "Port missing";
        }
        return {};
    }

    Test getTest() const                     { return test; }
    juce::String describeTest() const
    {
        switch (test)
        {
            case Test::none:    return {};
            case Test::waiting: return "Waiting for a reply...";
            case Test::passed:  return "Reply received: " + testDetail;
            case Test::noReply: return "No reply to the identity request. Not every device answers it: "
                                       "touch the KP3 pad and check that MIDI IN lights up.";
        }
        return {};
    }
    const juce::String& getIdentity() const  { return identity; }

private:
    bool in = false, out = false, anyMissing = false, received = false;
    Test test = Test::none;
    double testStartMs = 0;
    juce::String testDetail, identity;
};
}
