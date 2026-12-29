#include "ProgramManager.h"

namespace kp3
{
juce::String ProgramManager::loadFromJson (const juce::String& text)
{
    juce::var root;
    if (const auto r = juce::JSON::parse (text, root); r.failed())
        return r.getErrorMessage();

    const auto* list = root.getProperty ("programs", {}).getArray();
    if (list == nullptr || list->size() != 128)
        return "the program list must contain exactly 128 entries";

    std::vector<EffectProgram> loaded (128);
    std::vector<bool> seen (128, false);

    for (const auto& v : *list)
    {
        const auto n = json::integer (v, "number", -1, -1, 1000);
        if (n < 0 || n > 127 || seen[(size_t) n])
            return "missing, duplicate or invalid program number " + juce::String (n);
        EffectProgram p { n, json::string (v, "code"), json::string (v, "name"), json::string (v, "category"),
                          json::string (v, "x"), json::string (v, "y") };
        if (p.name.isEmpty() || p.category.isEmpty())
            return "program " + juce::String (n) + " has no name or category";
        seen[(size_t) n] = true;
        loaded[(size_t) n] = std::move (p);
    }

    programs = std::move (loaded);
    return {};
}

juce::StringArray ProgramManager::categories() const
{
    juce::StringArray c;
    for (const auto& p : programs) c.addIfNotAlreadyThere (p.category);
    return c;
}

std::vector<int> ProgramManager::search (const juce::String& text, const juce::String& category, View view) const
{
    std::vector<int> source;
    if (view == View::recent)
        source = recent;
    else
        for (const auto& p : programs)
            if (view == View::all || isFavourite (p.number)) source.push_back (p.number);

    const auto words = juce::StringArray::fromTokens (text, " ", {});
    std::vector<int> result;
    for (auto n : source)
    {
        const auto* p = find (n);
        if (p == nullptr || (category.isNotEmpty() && p->category != category))
            continue;
        const auto haystack = p->code + " " + p->name + " " + p->category + " " + p->xAxis + " " + p->yAxis + " " + juce::String (n);
        bool match = true;
        for (const auto& w : words)
            match = match && (w.isEmpty() || haystack.containsIgnoreCase (w));
        if (match) result.push_back (n);
    }
    return result;
}

void ProgramManager::noteSelected (int n)
{
    if (find (n) == nullptr)
        return;
    recent.erase (std::remove (recent.begin(), recent.end(), n), recent.end());
    recent.insert (recent.begin(), n);
    if (recent.size() > 16) recent.resize (16);
}

juce::var ProgramManager::userDataToVar() const
{
    juce::Array<juce::var> f, r;
    for (auto n : favourites) f.add (n);
    for (auto n : recent) r.add (n);
    return json::Object().set ("favourites", f).set ("recent", r);
}

void ProgramManager::userDataFromVar (const juce::var& v)
{
    favourites.clear();
    recent.clear();
    if (const auto* f = v.getProperty ("favourites", {}).getArray())
        for (const auto& n : *f) if (find ((int) n) != nullptr) favourites.insert ((int) n);
    if (const auto* r = v.getProperty ("recent", {}).getArray())
        for (const auto& n : *r) if (find ((int) n) != nullptr && recent.size() < 16) recent.push_back ((int) n);
}
}
