#pragma once
#include "Page.h"

namespace kp3::gui
{
/** Page 5: connection, transmission, pad, sample banks, presets and diagnostics. */
class SettingsPage final : public Page, private juce::ListBoxModel
{
public:
    SettingsPage (ApplicationCore&, std::function<void()> settingsReplaced, std::function<void()> scaleChanged);
    void update() override;
    void reload() override;
    void resized() override;
    void paint (juce::Graphics&) override;

    enum class Tab { connection, pad, presets, diagnostics };
    void show (Tab);

private:
    void refreshPorts();
    void readControls();
    void presetAction (int);
    void refreshPresets();
    void askName (const juce::String& title, const juce::String& initial, std::function<void (juce::String)>);
    void report (const juce::Result&, const juce::String& success);
    bool usesDirectPorts() const { return core.getRoute() == Route::directPorts; }

    int getNumRows() override                               { return (int) log.size(); }
    void paintListBoxItem (int, juce::Graphics&, int, int, bool) override;

    struct Section { juce::String title; juce::Rectangle<int> bounds; Tab tab; };
    std::vector<Section> sections;
    std::vector<std::pair<juce::Component*, Tab>> members;
    void own (juce::Component& c, Tab t)                    { addChildComponent (c); members.push_back ({ &c, t }); }

    Tab tab = Tab::connection;
    std::array<LitButton, 4> tabs;
    std::function<void()> settingsReplaced, scaleChanged;
    bool updating = false;

    // connection
    juce::ComboBox route, inputPort, outputPort, clockSource;
    Text routeLabel { "MIDI routing" }, inLabel { "MIDI input (from KP3)" }, outLabel { "MIDI output (to KP3)" }, clockLabel { "Tempo source" },
         bpmLabel { "Internal tempo (BPM)" }, statusText { {}, 17, colours::text, true }, lastIn, lastOut, testResult, routeNote;
    LitButton rescan { "Rescan ports" }, autoFind { "Find KP3" }, test { "Test connection" }, resend { "Resend state" };
    juce::Slider bpm;
    juce::ToggleButton sendClock { "Send MIDI Clock to the KP3" };
    std::vector<PortInfo> inList, outList;

    // pad and transmission
    juce::Slider interval, threshold, settle, smoothing, sensitivity, rangeX, rangeY;
    Text intervalLabel { "Shortest interval between messages (ms)" }, thresholdLabel { "Smallest change (MIDI steps)" }, settleLabel { "Pause after Program Change (ms)" },
         smoothingLabel { "Smoothing (ms)" }, sensitivityLabel { "Sensitivity" }, rangeXLabel { "Active area, left to right" }, rangeYLabel { "Active area, bottom to top" };
    juce::ToggleButton invertX { "Invert X" }, invertY { "Invert Y" }, holdPosition { "Keep position after release" };
    std::array<Text, numSampleBanks> bankLabels;
    std::array<juce::ComboBox, numSampleBanks> bankMode;
    std::array<juce::Slider, numSampleBanks> bankVelocity, bankGate;
    std::array<juce::ToggleButton, 5> filterIn, filterOut;
    Text filterInLabel { "Receive", 13.5f, colours::text, true }, filterOutLabel { "Send", 13.5f, colours::text, true },
         velocityLabel { "Velocity", 12.5f }, gateLabel { "One-shot length (ms)", 12.5f }, modeLabel { "Trigger mode", 12.5f };

    // presets
    LitButton controllerKind { "Controller presets" }, performanceKind { "Performance presets" };
    PresetManager::Kind kind = PresetManager::Kind::performance;
    struct Names final : juce::ListBoxModel
    {
        juce::StringArray items;
        std::function<void()> onDoubleClick;
        int getNumRows() override { return items.size(); }
        void paintListBoxItem (int, juce::Graphics&, int, int, bool) override;
        void listBoxItemDoubleClicked (int, const juce::MouseEvent&) override { if (onDoubleClick) onDoubleClick(); }
    } presetNames;
    juce::ListBox presetList { {}, &presetNames };
    std::array<LitButton, 8> presetButtons;
    LitButton factory { "Reset configuration to factory" };
    Text presetHelp { {}, 13.5f }, presetStatus { {}, 14, colours::accent }, presetEmpty { "No presets saved yet. Choose Save to keep the current state.", 14 },
         scaleLabel { "Interface size" };
    juce::ComboBox scale;
    std::unique_ptr<juce::FileChooser> chooser;

    // diagnostics
    juce::ListBox logList { {}, this };
    std::vector<DiagnosticsEngine::Entry> log;
    juce::uint64 logSerial = 0;
    Text counters;
    LitButton clearLog { "Clear" }, copyLog { "Copy log" }, sendSysex { "Send" };
    juce::TextEditor sysex;
    Text sysexLabel { "Send a System Exclusive message (hex, F0 ... F7)" }, sysexStatus { {}, 13.5f, colours::warning };
};
}
