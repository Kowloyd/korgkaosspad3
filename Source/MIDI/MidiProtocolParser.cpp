#include "MidiProtocolParser.h"

namespace kp3::MidiProtocolParser
{
ParsedMessage parse (const juce::MidiMessage& m) noexcept
{
    ParsedMessage p;
    if (m.getRawDataSize() < 1)
        return p;

    p.channel = m.getChannel();

    // A Note On with velocity 0 is a Note Off by definition; JUCE's default handling covers it.
    if (m.isNoteOn())             { p.kind = MessageKind::noteOn;  p.number = m.getNoteNumber(); p.value = m.getVelocity(); }
    else if (m.isNoteOff())       { p.kind = MessageKind::noteOff; p.number = m.getNoteNumber(); p.value = m.getVelocity(); }
    else if (m.isController())    { p.kind = MessageKind::controlChange; p.number = m.getControllerNumber(); p.value = m.getControllerValue(); }
    else if (m.isProgramChange()) { p.kind = MessageKind::programChange; p.number = m.getProgramChangeNumber(); }
    else if (m.isMidiClock())     p.kind = MessageKind::clock;
    else if (m.isMidiStart())     p.kind = MessageKind::start;
    else if (m.isMidiStop())      p.kind = MessageKind::stop;
    else if (m.isMidiContinue())  p.kind = MessageKind::continue_;
    else if (m.isActiveSense())   p.kind = MessageKind::activeSense;
    else if (m.isSysEx())         p.kind = MessageKind::sysex;

    return p;
}

SysExInfo parseSysEx (const juce::MidiMessage& m)
{
    SysExInfo s;
    const auto* d = m.getSysExData();
    const auto n = m.getSysExDataSize();
    if (! m.isSysEx() || n < 1)
        return s;

    if (d[0] == 0x7E && n >= 5 && d[2] == 0x06 && d[3] == 0x02)
    {
        s.isIdentityReply = true;
        s.manufacturer = d[4];
        s.isKorg = d[4] == 0x42;
        s.description = "Identity Reply";
        if (s.isKorg && n >= 13)
            s.description << " (Korg, family " << juce::String::toHexString (d + 5, 2)
                          << ", member " << juce::String::toHexString (d + 7, 2)
                          << ", version " << juce::String::toHexString (d + 9, 4) << ")";
        else
            s.description << " (manufacturer " << juce::String::toHexString ((int) d[4]) << "H)";
        return s;
    }

    s.manufacturer = d[0];
    s.isKorg = d[0] == 0x42;
    s.description = (s.isKorg ? juce::String ("Korg SysEx, ") : juce::String ("SysEx, ")) + juce::String (n + 2) + " bytes";
    return s;
}

juce::MidiMessage identityRequest()
{
    const juce::uint8 d[] { 0x7E, 0x7F, 0x06, 0x01 };
    return juce::MidiMessage::createSysExMessage (d, 4);
}

std::optional<juce::MidiMessage> sysExFromHex (const juce::String& text)
{
    const auto digits = text.removeCharacters (" ,\t\r\n");
    if (digits.length() < 6 || digits.length() % 2 != 0 || ! digits.containsOnly ("0123456789abcdefABCDEF"))
        return {};

    juce::MemoryBlock bytes;
    bytes.loadFromHexString (digits);
    const auto* d = static_cast<const juce::uint8*> (bytes.getData());
    const auto n = (int) bytes.getSize();

    if (d[0] != 0xF0 || d[n - 1] != 0xF7)
        return {};
    for (int i = 1; i < n - 1; ++i)
        if (d[i] > 0x7F)
            return {};

    return juce::MidiMessage (d, n);
}

bool isValid (const juce::MidiMessage& m) noexcept
{
    const auto* d = m.getRawData();
    const auto n = m.getRawDataSize();
    if (n < 1 || d[0] < 0x80)
        return false;

    if (d[0] == 0xF0)
    {
        if (n < 3 || d[n - 1] != 0xF7) return false;
        for (int i = 1; i < n - 1; ++i)
            if (d[i] > 0x7F) return false;
        return true;
    }

    if (d[0] >= 0xF8)
        return n == 1;

    if (n != juce::MidiMessage::getMessageLengthFromFirstByte (d[0]))
        return false;
    for (int i = 1; i < n; ++i)
        if (d[i] > 0x7F) return false;
    return true;
}

juce::String toHex (const juce::MidiMessage& m, int maxBytes)
{
    const auto n = m.getRawDataSize();
    auto s = juce::String::toHexString (m.getRawData(), juce::jmin (n, maxBytes)).toUpperCase();
    return n > maxBytes ? s + " ..." : s;
}

juce::String describe (const juce::MidiMessage& m)
{
    const auto p = parse (m);
    const auto ch = "Ch " + juce::String (p.channel) + "  ";

    switch (p.kind)
    {
        case MessageKind::noteOn:        return ch + "Note On " + juce::String (p.number) + "  vel " + juce::String (p.value);
        case MessageKind::noteOff:       return ch + "Note Off " + juce::String (p.number);
        case MessageKind::controlChange: return ch + "CC " + juce::String (p.number) + " = " + juce::String (p.value);
        case MessageKind::programChange: return ch + "Program " + juce::String (p.number);
        case MessageKind::clock:         return "Clock";
        case MessageKind::start:         return "Start";
        case MessageKind::stop:          return "Stop";
        case MessageKind::continue_:     return "Continue";
        case MessageKind::activeSense:   return "Active Sensing";
        case MessageKind::sysex:         return parseSysEx (m).description;
        case MessageKind::other:         break;
    }
    return m.getRawDataSize() > 0 ? "Other " + toHex (m) : "Empty";
}
}
