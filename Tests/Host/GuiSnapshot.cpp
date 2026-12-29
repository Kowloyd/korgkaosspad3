#include "../../Source/GUI/MainComponent.h"
#include "../VirtualKp3.h"
#include <BinaryData.h>

juce::String Rig::programsJson() { return juce::String::fromUTF8 (BinaryData::kp3_programs_json, BinaryData::kp3_programs_jsonSize); }

/** Renders every page to PNG files. Usage: KP3GuiSnapshot <folder> [width height] */
struct SnapshotApp final : juce::JUCEApplication
{
    const juce::String getApplicationName() override    { return "KP3GuiSnapshot"; }
    const juce::String getApplicationVersion() override { return "1"; }

    void initialise (const juce::String&) override
    {
        const auto args = getCommandLineParameterArray();
        const auto folder = juce::File::getCurrentWorkingDirectory().getChildFile (args.isEmpty() ? juce::String ("snapshots") : args[0]);
        folder.createDirectory();
        const bool compact = args.size() >= 3;
        Rig rig;
        auto& core = *rig.core;
        kp3::gui::MainComponent main (core);
        if (compact) main.setSize (args[1].getIntValue(), args[2].getIntValue());

        const auto save = [&] (const juce::String& name)
        {
            main.refreshNow();
            const auto image = main.createComponentSnapshot (main.getLocalBounds(), true, 1.0f);
            const auto file = folder.getChildFile (name + ".png");
            file.deleteFile();
            juce::FileOutputStream out (file);
            juce::PNGImageFormat().writeImageToStream (image, out);
        };

        save ("0-first-start");
        core.selectProgram (61);
        core.params.set (kp3::ControlId::fxDepth, 0.72f, kp3::Origin::user);
        rig.ports->receive (juce::MidiMessage::controllerEvent (1, 93, 88));
        rig.ports->receive (juce::MidiMessage::noteOn (1, 37, (juce::uint8) 100));
        core.programs.toggleFavourite (3); core.programs.toggleFavourite (61);
        core.pad.memory[0] = kp3::XYPadEngine::Point { 0.2f, 0.4f };
        core.pad.memory[1] = kp3::XYPadEngine::Point { 0.8f, 0.4f };
        rig.run (100);
        core.pad.touch ({ 0.2f, 0.2f }, {});
        for (int i = 0; i < 30; ++i) { core.pad.drag ({ 0.2f + 0.016f * (float) i, 0.35f + 0.25f * std::sin ((float) i * 0.12f) }, {}); rig.run (12); main.refreshNow(); }
        save ("1-control");
        main.showPage (1); save ("2-effects");
        auto m = core.mapper.get (kp3::ControlId::hold); m.number = 94; core.setMapping (kp3::ControlId::hold, m);
        main.showPage (2); save ("3-matrix");
        core.resetMappings();
        core.pad.release ({});

        main.showPage (3); save ("4-automation-empty");
        std::vector<juce::Point<float>> path;
        for (int i = 0; i <= 400; ++i) { const auto t = (float) i * 0.0157f; path.push_back ({ 0.5f + 0.4f * std::sin (t), 0.5f + 0.38f * std::sin (2 * t) }); }
        core.automation.add (kp3::AutomationPattern::fromDrawing (path, "Figure eight"));
        core.automation.play(); rig.run (700);
        save ("4-automation");

        main.showPage (4);
        for (int t = 0; t < 4; ++t)
        {
            for (auto* c : main.getChildren())
                for (auto* child : c->getChildren())
                    if (auto* s = dynamic_cast<kp3::gui::SettingsPage*> (child)) s->show ((kp3::gui::SettingsPage::Tab) t);
            save ("5-settings-" + juce::String (t));
        }
        { const juce::ScopedLock sl (core.lock); core.learn.beginSelecting(); }
        main.showPage (0); main.refreshNow(); save ("6-learn");
        quit();
    }
    void shutdown() override {}
};
START_JUCE_APPLICATION (SnapshotApp)
