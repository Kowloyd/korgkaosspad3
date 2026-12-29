#include <juce_audio_processors/juce_audio_processors.h>
#include <iostream>

/** Loads the finished VST3 file like a DAW does and exchanges MIDI with it. */
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juce;
    int failures = 0;
    const auto check = [&failures] (bool ok, const juce::String& what)
    {
        std::cout << (ok ? "ok    " : "FAIL  ") << what << std::endl;
        if (! ok) ++failures;
    };
    if (argc < 2) { std::cout << "usage: KP3HostTest <plug-in.vst3>" << std::endl; return 2; }

    // Accepts the bundle or the binary inside it (which is what CMake knows on every system).
    auto file = juce::File::getCurrentWorkingDirectory().getChildFile (juce::String::fromUTF8 (argv[1]));
    for (auto f = file; f != f.getParentDirectory(); f = f.getParentDirectory())
        if (f.isDirectory() && f.hasFileExtension ("vst3"))
            file = f;

    juce::VST3PluginFormat format;
    juce::OwnedArray<juce::PluginDescription> types;
    format.findAllTypesForFile (types, file.getFullPathName());
    check (types.size() == 1, "plug-in is found in the file");
    if (types.isEmpty()) return 1;
    std::cout << "      " << types[0]->name << " " << types[0]->version << ", " << types[0]->category << std::endl;

    juce::String error;
    auto plugin = format.createInstanceFromDescription (*types[0], 48000, 256, error);
    check (plugin != nullptr, "instance is created " + error);
    if (plugin == nullptr) return 1;
    check (plugin->acceptsMidi() && plugin->producesMidi(), "MIDI input and output are available");
    check (plugin->getTotalNumInputChannels() == 2 && plugin->getTotalNumOutputChannels() == 2, "stereo pass-through is available");
    plugin->prepareToPlay (48000, 256);

    juce::AudioBuffer<float> audio (2, 256);
    std::vector<juce::MidiMessage> received;
    const auto process = [&] (int blocks, const juce::MidiMessage* in = nullptr)
    {
        for (int i = 0; i < blocks; ++i)
        {
            juce::MidiBuffer midi;
            if (in != nullptr && i == 0) midi.addEvent (*in, 0);
            for (int c = 0; c < 2; ++c) juce::FloatVectorOperations::fill (audio.getWritePointer (c), 0.25f, 256);
            plugin->processBlock (audio, midi);
            for (const auto m : midi) received.push_back (m.getMessage());
            juce::MessageManager::getInstance()->runDispatchLoopUntil (5);
        }
    };
    process (4);
    check (juce::exactlyEqual (audio.getSample (0, 100), 0.25f) && juce::exactlyEqual (audio.getSample (1, 200), 0.25f), "audio passes through unchanged");

    juce::AudioProcessorParameter* level = nullptr;
    juce::AudioProcessorParameter* program = nullptr;
    juce::AudioProcessorParameter* depth = nullptr;
    for (auto* p : plugin->getParameters())
    {
        if (p->getName (64) == "Level Slider") level = p;
        if (p->getName (64) == "Program") program = p;
        if (p->getName (64) == "FX Depth") depth = p;
    }
    check (level != nullptr && program != nullptr && depth != nullptr, "KP3 controls are host parameters");
    if (level == nullptr || program == nullptr || depth == nullptr) return 1;

    received.clear();
    level->setValue (1.0f);
    process (20);
    const auto sent = [&received] (auto f) { return std::any_of (received.begin(), received.end(), f); };
    check (sent ([] (auto& m) { return m.isControllerOfType (93) && m.getControllerValue() == 127; }), "host automation produces CC 93");
    program->setValue (57.0f / 127.0f);
    process (20);
    check (sent ([] (auto& m) { return m.isProgramChange() && m.getProgramChangeNumber() == 57; }), "host automation produces Program Change 57");

    received.clear();
    const auto fromKp3 = juce::MidiMessage::controllerEvent (1, 94, 100);
    process (40, &fromKp3);
    check (juce::roundToInt (depth->getValue() * 127.0f) == 100, "CC 94 from the KP3 reaches the host parameter");
    check (! sent ([] (auto& m) { return m.isControllerOfType (94); }), "feedback is not sent back");

    juce::MemoryBlock state;
    plugin->getStateInformation (state);
    check (state.getSize() > 100, "state is saved");
    {
        std::unique_ptr<juce::AudioProcessorEditor> editor (plugin->createEditorAndMakeActive());
        check (editor != nullptr && editor->getWidth() >= 1000, "editor opens");
        process (20);
    }
    auto second = format.createInstanceFromDescription (*types[0], 48000, 256, error);
    second->setStateInformation (state.getData(), (int) state.getSize());
    juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
    bool restored = false;
    for (auto* p : second->getParameters())
        if (p->getName (64) == "Program") restored = juce::roundToInt (p->getValue() * 127.0f) == 57;
    check (restored, "state is restored in a new instance");

    plugin->releaseResources();
    second.reset();
    plugin.reset();
    std::cout << (failures == 0 ? "All host checks passed" : "Host checks FAILED") << std::endl;
    return failures == 0 ? 0 : 1;
}
