#pragma once
#include "Page.h"

namespace kp3::gui
{
/** Page 2: the 128 effect programs. */
class BrowserPage final : public Page, private juce::ListBoxModel
{
public:
    explicit BrowserPage (ApplicationCore&);
    void update() override;
    void reload() override                          { refresh(); }
    void resized() override;
    void paint (juce::Graphics&) override;

private:
    int getNumRows() override                       { return (int) shown.size(); }
    void paintListBoxItem (int, juce::Graphics&, int, int, bool) override;
    void listBoxItemClicked (int, const juce::MouseEvent&) override;
    void returnKeyPressed (int row) override        { select (row); }
    void select (int row);
    void refresh();
    void setView (ProgramManager::View);

    juce::TextEditor search;
    LitButton all { "All" }, favourites { "Favourites" }, recent { "Recent" };
    std::vector<std::unique_ptr<LitButton>> categories;
    juce::String category;
    ProgramManager::View view = ProgramManager::View::all;
    juce::ListBox list { {}, this };
    std::vector<int> shown;
    Text count, empty { "Nothing matches. Clear the search or choose another category.", 14.5f };
    juce::Rectangle<int> listPanel, sidePanel;
    int current = -2;
};
}
