#pragma once

#include "DialogOverlay.h"
#include "Engine.h"
#include "Export.h"
#include "LibraryPanel.h"
#include "LookAndFeel.h"
#include "Panels.h"
#include "ParamCard.h"
#include "Params.h"
#include "Presets.h"
#include "Randomizer.h"
#include "Widgets.h"

#include <juce_audio_utils/juce_audio_utils.h>

#include <atomic>
#include <memory>
#include <vector>

namespace drumz
{
class MainComponent : public juce::AudioAppComponent, private juce::Timer, private juce::KeyListener
{
public:
    explicit MainComponent (bool loadSettingsAndPersist = true);
    ~MainComponent() override;

    void prepareToPlay (int samplesPerBlockExpected, double sampleRate) override;
    void getNextAudioBlock (const juce::AudioSourceChannelInfo& bufferToFill) override;
    void releaseResources() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    /** Fires one hit. Used by the optional --with-sound screenshot mode. */
    void auditionOnce();

private:
    // Component / KeyListener
    bool keyPressed (const juce::KeyPress& key) override;
    bool keyPressed (const juce::KeyPress& key, juce::Component* originatingComponent) override;
    bool handleShortcut (const juce::KeyPress& key);

    // Timer
    void timerCallback() override;

    // UI construction
    void buildUi();
    void buildHeader();
    void buildTransportStrip();
    void buildParamArea();
    void buildRightColumn();
    void attachShortcutListener (juce::Component& component);
    void configureButton (juce::TextButton& button, const juce::String& text, const juce::String& tooltip,
                          juce::Colour background, juce::Colour foreground);
    ParamEditCallbacks makeParamCallbacks();

    // State, controls and presets
    void loadSettingsIntoState();
    void saveSettings();
    void markSettingsDirty();
    void refreshAllParamControls();
    void updateHeaderText();
    void setDirty (bool shouldBeDirty);
    void refreshLibrarySelection (bool scrollToCurrent);

    void applyPreset (int presetIndex, bool previewAfter, bool rememberUndo);
    void selectAdjacentPreset (int delta);
    void savePreset (bool forcePrompt);
    void promptForNameThenSave (bool forcePrompt);
    void writeUserPreset (juce::String name, const juce::String& description, bool overwriteExisting);
    void deleteCurrentPreset();
    void showOverwriteConfirmation (juce::String name, const juce::String& description);

    // Editing
    void markParameterEdited();
    void beginParameterGesture();
    void pushUndo();
    void undo();
    void updateUndoButton();
    void randomiseCurrent();
    void mutateCurrent();
    void randomiseSectionOnly (ParamSection section);
    void mutateSectionOnly (ParamSection section);
    void resetToInit();

    // Transport and auditioning
    void toggleTransport();
    void setTransportRequested (bool shouldPlay);
    void stopTransport();
    void triggerManual();
    void triggerPreviewNow();
    void schedulePreview();
    void updateAuditionTrim();
    void updateAudioStatus();

    // Export
    void exportCurrentSound();
    void exportAllSounds();
    void addCurrentToExportQueue();
    void exportQueuedSounds();
    void handleSingleExport (const juce::File& targetFile);
    void handleBatchFinished (int exported, int failed, bool cancelled, const juce::File& folder);

    ConsoleLookAndFeel lookAndFeel;
    ParameterStore store;
    DrumEngine engine;
    PresetLibrary library;
    juce::Random rng;
    ScopeData scopeData;

    // Header
    juce::Label presetNameLabel;
    juce::Label presetInfoLabel;
    std::unique_ptr<IconButton> previousPresetButton;
    std::unique_ptr<IconButton> nextPresetButton;
    juce::TextButton mutateButton;
    juce::TextButton randomButton;
    juce::TextButton initButton;
    juce::TextButton undoButton;
    juce::TextButton triggerButton;

    // Audition strip
    std::unique_ptr<IconButton> playButton;
    std::unique_ptr<IconButton> stopButton;
    std::unique_ptr<OptionSlider> bpmSlider;
    std::unique_ptr<ToggleSwitch> autoPreviewToggle;
    std::unique_ptr<ToggleSwitch> loudnessMatchToggle;
    std::unique_ptr<OptionSlider> monitorSlider;
    std::unique_ptr<StepGrid> stepGrid;

    // Main body
    std::unique_ptr<LibraryPanel> libraryPanel;
    juce::Viewport paramsViewport;
    juce::Viewport rightViewport;
    juce::Component* paramCanvas = nullptr;
    juce::Component* rightCanvas = nullptr;
    std::vector<ParamCard*> cards;
    ScopePanel* scopePanel = nullptr;
    ExportPanel* exportPanel = nullptr;

    DialogOverlay dialog;
    std::unique_ptr<juce::TooltipWindow> tooltipWindow;
    std::unique_ptr<juce::FileChooser> fileChooser;

    juce::Rectangle<int> headerBounds;
    juce::Rectangle<int> stripBounds;
    juce::Rectangle<int> footerBounds;

    // Undo
    std::vector<ParamSnapshot> undoStack;

    // Persistent state
    int currentPresetIndex = -1;
    bool dirty = false;
    bool settingsPersistence = true;
    bool settingsDirty = false;
    double lastSettingsChangeMs = 0.0;
    juce::File lastExportFolder;

    float bpm = 110.0f;
    uint16_t patternMask = 0x1111u;
    bool autoPreview = true;
    bool loudnessMatchLive = true;
    double monitorVolume = 80.0;
    ExportOptions initialExportOptions;
    juce::String initialExportBaseName;
    std::vector<QueuedSound> initialExportQueue;
    std::atomic<float> monitorTarget { 0.8f };
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> monitorSmoother;

    // Auto audition and audition-level matching
    bool previewPending = false;
    bool trimPending = true;
    double lastParamChangeMs = 0.0;
    double lastPreviewTriggerMs = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};
} // namespace drumz
