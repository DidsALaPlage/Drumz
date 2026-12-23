#include "LibraryPanel.h"

#include "LookAndFeel.h"
#include "Widgets.h"

#include <algorithm>

namespace drumz
{
LibraryPanel::LibraryPanel (PresetLibrary& libraryToUse, LibraryCallbacks callbacksToUse)
    : library (libraryToUse), callbacks (std::move (callbacksToUse))
{
    setOpaque (false);

    search.setFont (theme::uiFont (10.5f));
    search.setTextToShowWhenEmpty ("Search sounds", theme::dim);
    search.setColour (juce::TextEditor::backgroundColourId, theme::panelDeep);
    search.setColour (juce::TextEditor::textColourId, theme::text);
    search.setColour (juce::TextEditor::outlineColourId, theme::line);
    search.setColour (juce::TextEditor::focusedOutlineColourId, theme::accent);
    search.setColour (juce::TextEditor::highlightColourId, theme::accent.withAlpha (0.35f));
    search.setColour (juce::TextEditor::highlightedTextColourId, theme::text);
    search.setIndents (8, 5);
    search.setMultiLine (false);
    search.setReturnKeyStartsNewLine (false);
    search.onTextChange = [this]
    {
        rebuildRows();
        list.updateContent();
        list.repaint();
        repaint();
    };
    addAndMakeVisible (search);

    list.setModel (this);
    list.setRowSelectedOnMouseDown (true);
    list.setRowHeight (30);
    list.setMultipleSelectionEnabled (false);
    list.setOutlineThickness (0);
    list.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    list.setColour (juce::ListBox::outlineColourId, juce::Colours::transparentBlack);
    list.setColour (juce::ListBox::textColourId, theme::text);
    addAndMakeVisible (list);

    auto prepareButton = [this] (juce::TextButton& button, const juce::String& text, const juce::String& tooltip,
                                 juce::Colour background)
    {
        button.setButtonText (text);
        button.setTooltip (tooltip);
        button.setColour (juce::TextButton::buttonColourId, background);
        button.setColour (juce::TextButton::textColourOffId, theme::text);
        button.setColour (juce::TextButton::textColourOnId, theme::ink);
        button.setWantsKeyboardFocus (false);
        addAndMakeVisible (button);
    };

    prepareButton (saveButton, "SAVE", "Save the current patch. Factory patches are saved as a user copy.", theme::accent);
    saveButton.setColour (juce::TextButton::textColourOffId, theme::ink);
    prepareButton (saveAsButton, "SAVE AS", "Save the current patch under a new name.", theme::panelHigh);
    prepareButton (deleteButton, "DELETE", "Delete the selected user preset.", theme::panelHigh);
    prepareButton (folderButton, "FOLDER", "Open the folder containing your user presets.", theme::panelHigh);

    saveButton.onClick = [this] { if (callbacks.onSave) callbacks.onSave(); };
    saveAsButton.onClick = [this] { if (callbacks.onSaveAs) callbacks.onSaveAs(); };
    deleteButton.onClick = [this] { if (callbacks.onDelete) callbacks.onDelete(); };
    folderButton.onClick = [this] { if (callbacks.onRevealFolder) callbacks.onRevealFolder(); };
}

bool LibraryPanel::matchesFilter (const Preset& preset) const
{
    const auto query = search.getText().trim();
    if (query.isEmpty())
        return true;

    return preset.name.containsIgnoreCase (query) || preset.category.containsIgnoreCase (query)
           || preset.description.containsIgnoreCase (query);
}

void LibraryPanel::rebuildRows()
{
    rows.clear();
    factoryCount = 0;
    userCount = 0;

    const auto& presets = library.presets();
    for (const auto& preset : presets)
    {
        if (preset.factory)
            ++factoryCount;
        else
            ++userCount;
    }

    std::vector<juce::String> categories;
    for (const auto& preset : presets)
    {
        if (! matchesFilter (preset))
            continue;

        if (std::find (categories.begin(), categories.end(), preset.category) == categories.end())
            categories.push_back (preset.category);
    }

    for (const auto& category : categories)
    {
        Row header;
        header.header = true;
        header.label = category.toUpperCase();
        rows.push_back (header);

        for (int i = 0; i < static_cast<int> (presets.size()); ++i)
        {
            const auto& preset = presets[static_cast<size_t> (i)];
            if (preset.category == category && matchesFilter (preset))
            {
                Row row;
                row.presetIndex = i;
                row.label = preset.name;
                rows.push_back (row);
            }
        }
    }

    currentRow = -1;
    for (int i = 0; i < static_cast<int> (rows.size()); ++i)
    {
        if (! rows[static_cast<size_t> (i)].header
            && rows[static_cast<size_t> (i)].presetIndex == currentPresetIndex)
        {
            currentRow = i;
            break;
        }
    }
}

void LibraryPanel::refresh (int newCurrentPresetIndex, bool scrollToCurrent)
{
    currentPresetIndex = newCurrentPresetIndex;
    rebuildRows();
    list.updateContent();

    if (scrollToCurrent && currentRow >= 0)
        list.scrollToEnsureRowIsOnscreen (currentRow);

    list.repaint();
    updateButtonStates();
    repaint();
}

void LibraryPanel::updateButtonStates()
{
    const auto presets = library.presets();
    const auto valid = juce::isPositiveAndBelow (currentPresetIndex, static_cast<int> (presets.size()));
    const auto isUser = valid && ! presets[static_cast<size_t> (currentPresetIndex)].factory;

    saveButton.setEnabled (true);
    saveAsButton.setEnabled (true);
    deleteButton.setEnabled (isUser);
    folderButton.setEnabled (true);
}

int LibraryPanel::getNumRows()
{
    return static_cast<int> (rows.size());
}

void LibraryPanel::paintListBoxItem (int rowNumber, juce::Graphics& g, int width, int height, bool)
{
    if (! juce::isPositiveAndBelow (rowNumber, static_cast<int> (rows.size())))
        return;

    const auto& row = rows[static_cast<size_t> (rowNumber)];

    if (row.header)
    {
        g.setColour (theme::muted);
        g.setFont (theme::uiFont (8.6f, true));
        g.drawFittedText (row.label, juce::Rectangle<int> (10, 2, width - 20, height - 3),
                          juce::Justification::centredLeft, 1, 0.75f);
        return;
    }

    const auto selected = rowNumber == currentRow;
    auto bounds = juce::Rectangle<float> (4.0f, 2.0f, static_cast<float> (width) - 8.0f,
                                          static_cast<float> (height) - 4.0f);

    if (selected)
    {
        g.setColour (theme::accent.withAlpha (0.14f));
        g.fillRoundedRectangle (bounds, 5.0f);
        g.setColour (theme::accent);
        g.fillRoundedRectangle (bounds.getX() + 2.0f, bounds.getY() + 4.0f, 2.5f, bounds.getHeight() - 8.0f, 1.2f);
    }

    g.setColour (selected ? theme::text : theme::text.withAlpha (0.82f));
    g.setFont (theme::uiFont (10.7f, selected));
    g.drawFittedText (row.label, juce::Rectangle<int> (15, 0, width - 26, height), juce::Justification::centredLeft, 1,
                      0.75f);
}

void LibraryPanel::listBoxItemClicked (int row, const juce::MouseEvent&)
{
    if (! juce::isPositiveAndBelow (row, static_cast<int> (rows.size())))
        return;

    const auto& entry = rows[static_cast<size_t> (row)];
    if (! entry.header && callbacks.onPresetSelected)
        callbacks.onPresetSelected (entry.presetIndex);
}

void LibraryPanel::paint (juce::Graphics& g)
{
    theme::drawPanel (g, getLocalBounds());

    g.setColour (theme::accent);
    g.fillRoundedRectangle (static_cast<float> (kPanelPadding + 1), 16.0f, 3.0f, 14.0f, 1.5f);
    g.setColour (theme::text);
    g.setFont (theme::uiFont (10.8f, true));
    g.drawText ("LIBRARY", kPanelPadding + 10, 10, getWidth() - kPanelPadding * 2 - 10, 18,
                juce::Justification::centredLeft, true);

    g.setColour (theme::muted);
    g.setFont (theme::uiFont (8.3f, true));
    g.drawText (juce::String (factoryCount).paddedLeft ('0', 2) + " FACTORY   "
                    + juce::String (userCount).paddedLeft ('0', 2) + " USER",
                kPanelPadding, 26, getWidth() - kPanelPadding * 2, 14, juce::Justification::centredLeft, true);

    if (rows.empty() && ! search.getText().trim().isEmpty())
    {
        g.setColour (theme::dim);
        g.setFont (theme::uiFont (10.0f));
        g.drawFittedText ("No sounds match", list.getBounds(), juce::Justification::centred, 2);
    }
}

void LibraryPanel::resized()
{
    const auto width = getWidth();
    const auto height = getHeight();

    search.setBounds (kPanelPadding, 44, width - kPanelPadding * 2, 28);

    const auto buttonHeight = 27;
    const auto bottom = height - kPanelPadding;
    const auto secondRowY = bottom - buttonHeight;
    const auto firstRowY = secondRowY - 6 - buttonHeight;
    const auto buttonWidth = (width - kPanelPadding * 2 - 6) / 2;

    saveButton.setBounds (kPanelPadding, firstRowY, buttonWidth, buttonHeight);
    saveAsButton.setBounds (kPanelPadding + buttonWidth + 6, firstRowY, buttonWidth, buttonHeight);
    deleteButton.setBounds (kPanelPadding, secondRowY, buttonWidth, buttonHeight);
    folderButton.setBounds (kPanelPadding + buttonWidth + 6, secondRowY, buttonWidth, buttonHeight);

    const auto listTop = 78;
    const auto listBottom = firstRowY - 10;
    list.setBounds (5, listTop, width - 10, juce::jmax (40, listBottom - listTop));
}
} // namespace drumz
