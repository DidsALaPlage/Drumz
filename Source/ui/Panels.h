#pragma once

#include "Export.h"
#include "Widgets.h"

#include <functional>
#include <vector>

namespace drumz
{
class ScopePanel : public juce::Component
{
public:
    ScopePanel (ScopeData& data, juce::Colour accentColour);

    void setStatus (juce::String newStatus, juce::Colour statusColour);
    void setAudioAvailable (bool available);
    void refreshScope();

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int preferredHeight = 200;

private:
    ScopeComponent scope;
    juce::String status;
    juce::Colour statusColour;
    juce::Colour accent;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ScopePanel)
};

class ExportPanel : public juce::Component, private juce::ListBoxModel
{
public:
    ExportPanel (ExportOptions initialOptions,
                 std::function<void()> onOptionsChangedCallback,
                 std::function<void()> onExportCurrentCallback,
                 std::function<void()> onExportAllCallback,
                 std::function<void()> onAddCurrentCallback,
                 std::function<void()> onExportQueueCallback,
                 std::function<void()> onQueueChangedCallback);

    ExportOptions getOptions() const noexcept { return options; }
    void setOptions (const ExportOptions& newOptions);
    void setStatus (juce::String newStatus, juce::Colour colour);

    /** Adds a snapshot to the in-memory export list. There is no upper limit. */
    void addQueuedSound (const juce::String& name, const ParamSnapshot& params);
    const std::vector<QueuedSound>& getQueuedSounds() const noexcept { return queue; }
    int getQueueSize() const noexcept { return static_cast<int> (queue.size()); }

    /** Optional shared base name for export-list files. Empty means use each sound's name. */
    juce::String getExportBaseName() const { return exportBaseName; }
    void setExportBaseName (const juce::String& newBaseName);

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int preferredHeight = 514;

private:
    // ListBoxModel
    int getNumRows() override;
    void paintListBoxItem (int rowNumber, juce::Graphics& g, int width, int height, bool rowIsSelected) override;
    void selectedRowsChanged (int lastRowSelected) override;

    void optionsChanged();
    void removeSelectedQueueItem();
    void clearQueue();
    void updateQueueButtons();
    void generateRandomBaseName();
    void clearBaseName();
    void updateBaseButtons();

    static int rateIndexFor (double sampleRate) noexcept;
    static int bitIndexFor (int bitDepth, bool floatingPoint) noexcept;
    static int channelIndexFor (bool stereo) noexcept;
    static int normalizeIndexFor (NormalizeMode mode) noexcept;

    ExportOptions options;
    std::function<void()> onOptionsChanged;
    std::function<void()> onExportCurrent;
    std::function<void()> onExportAll;
    std::function<void()> onAddCurrent;
    std::function<void()> onExportQueue;
    std::function<void()> onQueueChanged;

    SegmentedControl rateControl;
    SegmentedControl bitControl;
    SegmentedControl channelControl;
    SegmentedControl normalizeControl;
    juce::TextButton exportButton;
    juce::TextButton exportAllButton;

    std::vector<QueuedSound> queue;
    juce::ListBox queueList;
    int selectedQueueRow = -1;
    juce::TextButton removeQueueButton;
    juce::TextButton clearQueueButton;
    juce::TextButton addCurrentButton;
    juce::TextButton exportListButton;

    juce::String exportBaseName;
    juce::Random baseNameRandom;
    juce::TextButton randomBaseButton;
    juce::TextButton clearBaseButton;

    juce::String status;
    juce::Colour statusColour { theme::muted };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExportPanel)
};
} // namespace drumz
