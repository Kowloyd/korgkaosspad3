#pragma once
#include "../Presets/PresetManager.h"

namespace kp3
{
/** Saves the application state when, and only when, it changed. Message thread only. */
class ConfigurationManager
{
public:
    explicit ConfigurationManager (juce::File f) : file (std::move (f)) {}

    static juce::File defaultFolder()
    {
        auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
       #if JUCE_MAC
        base = base.getChildFile ("Application Support");
       #endif
        return base.getChildFile ("KP3 Control Center");
    }

    juce::var load()
    {
        juce::var v;
        if (file.existsAsFile() && juce::JSON::parse (file.loadFileAsString(), v).failed())
        {
            file.copyFileTo (file.withFileExtension ("damaged.json"));   // keep it for inspection
            v = juce::var();
        }
        lastWritten = juce::JSON::toString (v);
        return v;
    }

    juce::Result saveIfChanged (const juce::var& state)
    {
        const auto text = juce::JSON::toString (state);
        if (text == lastWritten)
            return juce::Result::ok();
        const auto r = writeJson (file, state);
        if (r.wasOk()) lastWritten = text;
        return r;
    }

private:
    juce::File file;
    juce::String lastWritten;
};
}
