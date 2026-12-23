#include "App.h"

#include <juce_gui_basics/juce_gui_basics.h>
#include "Theme.h"

namespace drumz
{
DrumzApplication::DrumzApplication() = default;

DrumzApplication::MainWindow::MainWindow (const juce::String& name, juce::Component* content)
    : juce::DocumentWindow (name, theme::background, juce::DocumentWindow::allButtons)
{
    setUsingNativeTitleBar (true);
    setContentOwned (content, true);
    setResizable (true, true);
    setResizeLimits (1340, 800, 2400, 1500);

    centreWithSize (getWidth(), getHeight());
    setVisible (true);

    if (auto* contentComponent = getContentComponent())
        contentComponent->grabKeyboardFocus();
}

void DrumzApplication::MainWindow::closeButtonPressed()
{
    if (auto* application = juce::JUCEApplication::getInstance())
        application->systemRequestedQuit();
}

void DrumzApplication::initialise (const juce::String&)
{
    const auto arguments = getCommandLineParameterArray();
    juce::File screenshotFile;
    auto screenshotMode = false;
    auto screenshotWithSound = false;

    for (int i = 0; i < arguments.size(); ++i)
    {
        if (arguments[i] == "--screenshot")
        {
            screenshotMode = true;
            if (i + 1 < arguments.size())
                screenshotFile = juce::File (arguments[i + 1].unquoted());
        }
        else if (arguments[i] == "--with-sound")
        {
            screenshotWithSound = true;
        }
    }

    auto* content = new MainComponent (! screenshotMode);
    auto* mainContent = content;
    mainWindow = std::make_unique<MainWindow>("Drumz - Percussion Lab", content);

    if (screenshotMode)
    {
        if (screenshotFile == juce::File())
            screenshotFile = juce::File::getCurrentWorkingDirectory().getChildFile ("drumz-ui.png");

        if (screenshotWithSound)
        {
            juce::Component::SafePointer<MainComponent> safeContent (mainContent);
            juce::Timer::callAfterDelay (1300, [safeContent]
            {
                if (auto* component = safeContent.getComponent())
                    component->auditionOnce();
            });
        }

        auto safeWindow = juce::Component::SafePointer<MainWindow> (mainWindow.get());

        juce::Timer::callAfterDelay (1700, [safeWindow, screenshotFile]
        {
            auto* window = safeWindow.getComponent();
            if (window == nullptr)
                return;

            if (auto* contentComponent = window->getContentComponent())
            {
                const auto image = contentComponent->createComponentSnapshot (contentComponent->getLocalBounds());
                screenshotFile.getParentDirectory().createDirectory();

                screenshotFile.deleteFile();

                if (auto stream = std::unique_ptr<juce::FileOutputStream> (screenshotFile.createOutputStream()))
                {
                    juce::PNGImageFormat png;
                    const auto ok = png.writeImageToStream (image, *stream);
                    stream->flush();
                    juce::Logger::writeToLog (ok ? "Screenshot saved: " + screenshotFile.getFullPathName()
                                                 : "Screenshot write failed");
                }
                else
                {
                    juce::Logger::writeToLog ("Could not create screenshot: " + screenshotFile.getFullPathName());
                }
            }

            if (auto* application = juce::JUCEApplication::getInstance())
                application->quit();
        });
    }
}

void DrumzApplication::shutdown()
{
    mainWindow.reset();
}

void DrumzApplication::systemRequestedQuit()
{
    quit();
}

void DrumzApplication::anotherInstanceStarted (const juce::String&)
{
    if (mainWindow != nullptr)
        mainWindow->toFront (true);
}
} // namespace drumz
