#pragma once
#include "../Core/Types.h"
#include <juce_audio_basics/juce_audio_basics.h>

namespace kp3
{
enum class MessageKind { other, noteOn, noteOff, controlChange, programChange, clock, start, stop, continue_, sysex, activeSense };

struct ParsedMessage
{
    MessageKind kind = MessageKind::other;
    int channel = 0;    // 1..16; 0 for system messages
    int number = 0;     // CC, note or program number
    int value = 0;      // CC value or velocity
};

struct SysExInfo
{
    bool isIdentityReply = false;
    bool isKorg = false;          // manufacturer ID 42H
    int  manufacturer = -1;
    juce::String description;
};

/** Stateless translation between bytes and protocol-level messages. */
namespace MidiProtocolParser
{
    ParsedMessage parse (const juce::MidiMessage&) noexcept;

    /** Reads the envelope of a System Exclusive message.
        KP3-specific payloads are deliberately not interpreted: no verified public format exists. */
    SysExInfo parseSysEx (const juce::MidiMessage&);

    /** Universal (MIDI standard, not KP3-specific) Identity Request. */
    juce::MidiMessage identityRequest();

    /** Accepts "F0 .. F7" hex text. Returns nothing unless it is one well-formed SysEx message. */
    std::optional<juce::MidiMessage> sysExFromHex (const juce::String& hexText);

    /** Checks length, status byte and that every data byte is 7-bit. */
    bool isValid (const juce::MidiMessage&) noexcept;

    juce::String describe (const juce::MidiMessage&);
    juce::String toHex (const juce::MidiMessage&, int maxBytes = 24);
}
}
