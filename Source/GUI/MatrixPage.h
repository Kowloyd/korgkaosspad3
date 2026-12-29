#pragma once
#include "Page.h"

namespace kp3::gui
{
/** Page 3: the complete, editable mapping table. */
class MatrixPage final : public Page
{
public:
    explicit MatrixPage (ApplicationCore&);
    ~MatrixPage() override;
    void update() override;
    void reload() override;
    void resized() override;
    void paint (juce::Graphics&) override;

private:
    struct Row;
    void rowEdited();
    juce::Rectangle<int> table;
    std::vector<std::unique_ptr<Row>> rows;
    juce::ComboBox channel;
    juce::ToggleButton omni { "Receive on every channel" };
    LitButton resetAll { "Reset all to KP3 factory" };
    Text channelLabel { "Global MIDI channel", 14, colours::text }, warning { {}, 14, colours::warning, true };
};
}
