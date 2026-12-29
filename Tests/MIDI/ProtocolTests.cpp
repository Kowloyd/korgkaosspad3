#include "../VirtualKp3.h"
#include <BinaryData.h>

using namespace kp3;
juce::String Rig::programsJson() { return juce::String::fromUTF8 (BinaryData::kp3_programs_json, BinaryData::kp3_programs_jsonSize); }

struct ProtocolTests final : juce::UnitTest
{
    ProtocolTests() : UnitTest ("MIDI protocol", "KP3") {}

    void bytes (std::optional<juce::MidiMessage> m, std::initializer_list<int> expected)
    {
        expect (m.has_value());
        if (! m) return;
        expectEquals (m->getRawDataSize(), (int) expected.size());
        int i = 0;
        for (auto b : expected) expectEquals ((int) m->getRawData()[i++], b);
    }

    void runTest() override
    {
        MidiMapper map;

        beginTest ("Factory assignments produce the documented bytes");
        bytes (map.toMidi (ControlId::padX, 1.0f),     { 0xB0, 12, 127 });
        bytes (map.toMidi (ControlId::padY, 0.0f),     { 0xB0, 13, 0 });
        bytes (map.toMidi (ControlId::padTouch, 1.0f), { 0xB0, 92, 127 });
        bytes (map.toMidi (ControlId::level, 0.5f),    { 0xB0, 93, 64 });
        bytes (map.toMidi (ControlId::fxDepth, 1.0f),  { 0xB0, 94, 127 });
        bytes (map.toMidi (ControlId::hold, 1.0f),     { 0xB0, 95, 127 });
        bytes (map.toMidi (ControlId::sampleA, 1.0f, 100), { 0x90, 36, 100 });
        bytes (map.toMidi (ControlId::sampleD, 1.0f, 1),   { 0x90, 39, 1 });
        bytes (map.toMidi (ControlId::sampleB, 0.0f),  { 0x80, 37, 64 });
        for (int p = 0; p < 128; ++p)
            bytes (map.toMidi (ControlId::program, fromMidi7 (p)), { 0xC0, p });

        beginTest ("Channel, range, inversion and disabling");
        map.setGlobalChannel (10);
        bytes (map.toMidi (ControlId::padX, 1.0f), { 0xB9, 12, 127 });
        auto m = map.get (ControlId::padX);
        m.channel = 3; m.number = 20; m.minimum = 10; m.maximum = 90; m.invert = true;
        map.set (ControlId::padX, m);
        bytes (map.toMidi (ControlId::padX, 1.0f), { 0xB2, 20, 10 });
        bytes (map.toMidi (ControlId::padX, 0.0f), { 0xB2, 20, 90 });
        m.enabled = false;
        map.set (ControlId::padX, m);
        expect (! map.toMidi (ControlId::padX, 0.5f).has_value());
        m.enabled = true; m.minimum = 300; m.maximum = -5; m.number = 999; m.channel = 77;
        map.set (ControlId::padX, m);
        expect (map.get (ControlId::padX).number == 127 && map.get (ControlId::padX).channel == 16);
        expect (map.get (ControlId::padX).minimum == 0 && map.get (ControlId::padX).maximum == 127);
        map.resetToFactory();
        map.setGlobalChannel (1);

        beginTest ("Every 7-bit value survives a round trip");
        for (int v = 0; v < 128; ++v)
        {
            const auto hits = map.fromMidi (MidiProtocolParser::parse (juce::MidiMessage::controllerEvent (1, 12, v)));
            expectEquals ((int) hits.size(), 1);
            bytes (map.toMidi (ControlId::padX, hits[0].value), { 0xB0, 12, v });
        }
        expect (map.fromMidi (MidiProtocolParser::parse (juce::MidiMessage::controllerEvent (2, 12, 5))).empty(), "other channel ignored");

        beginTest ("Note On with velocity 0 is a Note Off");
        const auto off = map.fromMidi (MidiProtocolParser::parse (juce::MidiMessage (0x90, 36, 0)));
        expect (off.size() == 1 && off[0].id == ControlId::sampleA && off[0].value < 0.5f);

        beginTest ("NaN and out-of-range values never reach a message");
        bytes (map.toMidi (ControlId::padX, std::numeric_limits<float>::quiet_NaN()), { 0xB0, 12, 0 });
        bytes (map.toMidi (ControlId::padX, 7.0f), { 0xB0, 12, 127 });

        beginTest ("Conflicts are reported");
        auto y = map.get (ControlId::padY);
        y.number = 12;
        expect (map.conflictsWith (ControlId::padY, y) == std::vector<ControlId> { ControlId::padX });
        y.channel = 5;
        expect (map.conflictsWith (ControlId::padY, y).empty(), "different channel is no conflict");

        beginTest ("SysEx framework");
        using namespace MidiProtocolParser;
        expect (sysExFromHex ("F0 7E 7F 06 01 F7").has_value());
        for (auto* bad : { "", "F0", "F0 80 F7", "90 24 64", "F0 01 02", "F0 xx F7", "F0 0 F7" })
            expect (! sysExFromHex (bad).has_value(), bad);
        expect (isValid (identityRequest()));
        const juce::uint8 reply[] { 0x7E, 0, 6, 2, 0x42, 1, 2, 3, 4, 0, 0, 1, 0 };
        const auto s = parseSysEx (juce::MidiMessage::createSysExMessage (reply, 13));
        expect (s.isIdentityReply && s.isKorg);
        const juce::uint8 badCC[] { 0xB0, 12, 200 };
        expect (! isValid (juce::MidiMessage (badCC, 3)));

        beginTest ("Effect list: 128 documented programs");
        ProgramManager pm;
        expectEquals (pm.loadFromJson (Rig::programsJson()), juce::String());
        expectEquals ((int) pm.all().size(), 128);
        expectEquals (pm.find (0)->code, juce::String ("FLt.1"));
        expectEquals (pm.find (127)->code, juce::String ("Voc.4"));
        juce::StringArray codes;
        for (const auto& p : pm.all()) codes.addIfNotAlreadyThere (p.code);
        expectEquals (codes.size(), 128, "codes are unique");
        expectEquals ((int) pm.search ("ping pong", {}, ProgramManager::View::all).size(), 1);
        expectEquals ((int) pm.search ({}, "Vocoder", ProgramManager::View::all).size(), 4);
        expect (pm.loadFromJson ("{\"programs\":[]}").isNotEmpty() && pm.all().size() == 128, "bad data keeps the old list");
    }
};
static ProtocolTests protocolTests;
