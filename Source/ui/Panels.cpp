#include "Panels.h"

#include "Theme.h"

#include <cmath>

namespace drumz
{
// =============================================================================
// ScopePanel
// =============================================================================
ScopePanel::ScopePanel (ScopeData& data, juce::Colour accentColour)
    : scope (data, accentColour), statusColour (theme::muted), accent (accentColour)
{
    addAndMakeVisible (scope);
}

void ScopePanel::setStatus (juce::String newStatus, juce::Colour colour)
{
    if (status == newStatus && statusColour == colour)
        return;

    status = std::move (newStatus);
    statusColour = colour;
    repaint();
}

void ScopePanel::setAudioAvailable (bool available)
{
    scope.setAudioAvailable (available);
}

void ScopePanel::refreshScope()
{
    scope.repaint();
}

void ScopePanel::paint (juce::Graphics& g)
{
    theme::drawPanel (g, getLocalBounds());
    theme::drawSectionTitle (g, juce::Rectangle<int> (10, 9, getWidth() - 120, 22), "SIGNAL MONITOR", accent);

    if (status.isNotEmpty())
    {
        const auto statusArea = juce::Rectangle<int> (getWidth() - 132, 9, 122, 22);
        g.setColour (statusColour.withAlpha (0.85f));
        g.fillEllipse (static_cast<float> (statusArea.getX()), static_cast<float> (statusArea.getCentreY() - 2), 4.0f,
                       4.0f);

        g.setColour (statusColour);
        g.setFont (theme::uiFont (8.3f, true));
        g.drawFittedText (status, statusArea.withTrimmedLeft (9), juce::Justification::centredRight, 1, 0.65f);
    }
}

void ScopePanel::resized()
{
    scope.setBounds (10, 36, getWidth() - 20, getHeight() - 46);
}

// =============================================================================
// ExportPanel
// =============================================================================
int ExportPanel::rateIndexFor (double sampleRate) noexcept
{
    if (std::abs (sampleRate - 44100.0) < 1.0)
        return 0;
    if (std::abs (sampleRate - 48000.0) < 1.0)
        return 1;
    if (std::abs (sampleRate - 88200.0) < 1.0)
        return 2;
    if (std::abs (sampleRate - 96000.0) < 1.0)
        return 3;
    return 1;
}

int ExportPanel::bitIndexFor (int bitDepth, bool floatingPoint) noexcept
{
    if (floatingPoint)
        return 2;
    if (bitDepth == 16)
        return 0;
    return 1;
}

int ExportPanel::channelIndexFor (bool stereo) noexcept
{
    return stereo ? 1 : 0;
}

int ExportPanel::normalizeIndexFor (NormalizeMode mode) noexcept
{
    return juce::jlimit (0, 2, static_cast<int> (mode));
}

ExportPanel::ExportPanel (ExportOptions initialOptions, std::function<void()> onOptionsChangedCallback,
                          std::function<void()> onExportCurrentCallback,
                          std::function<void()> onExportAllCallback,
                          std::function<void()> onAddCurrentCallback,
                          std::function<void()> onExportQueueCallback,
                          std::function<void()> onQueueChangedCallback)
    : options (initialOptions),
      onOptionsChanged (std::move (onOptionsChangedCallback)),
      onExportCurrent (std::move (onExportCurrentCallback)),
      onExportAll (std::move (onExportAllCallback)),
      onAddCurrent (std::move (onAddCurrentCallback)),
      onExportQueue (std::move (onExportQueueCallback)),
      onQueueChanged (std::move (onQueueChangedCallback)),
      rateControl ({ "44.1", "48", "88.2", "96" }, rateIndexFor (initialOptions.sampleRate), theme::amp,
                   [this] (int index)
                   {
                       static constexpr double rates[] = { 44100.0, 48000.0, 88200.0, 96000.0 };
                       options.sampleRate = rates[juce::jlimit (0, 3, index)];
                       optionsChanged();
                   }),
      bitControl ({ "16", "24", "32f" }, bitIndexFor (initialOptions.bitDepth, initialOptions.floatingPoint),
                  theme::amp,
                  [this] (int index)
                  {
                      if (index == 2)
                      {
                          options.bitDepth = 32;
                          options.floatingPoint = true;
                      }
                      else
                      {
                          options.bitDepth = index == 0 ? 16 : 24;
                          options.floatingPoint = false;
                      }
                      optionsChanged();
                  }),
      channelControl ({ "MONO", "STEREO" }, channelIndexFor (initialOptions.stereo), theme::amp,
                      [this] (int index)
                      {
                          options.stereo = index == 1;
                          optionsChanged();
                      }),
      normalizeControl ({ "OFF", "PEAK", "LOUD" }, normalizeIndexFor (initialOptions.normalizeMode), theme::amp,
                        [this] (int index)
                        {
                            options.normalizeMode = static_cast<NormalizeMode> (juce::jlimit (0, 2, index));
                            optionsChanged();
                        })
{
    options.trimTail = true;
    options.maxSeconds = kAutoExportMaxSeconds;

    rateControl.setTooltip ("Export sample rate.");
    bitControl.setTooltip ("16/24-bit PCM or 32-bit float WAV.");
    channelControl.setTooltip ("Mono is the safest choice for one-shot sampler slots.");
    normalizeControl.setTooltip (
        "LOUD matches K-weighted loudness to " + juce::String (static_cast<int> (kLoudnessTargetLufs))
            + " LUFS with a -1 dBFS peak ceiling. PEAK only matches peaks. OFF is raw.");

    addAndMakeVisible (rateControl);
    addAndMakeVisible (bitControl);
    addAndMakeVisible (channelControl);
    addAndMakeVisible (normalizeControl);

    auto configureButton = [this] (juce::TextButton& button, const juce::String& text, const juce::String& tooltip,
                                   juce::Colour background, juce::Colour foreground)
    {
        button.setButtonText (text);
        button.setTooltip (tooltip);
        button.setColour (juce::TextButton::buttonColourId, background);
        button.setColour (juce::TextButton::buttonOnColourId, background.brighter (0.1f));
        button.setColour (juce::TextButton::textColourOffId, foreground);
        button.setColour (juce::TextButton::textColourOnId, theme::ink);
        button.setWantsKeyboardFocus (false);
        addAndMakeVisible (button);
    };

    configureButton (exportButton, "EXPORT WAV", "Render the current sound to a sampler-ready WAV file.",
                     theme::panelHigh, theme::text);
    exportButton.onClick = [this] { if (onExportCurrent) onExportCurrent(); };

    configureButton (exportAllButton, "EXPORT ALL", "Render every factory and user preset from the library.",
                     theme::panelHigh, theme::text);
    exportAllButton.onClick = [this] { if (onExportAll) onExportAll(); };

    configureButton (removeQueueButton, "REMOVE", "Remove the selected sound from the export list.", theme::panelDeep,
                     theme::text.withAlpha (0.80f));
    removeQueueButton.onClick = [this] { removeSelectedQueueItem(); };

    configureButton (clearQueueButton, "CLEAR", "Remove every sound from the export list.", theme::panelDeep,
                     theme::text.withAlpha (0.80f));
    clearQueueButton.onClick = [this] { clearQueue(); };

    configureButton (addCurrentButton, "+ ADD CURRENT",
                     "Add the current sound, including unsaved edits, to the export list.", theme::accent, theme::ink);
    addCurrentButton.onClick = [this] { if (onAddCurrent) onAddCurrent(); };

    configureButton (exportListButton, "EXPORT LIST...", "Render every sound in the export list to WAV files.",
                     theme::amp, theme::ink);
    exportListButton.onClick = [this] { if (onExportQueue) onExportQueue(); };

    configureButton (randomBaseButton, "RANDOM",
                     "Generate a short readable base name for the export-list files, such as amber-fox.wav, "
                     "amber-fox 2.wav.",
                     theme::panelHigh, theme::amp);
    randomBaseButton.onClick = [this] { generateRandomBaseName(); };

    configureButton (clearBaseButton, "X", "Clear the base name and use each queued sound's name instead.",
                     theme::panelDeep, theme::muted);
    clearBaseButton.onClick = [this] { clearBaseName(); };

    queueList.setModel (this);
    queueList.setRowHeight (26);
    queueList.setMultipleSelectionEnabled (false);
    queueList.setOutlineThickness (0);
    queueList.setRowSelectedOnMouseDown (true);
    queueList.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    queueList.setColour (juce::ListBox::outlineColourId, juce::Colours::transparentBlack);
    queueList.setColour (juce::ListBox::textColourId, theme::text);
    addAndMakeVisible (queueList);

    updateQueueButtons();
    updateBaseButtons();
}

void ExportPanel::optionsChanged()
{
    repaint();

    if (onOptionsChanged)
        onOptionsChanged();
}

void ExportPanel::setExportBaseName (const juce::String& newBaseName)
{
    const auto cleaned = newBaseName.trim().substring (0, 48);
    if (cleaned == exportBaseName)
        return;

    exportBaseName = cleaned;
    updateBaseButtons();
    repaint();
}

void ExportPanel::setOptions (const ExportOptions& newOptions)
{
    options = newOptions;
    options.trimTail = true;
    options.maxSeconds = kAutoExportMaxSeconds;

    rateControl.setSelectedIndex (rateIndexFor (options.sampleRate), false);
    bitControl.setSelectedIndex (bitIndexFor (options.bitDepth, options.floatingPoint), false);
    channelControl.setSelectedIndex (channelIndexFor (options.stereo), false);
    normalizeControl.setSelectedIndex (normalizeIndexFor (options.normalizeMode), false);
    repaint();
}

void ExportPanel::setStatus (juce::String newStatus, juce::Colour colour)
{
    if (status == newStatus && statusColour == colour)
        return;

    status = std::move (newStatus);
    statusColour = colour;
    repaint();
}

void ExportPanel::addQueuedSound (const juce::String& name, const ParamSnapshot& params)
{
    queue.push_back (QueuedSound { name, params });

    queueList.updateContent();
    const auto newRow = static_cast<int> (queue.size()) - 1;
    queueList.selectRow (newRow, false, true);
    queueList.scrollToEnsureRowIsOnscreen (newRow);
    selectedQueueRow = newRow;
    updateQueueButtons();
    queueList.repaint();
    repaint();

    if (onQueueChanged)
        onQueueChanged();
}

int ExportPanel::getNumRows()
{
    return static_cast<int> (queue.size());
}

void ExportPanel::paintListBoxItem (int rowNumber, juce::Graphics& g, int width, int height, bool rowIsSelected)
{
    if (! juce::isPositiveAndBelow (rowNumber, static_cast<int> (queue.size())))
        return;

    const auto bounds = juce::Rectangle<float> (4.0f, 2.0f, static_cast<float> (width) - 8.0f,
                                                static_cast<float> (height) - 4.0f);

    if (rowIsSelected)
    {
        g.setColour (theme::amp.withAlpha (0.14f));
        g.fillRoundedRectangle (bounds, 5.0f);
        g.setColour (theme::amp);
        g.fillRoundedRectangle (bounds.getX() + 2.0f, bounds.getY() + 4.0f, 2.5f, bounds.getHeight() - 8.0f, 1.2f);
    }

    g.setColour (rowIsSelected ? theme::amp : theme::dim);
    g.setFont (theme::monoFont (8.8f, true));
    g.drawText (juce::String (rowNumber + 1).paddedLeft ('0', 2), 13, 0, 22, height, juce::Justification::centredLeft,
                false);

    g.setColour (rowIsSelected ? theme::text : theme::text.withAlpha (0.84f));
    g.setFont (theme::uiFont (10.2f, rowIsSelected));
    g.drawFittedText (queue[static_cast<size_t> (rowNumber)].name, juce::Rectangle<int> (38, 0, width - 48, height),
                      juce::Justification::centredLeft, 1, 0.75f);
}

void ExportPanel::selectedRowsChanged (int lastRowSelected)
{
    selectedQueueRow = juce::isPositiveAndBelow (lastRowSelected, static_cast<int> (queue.size())) ? lastRowSelected
                                                                                                  : -1;
    updateQueueButtons();
}

void ExportPanel::removeSelectedQueueItem()
{
    if (! juce::isPositiveAndBelow (selectedQueueRow, static_cast<int> (queue.size())))
        return;

    queue.erase (queue.begin() + selectedQueueRow);
    queueList.updateContent();

    if (queue.empty())
    {
        selectedQueueRow = -1;
        queueList.deselectAllRows();
    }
    else
    {
        const auto nextRow = juce::jmin (selectedQueueRow, static_cast<int> (queue.size()) - 1);
        queueList.selectRow (nextRow, false, true);
        queueList.scrollToEnsureRowIsOnscreen (nextRow);
        selectedQueueRow = nextRow;
    }

    updateQueueButtons();
    queueList.repaint();
    repaint();

    if (onQueueChanged)
        onQueueChanged();
}

void ExportPanel::clearQueue()
{
    if (queue.empty())
        return;

    queue.clear();
    selectedQueueRow = -1;
    queueList.updateContent();
    queueList.deselectAllRows();
    updateQueueButtons();
    queueList.repaint();
    repaint();

    if (onQueueChanged)
        onQueueChanged();
}

void ExportPanel::updateQueueButtons()
{
    const auto hasSelection = juce::isPositiveAndBelow (selectedQueueRow, static_cast<int> (queue.size()));
    removeQueueButton.setEnabled (hasSelection);
    clearQueueButton.setEnabled (! queue.empty());
    exportListButton.setEnabled (! queue.empty());
}

void ExportPanel::generateRandomBaseName()
{
    auto candidate = makeRandomExportBaseName (baseNameRandom);
    for (int attempt = 0; attempt < 8 && candidate == exportBaseName; ++attempt)
        candidate = makeRandomExportBaseName (baseNameRandom);

    exportBaseName = candidate;
    updateBaseButtons();
    repaint();

    if (onQueueChanged)
        onQueueChanged();
}

void ExportPanel::clearBaseName()
{
    if (exportBaseName.isEmpty())
        return;

    exportBaseName.clear();
    updateBaseButtons();
    repaint();

    if (onQueueChanged)
        onQueueChanged();
}

void ExportPanel::updateBaseButtons()
{
    clearBaseButton.setEnabled (! exportBaseName.isEmpty());
}

void ExportPanel::paint (juce::Graphics& g)
{
    theme::drawPanel (g, getLocalBounds());
    theme::drawSectionTitle (g, juce::Rectangle<int> (12, 9, getWidth() - 80, 22), "EXPORT", theme::amp);

    g.setColour (theme::amp.withAlpha (0.75f));
    g.setFont (theme::uiFont (8.4f, true));
    g.drawText ("WAV", juce::Rectangle<int> (getWidth() - 48, 9, 36, 22), juce::Justification::centredRight, false);

    g.setColour (theme::dim);
    g.setFont (theme::uiFont (8.0f, true));
    g.drawText ("FORMAT", 12, 34, 120, 12, juce::Justification::centredLeft, false);

    g.setColour (theme::muted);
    g.setFont (theme::uiFont (8.9f, true));
    g.drawText ("RATE kHz", 12, 52, 76, 26, juce::Justification::centredLeft, false);
    g.drawText ("BITS", 12, 82, 76, 26, juce::Justification::centredLeft, false);
    g.drawText ("CHANNELS", 12, 112, 76, 26, juce::Justification::centredLeft, false);
    g.drawText ("NORMALIZE", 12, 146, 76, 26, juce::Justification::centredLeft, false);

    g.setColour (theme::muted);
    g.setFont (theme::uiFont (8.3f, true));
    g.drawFittedText (describeExportFormat (options), juce::Rectangle<int> (12, 176, getWidth() - 24, 12),
                      juce::Justification::centredLeft, 1, 0.64f);

    g.setColour (options.normalizeMode == NormalizeMode::off ? theme::muted : theme::amp.withAlpha (0.82f));
    g.setFont (theme::uiFont (7.7f, true));
    g.drawFittedText ("LEVEL  " + describeNormalisation (options).toUpperCase() + "   /   AUTO LENGTH",
                      juce::Rectangle<int> (12, 188, getWidth() - 24, 12), juce::Justification::centredLeft, 1, 0.60f);

    // Export list header.
    theme::drawSectionTitle (g, juce::Rectangle<int> (12, 241, 100, 22), "EXPORT LIST", theme::amp);
    const auto countText = juce::String (queue.size()) + (queue.size() == 1 ? " SOUND" : " SOUNDS");
    g.setColour (theme::muted);
    g.setFont (theme::uiFont (8.0f, true));
    g.drawFittedText (countText, juce::Rectangle<int> (104, 241, 72, 22), juce::Justification::centredLeft, 1, 0.7f);

    // Shared base name for the export-list files.
    g.setColour (theme::muted);
    g.setFont (theme::uiFont (7.8f, true));
    g.drawText ("BASE NAME", 12, 264, 58, 20, juce::Justification::centredLeft, false);

    const auto basePill = juce::Rectangle<float> (72.0f, 264.0f, static_cast<float> (getWidth() - 72 - 102), 20.0f);
    g.setColour (theme::panelDeep);
    g.fillRoundedRectangle (basePill, 6.0f);
    g.setColour (theme::lineSoft);
    g.drawRoundedRectangle (basePill.reduced (0.5f), 6.0f, 1.0f);

    if (exportBaseName.isNotEmpty())
    {
        g.setColour (theme::amp);
        g.setFont (theme::monoFont (9.0f, true));
        g.drawFittedText (exportBaseName, basePill.toNearestInt().reduced (8, 0),
                          juce::Justification::centredLeft, 1, 0.65f);
    }
    else
    {
        g.setColour (theme::dim);
        g.setFont (theme::uiFont (8.4f));
        g.drawFittedText ("sound names", basePill.toNearestInt().reduced (8, 0),
                          juce::Justification::centredLeft, 1, 0.65f);
    }

    const auto listBackground = juce::Rectangle<float> (12.0f, 288.0f, static_cast<float> (getWidth()) - 24.0f, 150.0f);
    g.setColour (theme::panelDeep);
    g.fillRoundedRectangle (listBackground, 8.0f);
    g.setColour (theme::lineSoft);
    g.drawRoundedRectangle (listBackground.reduced (0.5f), 8.0f, 1.0f);

    if (queue.empty())
    {
        const auto listArea = listBackground.toNearestInt();
        g.setColour (theme::muted);
        g.setFont (theme::uiFont (9.4f, true));
        g.drawFittedText ("NO SOUNDS QUEUED YET", listArea.withHeight (listArea.getHeight() / 2 + 4),
                          juce::Justification::centredBottom, 1);
        g.setColour (theme::dim);
        g.setFont (theme::uiFont (8.4f));
        g.drawFittedText ("Use + ADD CURRENT below to collect sounds, then export them all at once.",
                          listArea.withTrimmedTop (listArea.getHeight() / 2 + 10).reduced (14, 0),
                          juce::Justification::centredTop, 2, 0.8f);
    }

    if (status.isNotEmpty())
    {
        g.setColour (statusColour);
        g.setFont (theme::uiFont (8.4f, true));
        g.drawFittedText (status, juce::Rectangle<int> (12, 486, getWidth() - 24, 14),
                          juce::Justification::centredLeft, 1, 0.65f);
    }
}

void ExportPanel::resized()
{
    const auto innerX = 12;
    const auto innerWidth = getWidth() - 24;
    const auto selectorX = 90;
    const auto selectorWidth = getWidth() - 102;

    rateControl.setBounds (selectorX, 52, selectorWidth, 26);
    bitControl.setBounds (selectorX, 82, selectorWidth, 26);
    channelControl.setBounds (selectorX, 112, selectorWidth, 26);
    normalizeControl.setBounds (selectorX, 146, selectorWidth, 26);

    const auto halfWidth = (innerWidth - 6) / 2;
    exportButton.setBounds (innerX, 204, halfWidth, 30);
    exportAllButton.setBounds (innerX + halfWidth + 6, 204, halfWidth, 30);

    clearQueueButton.setBounds (getWidth() - 12 - 42, 242, 42, 20);
    removeQueueButton.setBounds (clearQueueButton.getX() - 5 - 54, 242, 54, 20);

    clearBaseButton.setBounds (getWidth() - 12 - 24, 264, 24, 20);
    randomBaseButton.setBounds (clearBaseButton.getX() - 4 - 58, 264, 58, 20);

    queueList.setBounds (12, 288, innerWidth, 150);

    addCurrentButton.setBounds (innerX, 446, halfWidth, 34);
    exportListButton.setBounds (innerX + halfWidth + 6, 446, halfWidth, 34);
}
} // namespace drumz
