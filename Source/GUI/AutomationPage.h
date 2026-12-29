#pragma once
#include "Page.h"

namespace kp3::gui
{
/** Page 4: drawing, recording, editing and playing XY movements. */
class AutomationPage final : public Page, private juce::ListBoxModel
{
public:
    explicit AutomationPage (ApplicationCore&);
    void update() override;
    void reload() override;
    void resized() override;
    void paint (juce::Graphics&) override;

private:
    /** Shows the selected pattern. Draw mode replaces it; Edit mode moves, adds and removes points. */
    struct Canvas final : juce::Component
    {
        explicit Canvas (AutomationPage& p) : page (p) {}
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;

        juce::Rectangle<float> area() const               { return getLocalBounds().toFloat().reduced (12.0f); }
        juce::Point<float> toPixels (float x, float y) const;
        juce::Point<float> toUnits (juce::Point<float>) const;
        int pointAt (juce::Point<float>) const;

        AutomationPage& page;
        bool drawMode = true;
        std::vector<juce::Point<float>> drawing;
        int dragged = -1;
        std::optional<AutomationPattern> pattern;          // copy for painting
        std::optional<juce::Point<float>> playhead;
        Interpolation interpolation = Interpolation::linear;
    };

    int getNumRows() override                              { return names.size(); }
    void paintListBoxItem (int, juce::Graphics&, int, int, bool) override;
    void selectedRowsChanged (int) override;
    void changePattern (const std::function<void (AutomationPattern&)>&);
    void refreshPattern();
    void importPattern();
    void exportPattern();
    void renamePattern();
    void setDrawMode (bool);

    Canvas canvas { *this };
    juce::StringArray names;
    juce::ListBox list { {}, this };
    LitButton drawButton { "Draw" }, editButton { "Edit points" }, closeButton { "Close loop" };
    LitButton play { "Play" }, pause { "Pause" }, stop { "Stop" }, record { "Record", colours::danger };
    LitButton rename { "Rename" }, duplicate { "Duplicate" }, remove { "Delete" }, import { "Import" }, exporter { "Export" };
    juce::ToggleButton loop { "Loop" }, sync { "Sync to tempo" }, touch { "Send Pad Touch while playing" }, follow { "Follow Start / Stop" };
    juce::Slider speed, beats, seconds;
    juce::ComboBox interpolation;
    Text hint, speedLabel { "Speed" }, beatsLabel { "Length (beats)" }, secondsLabel { "Length (seconds)" }, shapeLabel { "Interpolation" },
         emptyList { "Draw on the canvas or press Record to make the first pattern.", 13.5f };
    juce::Rectangle<int> libraryPanel, settingsPanel;
    std::unique_ptr<juce::FileChooser> chooser;
    bool updating = false;
};
}
