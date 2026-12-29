#include "PresetManager.h"

namespace kp3
{
juce::Result writeJson (const juce::File& f, const juce::var& v)
{
    if (const auto r = f.getParentDirectory().createDirectory(); r.failed())
        return r;
    juce::TemporaryFile temp (f);
    if (! temp.getFile().replaceWithText (juce::JSON::toString (v)) || ! temp.overwriteTargetFileWithTemporary())
        return juce::Result::fail ("Could not write " + f.getFullPathName());
    return juce::Result::ok();
}

juce::String PresetManager::cleanName (const juce::String& n)
{
    auto s = juce::File::createLegalFileName (n.trim()).substring (0, 60).trim();
    while (s.startsWithChar ('.')) s = s.substring (1);
    return s.isEmpty() ? "Preset" : s;
}

juce::StringArray PresetManager::list (Kind k) const
{
    juce::StringArray names;
    for (const auto& f : folder (k).findChildFiles (juce::File::findFiles, false, "*.json"))
        names.add (f.getFileNameWithoutExtension());
    names.sortNatural();
    return names;
}

juce::String PresetManager::freeName (Kind k, const juce::String& wanted) const
{
    auto name = cleanName (wanted);
    for (int i = 2; exists (k, name); ++i)
        name = cleanName (wanted) + " " + juce::String (i);
    return name;
}

juce::Result PresetManager::save (Kind k, const juce::String& name, const juce::var& data)
{
    return writeJson (file (k, name), json::Object().set ("format", tag (k)).set ("version", 1).set ("data", data));
}

juce::Result PresetManager::readFile (Kind k, const juce::File& f, juce::var& data)
{
    if (! f.existsAsFile())
        return juce::Result::fail ("File not found: " + f.getFileName());
    if (f.getSize() > 32 * 1024 * 1024)
        return juce::Result::fail ("File is too large to be a preset");

    juce::var root;
    if (const auto r = juce::JSON::parse (f.loadFileAsString(), root); r.failed())
        return juce::Result::fail ("Not a valid JSON file: " + r.getErrorMessage());
    if (json::string (root, "format") != tag (k))
        return juce::Result::fail (juce::String ("This is not a ") + (k == Kind::controller ? "controller" : "performance") + " preset");
    if (json::integer (root, "version", 0, 0, 1000000) > 1)
        return juce::Result::fail ("The preset was made by a newer version of this application");

    data = root.getProperty ("data", {});
    return data.isObject() ? juce::Result::ok() : juce::Result::fail ("The preset contains no data");
}

juce::Result PresetManager::load (Kind k, const juce::String& name, juce::var& data) const
{
    return readFile (k, file (k, name), data);
}

juce::Result PresetManager::rename (Kind k, const juce::String& from, const juce::String& to)
{
    const auto target = file (k, to);
    if (target == file (k, from))  return juce::Result::ok();
    if (target.existsAsFile())     return juce::Result::fail ("A preset with this name already exists");
    return file (k, from).moveFileTo (target) ? juce::Result::ok() : juce::Result::fail ("Could not rename the preset");
}

juce::Result PresetManager::duplicate (Kind k, const juce::String& name, juce::String& newName)
{
    newName = freeName (k, name);
    return file (k, name).copyFileTo (file (k, newName)) ? juce::Result::ok() : juce::Result::fail ("Could not duplicate the preset");
}

juce::Result PresetManager::remove (Kind k, const juce::String& name)
{
    const auto f = file (k, name);
    return f.existsAsFile() && (f.moveToTrash() || f.deleteFile()) ? juce::Result::ok() : juce::Result::fail ("Could not delete the preset");
}

juce::Result PresetManager::importFile (Kind k, const juce::File& f, juce::String& newName)
{
    juce::var data;
    if (const auto r = readFile (k, f, data); r.failed())
        return r;
    newName = freeName (k, f.getFileNameWithoutExtension());
    return save (k, newName, data);
}

juce::Result PresetManager::exportFile (Kind k, const juce::String& name, const juce::File& destination) const
{
    return file (k, name).copyFileTo (destination) ? juce::Result::ok() : juce::Result::fail ("Could not export the preset");
}
}
