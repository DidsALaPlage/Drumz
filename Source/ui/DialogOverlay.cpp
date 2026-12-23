#include "DialogOverlay.h"

#include <utility>

namespace drumz
{
DialogOverlay::DialogOverlay()
{
    setVisible (false);
    setWantsKeyboardFocus (true);

    editor.setFont (theme::uiFont (11.5f));
    editor.setColour (juce::TextEditor::backgroundColourId, theme::panelDeep);
    editor.setColour (juce::TextEditor::textColourId, theme::text);
    editor.setColour (juce::TextEditor::highlightColourId, theme::accent.withAlpha (0.35f));
    editor.setColour (juce::TextEditor::highlightedTextColourId, theme::text);
    editor.setColour (juce::TextEditor::outlineColourId, theme::line);
    editor.setColour (juce::TextEditor::focusedOutlineColourId, theme::accent);
    editor.setIndents (8, 6);
    editor.setMultiLine (false);
    editor.setReturnKeyStartsNewLine (false);
    editor.onReturnKey = [this] { confirm(); };
    editor.onEscapeKey = [this] { cancel(); };
    addChildComponent (editor);

    confirmButton.setWantsKeyboardFocus (false);
    confirmButton.setColour (juce::TextButton::textColourOffId, theme::ink);
    confirmButton.onClick = [this] { confirm(); };
    addAndMakeVisible (confirmButton);

    cancelButton.setWantsKeyboardFocus (false);
    cancelButton.setButtonText ("CANCEL");
    cancelButton.setColour (juce::TextButton::buttonColourId, theme::panelHigh);
    cancelButton.setColour (juce::TextButton::textColourOffId, theme::text);
    cancelButton.onClick = [this] { cancel(); };
    addAndMakeVisible (cancelButton);
}

void DialogOverlay::open (juce::String dialogTitle, juce::String dialogMessage, bool withTextEditor,
                          juce::String initialText, juce::String confirmText, juce::Colour accentColour,
                          std::function<void (juce::String)> onConfirmCallback)
{
    title = std::move (dialogTitle);
    message = std::move (dialogMessage);
    textMode = withTextEditor;
    accent = accentColour;
    onConfirm = std::move (onConfirmCallback);

    editor.setVisible (textMode);
    editor.setText (initialText, false);
    editor.selectAll();

    confirmButton.setButtonText (confirmText.isNotEmpty() ? confirmText : "OK");
    confirmButton.setColour (juce::TextButton::buttonColourId, accent);

    if (const auto* parent = getParentComponent())
        setBounds (parent->getLocalBounds());

    setVisible (true);
    toFront (true);
    resized();

    if (textMode)
        editor.grabKeyboardFocus();
    else
        grabKeyboardFocus();
}

juce::Rectangle<int> DialogOverlay::panelBounds() const
{
    const auto panelHeight = textMode ? 228 : 202;
    return juce::Rectangle<int> ((getWidth() - 470) / 2, (getHeight() - panelHeight) / 2, 470, panelHeight);
}

juce::Rectangle<int> DialogOverlay::editorBounds() const
{
    const auto panel = panelBounds();
    return { panel.getX() + 26, panel.getY() + (textMode ? 102 : 0), panel.getWidth() - 52, 32 };
}

void DialogOverlay::resized()
{
    if (title.isEmpty())
        return;

    const auto panel = panelBounds();
    const auto buttonWidth = 100;
    const auto buttonHeight = 30;
    const auto buttonY = panel.getBottom() - 50;

    cancelButton.setBounds (panel.getRight() - 26 - buttonWidth, buttonY, buttonWidth, buttonHeight);
    confirmButton.setBounds (cancelButton.getX() - 8 - buttonWidth, buttonY, buttonWidth, buttonHeight);

    if (textMode)
        editor.setBounds (editorBounds());
}

void DialogOverlay::paint (juce::Graphics& g)
{
    if (title.isEmpty())
        return;

    g.fillAll (juce::Colours::black.withAlpha (0.67f));

    const auto panel = panelBounds().toFloat();

    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillRoundedRectangle (panel.translated (0.0f, 5.0f).expanded (2.0f), 17.0f);

    theme::drawPanel (g, panel, theme::line.brighter (0.10f), 14.0f);

    g.setColour (accent);
    g.fillRoundedRectangle (panel.getX() + 26.0f, panel.getY() + 24.0f, 3.5f, 16.0f, 1.6f);

    g.setColour (theme::text);
    g.setFont (theme::displayFont (17.0f, true));
    g.drawFittedText (title, panel.toNearestInt().withX (panel.toNearestInt().getX() + 38).withY (panel.toNearestInt().getY() + 20)
                                        .withHeight (26),
                      juce::Justification::centredLeft, 1, 0.7f);

    g.setColour (theme::muted);
    g.setFont (theme::uiFont (10.2f));
    g.drawFittedText (message, panel.toNearestInt().withX (panel.toNearestInt().getX() + 26)
                                        .withY (panel.toNearestInt().getY() + 58)
                                        .withWidth (panel.toNearestInt().getWidth() - 52)
                                        .withHeight (textMode ? 38 : 70),
                      juce::Justification::topLeft, 3, 0.85f);
}

void DialogOverlay::cancel()
{
    onConfirm = nullptr;
    setVisible (false);

    if (auto* parent = getParentComponent())
        parent->grabKeyboardFocus();
}

void DialogOverlay::confirm()
{
    juce::String text;

    if (textMode)
    {
        text = editor.getText().trim();
        if (text.isEmpty())
        {
            editor.grabKeyboardFocus();
            return;
        }
    }

    auto callback = std::move (onConfirm);
    onConfirm = nullptr;
    setVisible (false);

    if (callback)
        callback (text);
    else if (auto* parent = getParentComponent())
        parent->grabKeyboardFocus();
}

bool DialogOverlay::keyPressed (const juce::KeyPress& key)
{
    if (! isVisible())
        return false;

    if (key == juce::KeyPress::escapeKey)
    {
        cancel();
        return true;
    }

    if (! textMode && (key == juce::KeyPress::returnKey || key.getKeyCode() == juce::KeyPress::spaceKey))
    {
        confirm();
        return true;
    }

    return false;
}
} // namespace drumz
