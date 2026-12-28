#pragma once

#include "MainComponent.h"

namespace drumz
{
class DrumzApplication : public juce::JUCEApplication
{
public:
    DrumzApplication();

    const juce::String getApplicationName() override { return "Drumz"; }
    const juce::String getApplicationVersion() override { return "1.1.2"; }
    bool moreThanOneInstanceAllowed() override { return true; }

    void initialise (const juce::String& commandLine) override;
    void shutdown() override;
    void systemRequestedQuit() override;
    void anotherInstanceStarted (const juce::String&) override;

private:
    class MainWindow : public juce::DocumentWindow
    {
    public:
        MainWindow (const juce::String& name, juce::Component* content);

        void closeButtonPressed() override;

    private:
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainWindow)
    };

    std::unique_ptr<MainWindow> mainWindow;
};
} // namespace drumz
