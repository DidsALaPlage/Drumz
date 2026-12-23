#pragma once

#include "Theme.h"

#include <functional>

namespace drumz
{
/** A small in-window modal panel, used for naming and confirming preset operations. */
class DialogOverlay : public juce::Component
{
public:
    DialogOverlay();

    void open (juce::String dialogTitle, juce::String dialogMessage, bool withTextEditor,
               juce::String initialText, juce::String confirmText, juce::Colour accentColour,
               std::function<void (juce::String)> onConfirmCallback);

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress& key) override;

    void cancel();

private:
    void confirm();
    juce::Rectangle<int> panelBounds() const;
    juce::Rectangle<int> editorBounds() const;

    juce::String title;
    juce::String message;
    bool textMode = false;
    juce::Colour accent;
    std::function<void (juce::String)> onConfirm;

    juce::TextEditor editor;
    juce::TextButton confirmButton;
    juce::TextButton cancelButton;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DialogOverlay)
};
} // namespace drumz
