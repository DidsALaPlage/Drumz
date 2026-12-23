#pragma once

#include "Presets.h"
#include "Theme.h"

#include <functional>
#include <vector>

namespace drumz
{
struct LibraryCallbacks
{
    std::function<void (int presetIndex)> onPresetSelected;
    std::function<void()> onSave;
    std::function<void()> onSaveAs;
    std::function<void()> onDelete;
    std::function<void()> onRevealFolder;
};

class LibraryPanel : public juce::Component, private juce::ListBoxModel
{
public:
    LibraryPanel (PresetLibrary& libraryToUse, LibraryCallbacks callbacks);

    void refresh (int newCurrentPresetIndex, bool scrollToCurrent);
    int getCurrentPresetIndex() const noexcept { return currentPresetIndex; }

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Row
    {
        bool header = false;
        int presetIndex = -1;
        juce::String label;
    };

    int getNumRows() override;
    void paintListBoxItem (int rowNumber, juce::Graphics& g, int width, int height, bool rowIsSelected) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override;

    void rebuildRows();
    void updateButtonStates();
    bool matchesFilter (const Preset& preset) const;

    PresetLibrary& library;
    LibraryCallbacks callbacks;
    juce::TextEditor search;
    juce::ListBox list;
    juce::TextButton saveButton;
    juce::TextButton saveAsButton;
    juce::TextButton deleteButton;
    juce::TextButton folderButton;

    static constexpr int kPanelPadding = 10;

    std::vector<Row> rows;
    int currentPresetIndex = -1;
    int currentRow = -1;
    int factoryCount = 0;
    int userCount = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LibraryPanel)
};
} // namespace drumz
