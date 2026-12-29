#pragma once
#include <juce_core/juce_core.h>

/** Tolerant JSON helpers: damaged or hand-edited files give defaults, never invalid state. */
namespace kp3::json
{
inline double number (const juce::var& o, const char* key, double fallback, double lo, double hi)
{
    const auto v = o.getProperty (key, {});
    if (! (v.isDouble() || v.isInt() || v.isInt64()))
        return fallback;
    const auto d = (double) v;
    return std::isfinite (d) ? juce::jlimit (lo, hi, d) : fallback;
}

inline int integer (const juce::var& o, const char* key, int fallback, int lo, int hi)
{
    return juce::roundToInt (number (o, key, fallback, lo, hi));
}

inline bool boolean (const juce::var& o, const char* key, bool fallback)
{
    const auto v = o.getProperty (key, {});
    return v.isBool() || v.isInt() ? (bool) v : fallback;
}

inline juce::String string (const juce::var& o, const char* key, const juce::String& fallback = {})
{
    const auto v = o.getProperty (key, {});
    return v.isString() ? v.toString() : fallback;
}

/** Small builder: Object().set("a", 1).set("b", x) converts to juce::var. */
class Object
{
public:
    Object& set (const char* key, const juce::var& v)  { object->setProperty (key, v); return *this; }
    operator juce::var() const                         { return juce::var (object.get()); }
private:
    juce::DynamicObject::Ptr object { new juce::DynamicObject() };
};
}
