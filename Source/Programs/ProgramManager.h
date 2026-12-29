#pragma once
#include "../Utilities/Json.h"
#include <set>
#include <vector>

namespace kp3
{
struct EffectProgram
{
    int number = 0;                 // MIDI Program Change number, 0..127
    juce::String code;              // text on the KP3 display, e.g. "FLt.1"
    juce::String name, category, xAxis, yAxis;
};

/** The 128 effect programs, read from a data file, plus favourites and history. Message thread only. */
class ProgramManager
{
public:
    /** Returns an empty string on success, otherwise a description of the problem. */
    juce::String loadFromJson (const juce::String& text);

    const std::vector<EffectProgram>& all() const   { return programs; }
    const EffectProgram* find (int number) const    { return juce::isPositiveAndBelow (number, (int) programs.size()) ? &programs[(size_t) number] : nullptr; }
    juce::StringArray categories() const;

    enum class View { all, favourites, recent };
    std::vector<int> search (const juce::String& text, const juce::String& category, View) const;

    bool isFavourite (int n) const                  { return favourites.count (n) > 0; }
    void toggleFavourite (int n)                    { if (find (n) != nullptr && favourites.erase (n) == 0) favourites.insert (n); }
    void noteSelected (int n);

    juce::var userDataToVar() const;
    void userDataFromVar (const juce::var&);

private:
    std::vector<EffectProgram> programs;
    std::set<int> favourites;
    std::vector<int> recent;        // newest first
};
}
