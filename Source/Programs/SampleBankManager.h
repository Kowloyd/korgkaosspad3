#pragma once
#include "../MIDI/MidiMapper.h"
#include "../MIDI/MidiOutputEngine.h"

namespace kp3
{
enum class TriggerMode : int { momentary, toggle, oneShot };

struct SampleBankSettings
{
    int velocity = 100;
    TriggerMode mode = TriggerMode::momentary;
    int gateMs = 120;                              // one-shot: time until Note Off
};

/** Produces paired on/off messages for the SAMPLE A-D buttons.
    These only trigger the banks; samples cannot be loaded or edited with Note messages. */
class SampleBankManager
{
public:
    SampleBankManager (ParameterManager& p, MidiMapper& m, MidiOutputEngine& o) : params (p), mapper (m), output (o) {}

    // Any thread
    void press (int bank)                          { push ({ bank, true }); }
    void release (int bank)                        { push ({ bank, false }); }

    // Engine thread / core lock held
    void advance (double nowMs)
    {
        {
            const juce::ScopedLock sl (lock);
            working.swap (events);
        }
        for (const auto& e : working)
            handle (e, nowMs);
        working.clear();

        for (int i = 0; i < numSampleBanks; ++i)
            if (auto& b = banks[(size_t) i]; b.offAtMs > 0 && nowMs >= b.offAtMs)
                end (i, nowMs);
    }

    void releaseAll (double nowMs)                 { for (int i = 0; i < numSampleBanks; ++i) end (i, nowMs); }

    std::array<SampleBankSettings, numSampleBanks> settings;

    juce::var toVar() const
    {
        juce::Array<juce::var> list;
        for (const auto& s : settings)
            list.add (json::Object().set ("velocity", s.velocity).set ("mode", (int) s.mode).set ("gateMs", s.gateMs));
        return list;
    }

    void fromVar (const juce::var& v)
    {
        for (int i = 0; i < numSampleBanks; ++i)
        {
            const auto o = v.isArray() && i < v.size() ? v[i] : juce::var();
            settings[(size_t) i] = { json::integer (o, "velocity", 100, 1, 127),
                                     (TriggerMode) json::integer (o, "mode", 0, 0, 2),
                                     json::integer (o, "gateMs", 120, 10, 5000) };
        }
    }

private:
    struct Event { int bank; bool down; };
    struct Bank { std::optional<juce::MidiMessage> off; bool sounding = false; double offAtMs = 0; };

    void push (Event e)
    {
        if (juce::isPositiveAndBelow (e.bank, numSampleBanks))
        {
            const juce::ScopedLock sl (lock);
            events.push_back (e);
        }
    }

    void handle (Event e, double nowMs)
    {
        auto& b = banks[(size_t) e.bank];
        const auto mode = settings[(size_t) e.bank].mode;

        if (e.down)
        {
            if (mode == TriggerMode::toggle && b.sounding)
                end (e.bank, nowMs);
            else
                begin (e.bank, nowMs);
        }
        else if (mode == TriggerMode::momentary && b.sounding)
        {
            end (e.bank, nowMs);
        }
    }

    void begin (int i, double nowMs)
    {
        end (i, nowMs);                            // never leaves an unpaired Note On
        auto& b = banks[(size_t) i];
        const auto id = sampleControl (i);
        const auto& s = settings[(size_t) i];

        if (auto on = mapper.toMidi (id, 1.0f, s.velocity))
        {
            output.send (*on, nowMs);
            // The matching "off" is fixed now, so remapping while a key is held is safe.
            b.off = mapper.toMidi (id, 0.0f);
        }
        b.sounding = true;
        b.offAtMs = s.mode == TriggerMode::oneShot ? nowMs + s.gateMs : 0;
        params.set (id, 1.0f, Origin::user);
        params.takeDirty (id);
    }

    void end (int i, double nowMs)
    {
        auto& b = banks[(size_t) i];
        if (! b.sounding)
            return;
        if (b.off)
            output.send (*b.off, nowMs);
        b = {};
        params.set (sampleControl (i), 0.0f, Origin::user);
        params.takeDirty (sampleControl (i));
    }

    ParameterManager& params;
    MidiMapper& mapper;
    MidiOutputEngine& output;
    juce::CriticalSection lock;
    std::vector<Event> events, working;
    std::array<Bank, numSampleBanks> banks;
};
}
