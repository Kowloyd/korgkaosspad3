#pragma once
#include "../Utilities/Json.h"

namespace kp3
{
/** Generic JSON preset files in two separate folders. Message thread only. */
class PresetManager
{
public:
    enum class Kind { controller, performance };

    explicit PresetManager (juce::File rootFolder) : root (std::move (rootFolder)) {}

    juce::StringArray list (Kind) const;
    bool exists (Kind k, const juce::String& name) const    { return file (k, name).existsAsFile(); }

    juce::Result save (Kind, const juce::String& name, const juce::var& data);
    juce::Result load (Kind, const juce::String& name, juce::var& data) const;
    juce::Result rename (Kind, const juce::String& from, const juce::String& to);
    juce::Result duplicate (Kind, const juce::String& name, juce::String& newName);
    juce::Result remove (Kind, const juce::String& name);
    juce::Result importFile (Kind, const juce::File&, juce::String& newName);
    juce::Result exportFile (Kind, const juce::String& name, const juce::File& destination) const;

    static juce::String cleanName (const juce::String&);
    static juce::Result readFile (Kind, const juce::File&, juce::var& data);

private:
    static const char* tag (Kind k)                         { return k == Kind::controller ? "kp3-controller" : "kp3-performance"; }
    juce::File folder (Kind k) const                        { return root.getChildFile (k == Kind::controller ? "Controller" : "Performance"); }
    juce::File file (Kind k, const juce::String& n) const   { return folder (k).getChildFile (cleanName (n) + ".json"); }
    juce::String freeName (Kind, const juce::String& wanted) const;

    juce::File root;
};

/** Writes through a temporary file, so a crash cannot leave a half-written document. */
juce::Result writeJson (const juce::File&, const juce::var&);
}
