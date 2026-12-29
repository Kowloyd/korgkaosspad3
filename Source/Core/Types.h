#pragma once
#include <juce_core/juce_core.h>
#include <array>
#include <optional>

namespace kp3
{
/** Every KP3 control that the factory MIDI implementation exposes. */
enum class ControlId : int
{
    padX, padY, padTouch, level, fxDepth, hold, program,
    sampleA, sampleB, sampleC, sampleD
};

inline constexpr int numControls = 11;
inline constexpr int numSampleBanks = 4;

/** Who caused a value change. Hardware-originated changes are never transmitted back. */
enum class Origin : int { none, user, hardware, automation, preset, host };

struct ControlInfo
{
    ControlId id;
    const char* key;      // stable identifier used in JSON files
    const char* name;     // user-facing name
    bool continuous;      // false: on/off control
};

inline constexpr std::array<ControlInfo, numControls> controlTable {{
    { ControlId::padX,     "padX",     "Pad X",        true  },
    { ControlId::padY,     "padY",     "Pad Y",        true  },
    { ControlId::padTouch, "padTouch", "Pad Touch",    false },
    { ControlId::level,    "level",    "Level Slider", true  },
    { ControlId::fxDepth,  "fxDepth",  "FX Depth",     true  },
    { ControlId::hold,     "hold",     "Hold",         false },
    { ControlId::program,  "program",  "Program",      true  },
    { ControlId::sampleA,  "sampleA",  "Sample A",     false },
    { ControlId::sampleB,  "sampleB",  "Sample B",     false },
    { ControlId::sampleC,  "sampleC",  "Sample C",     false },
    { ControlId::sampleD,  "sampleD",  "Sample D",     false },
}};

constexpr int index (ControlId id) noexcept                 { return static_cast<int> (id); }
constexpr const ControlInfo& info (ControlId id) noexcept   { return controlTable[(size_t) index (id)]; }
constexpr ControlId sampleControl (int bank) noexcept       { return static_cast<ControlId> (index (ControlId::sampleA) + bank); }
constexpr bool isSample (ControlId id) noexcept             { return index (id) >= index (ControlId::sampleA); }

/** Clamps to 0..1; NaN and infinities become 0 so they can never reach the MIDI port. */
inline float sanitise (float v) noexcept   { return std::isfinite (v) ? juce::jlimit (0.0f, 1.0f, v) : 0.0f; }
inline int   toMidi7   (float v) noexcept  { return juce::jlimit (0, 127, juce::roundToInt (sanitise (v) * 127.0f)); }
inline float fromMidi7 (int v) noexcept    { return (float) juce::jlimit (0, 127, v) / 127.0f; }
}
