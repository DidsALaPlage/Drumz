#include "MainComponent.h"

#include "Theme.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <algorithm>
#include <cmath>

namespace drumz
{
namespace
{
constexpr double kAutoPreviewSettleMs = 115.0;
constexpr double kAutoPreviewMinimumMs = 170.0;
constexpr double kSettingsAutosaveMs = 4000.0;

double readNumber (juce::DynamicObject& object, const char* key, double fallback)
{
    const auto value = object.getProperty (juce::Identifier (key));
    if (value.isDouble() || value.isInt() || value.isInt64())
        return static_cast<double> (value);
    return fallback;
}

bool readBool (juce::DynamicObject& object, const char* key, bool fallback)
{
    const auto value = object.getProperty (juce::Identifier (key));
    if (value.isBool())
        return static_cast<bool> (value);
    return fallback;
}

ParamSnapshot readParams (const juce::var& value, const ParamSnapshot& fallback, bool& foundAny)
{
    foundAny = false;
    auto result = fallback;

    if (auto* object = value.getDynamicObject())
    {
        for (const auto& property : object->getProperties())
        {
            const auto id = paramIdFromKey (property.name.toString());
            if (id == ParamId::Count)
                continue;

            if (! (property.value.isDouble() || property.value.isInt() || property.value.isInt64()))
                continue;

            const auto numeric = static_cast<double> (property.value);
            if (! std::isfinite (numeric))
                continue;

            result[static_cast<size_t> (id)] = clampParam (specFor (id), static_cast<float> (numeric));
            foundAny = true;
        }
    }

    return result;
}

/** Renders a list of sounds on a background thread with a JUCE progress window. */
class BatchExportThread : public juce::ThreadWithProgressWindow
{
public:
    BatchExportThread (std::vector<QueuedSound> soundsToExport, juce::String baseNameToUse,
                       ExportOptions optionsToUse, juce::File folderToUse,
                       std::function<void (int, int, bool, juce::File)> onFinishedCallback)
        : juce::ThreadWithProgressWindow ("Exporting WAV files", true, true, 10000, "CANCEL", nullptr),
          sounds (std::move (soundsToExport)), baseName (std::move (baseNameToUse)), options (optionsToUse),
          folder (std::move (folderToUse)), onFinished (std::move (onFinishedCallback))
    {
    }

    void run() override
    {
        const auto total = static_cast<int> (sounds.size());
        setProgress (0.0);

        for (int i = 0; i < total; ++i)
        {
            if (threadShouldExit())
            {
                cancelled = true;
                break;
            }

            const auto& sound = sounds[static_cast<size_t> (i)];
            setStatusMessage ("Rendering " + sound.name + " ...");

            juce::String error;
            const auto exportName = baseName.isNotEmpty() ? baseName : sound.name;
            if (! exportSoundToFolder (folder, exportName, sound.params, options, &error, nullptr))
                ++failed;

            ++exported;
            setProgress (total > 0 ? static_cast<double> (exported) / static_cast<double> (total) : 1.0);
        }

        if (! cancelled)
            setProgress (1.0);
    }

    void threadComplete (bool userPressedCancel) override
    {
        auto callback = std::move (onFinished);
        const auto finished = exported;
        const auto failures = failed;
        const auto wasCancelled = cancelled || userPressedCancel;
        const auto targetFolder = folder;

        delete this;

        if (callback)
            callback (finished, failures, wasCancelled, targetFolder);
    }

private:
    std::vector<QueuedSound> sounds;
    juce::String baseName;
    ExportOptions options;
    juce::File folder;
    std::function<void (int, int, bool, juce::File)> onFinished;
    int exported = 0;
    int failed = 0;
    bool cancelled = false;
};
} // namespace

// =============================================================================
// Construction / audio lifecycle
// =============================================================================
MainComponent::MainComponent (bool loadSettingsAndPersist)
{
    settingsPersistence = loadSettingsAndPersist;

    library.reload();
    loadSettingsIntoState();

    buildUi();
    setSize (1540, 930);

    engine.setTempo (bpm);
    engine.setPatternMask (patternMask);
    engine.setTransportPlaying (false);

    refreshAllParamControls();
    if (libraryPanel != nullptr)
        libraryPanel->refresh (currentPresetIndex, true);

    updateHeaderText();
    updateUndoButton();

    if (playButton != nullptr)
    {
        playButton->setIcon (IconButton::Icon::play);
        playButton->setTooltip ("Start or stop the audition pattern (Space).");
    }

    if (scopePanel != nullptr)
        scopePanel->setStatus ("STANDBY", theme::muted);

    updateAuditionTrim();

    setAudioChannels (0, 2);
    startTimerHz (30);
    updateAudioStatus();

    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<MainComponent> (this)]
    {
        if (auto* self = safe.getComponent())
            self->grabKeyboardFocus();
    });
}

MainComponent::~MainComponent()
{
    stopTimer();
    shutdownAudio();
    saveSettings();

    if (tooltipWindow != nullptr)
    {
        tooltipWindow->setLookAndFeel (nullptr);
        tooltipWindow.reset();
    }

    setLookAndFeel (nullptr);
}

void MainComponent::prepareToPlay (int, double sampleRate)
{
    engine.prepare (sampleRate);
    monitorSmoother.reset (sampleRate, 0.02);
    monitorSmoother.setCurrentAndTargetValue (monitorTarget.load (std::memory_order_relaxed));
}

void MainComponent::getNextAudioBlock (const juce::AudioSourceChannelInfo& bufferToFill)
{
    if (bufferToFill.buffer == nullptr || bufferToFill.numSamples <= 0)
        return;

    juce::ScopedNoDenormals noDenormals;

    const auto snapshot = store.snapshot();
    engine.renderBlock (*bufferToFill.buffer, bufferToFill.startSample, bufferToFill.numSamples, snapshot);

    monitorSmoother.setTargetValue (monitorTarget.load (std::memory_order_relaxed));

    const auto numChannels = bufferToFill.buffer->getNumChannels();
    for (int i = 0; i < bufferToFill.numSamples; ++i)
    {
        const auto gain = monitorSmoother.getNextValue();
        float mono = 0.0f;

        for (int channel = 0; channel < numChannels; ++channel)
        {
            auto* data = bufferToFill.buffer->getWritePointer (channel, bufferToFill.startSample);
            data[i] *= gain;
            mono += data[i];
        }

        scopeData.push (numChannels > 0 ? mono / static_cast<float> (numChannels) : 0.0f);
    }
}

void MainComponent::releaseResources()
{
}

// =============================================================================
// State / settings
// =============================================================================
void MainComponent::loadSettingsIntoState()
{
    bpm = 110.0f;
    patternMask = 0x1111u;
    autoPreview = true;
    loudnessMatchLive = true;
    monitorVolume = 80.0;
    initialExportOptions = ExportOptions {};
    initialExportBaseName.clear();
    initialExportQueue.clear();
    trimPending = true;
    lastExportFolder = juce::File::getSpecialLocation (juce::File::userMusicDirectory);

    auto snapshot = makeDefaultSnapshot();
    currentPresetIndex = library.presets().empty() ? -1 : 0;
    dirty = false;

    if (currentPresetIndex >= 0)
        snapshot = library.presets().front().params;

    if (settingsPersistence)
    {
        const auto file = PresetLibrary::getAppDataDirectory().getChildFile ("settings.json");
        if (file.existsAsFile())
        {
            const auto parsed = juce::JSON::parse (file.loadFileAsString());
            if (auto* root = parsed.getDynamicObject())
            {
                const auto savedName = root->getProperty ("lastPresetName").toString();
                const auto savedFactory = readBool (*root, "lastPresetFactory", true);

                if (savedName.isNotEmpty() && ! library.presets().empty())
                {
                    auto index = library.findPreset (savedName, savedFactory);
                    if (index < 0)
                        index = library.findFirstPreset (savedName);
                    if (index >= 0)
                        currentPresetIndex = index;
                }

                if (currentPresetIndex >= 0)
                    snapshot = library.presets()[static_cast<size_t> (currentPresetIndex)].params;

                bool foundParams = false;
                const auto loaded = readParams (root->getProperty ("params"), snapshot, foundParams);
                if (foundParams)
                {
                    snapshot = loaded;
                    dirty = readBool (*root, "dirty", false);
                }

                bpm = static_cast<float> (juce::jlimit (40.0, 220.0, readNumber (*root, "bpm", bpm)));
                patternMask = static_cast<uint16_t> (juce::jlimit (0, 65535, static_cast<int> (std::round (
                    readNumber (*root, "patternMask", patternMask)))));
                autoPreview = readBool (*root, "autoPreview", autoPreview);
                loudnessMatchLive = readBool (*root, "loudnessMatch", loudnessMatchLive);
                monitorVolume = juce::jlimit (0.0, 100.0, readNumber (*root, "monitor", monitorVolume));

                if (auto* exportObject = root->getProperty ("export").getDynamicObject())
                {
                    const auto rate = readNumber (*exportObject, "sampleRate", initialExportOptions.sampleRate);
                    if (std::abs (rate - 44100.0) < 1.0 || std::abs (rate - 48000.0) < 1.0
                        || std::abs (rate - 88200.0) < 1.0 || std::abs (rate - 96000.0) < 1.0)
                        initialExportOptions.sampleRate = rate;

                    initialExportOptions.floatingPoint = readBool (*exportObject, "floatingPoint", false);
                    if (initialExportOptions.floatingPoint)
                    {
                        initialExportOptions.bitDepth = 32;
                    }
                    else
                    {
                        const auto bits = static_cast<int> (std::round (readNumber (*exportObject, "bitDepth", 24.0)));
                        initialExportOptions.bitDepth = bits == 16 ? 16 : 24;
                    }

                    initialExportOptions.stereo = readBool (*exportObject, "stereo", false);

                    if (exportObject->hasProperty ("normalizeMode"))
                    {
                        const auto mode = static_cast<int> (std::round (readNumber (*exportObject, "normalizeMode", 2.0)));
                        initialExportOptions.normalizeMode = static_cast<NormalizeMode> (juce::jlimit (0, 2, mode));
                    }
                    else
                    {
                        // Older settings only stored a peak-normalise flag. Keep the stronger
                        // loudness behaviour when it was on.
                        initialExportOptions.normalizeMode = readBool (*exportObject, "normalize", true)
                                                                  ? NormalizeMode::loudness
                                                                  : NormalizeMode::off;
                    }

                    // Length is always automatic now. Keep reading the old fields only so
                    // existing settings files still load cleanly, then override them below.
                    initialExportOptions.trimTail = true;
                    initialExportOptions.maxSeconds = juce::jlimit (0.1, 12.0,
                                                                   readNumber (*exportObject, "maxSeconds", 6.0));
                }

                initialExportBaseName = root->getProperty ("exportBaseName").toString().trim().substring (0, 48);

                if (const auto* queueArray = root->getProperty ("exportQueue").getArray())
                {
                    for (const auto& itemValue : *queueArray)
                    {
                        auto* itemObject = itemValue.getDynamicObject();
                        if (itemObject == nullptr)
                            continue;

                        bool foundQueueParams = false;
                        const auto queueParams = readParams (itemObject->getProperty ("params"),
                                                             makeDefaultSnapshot(), foundQueueParams);
                        if (! foundQueueParams)
                            continue;

                        auto queueName = itemObject->getProperty ("name").toString().trim();
                        if (queueName.isEmpty())
                            queueName = "Drumz Sound";

                        initialExportQueue.push_back (QueuedSound { queueName, queueParams });
                    }
                }

                const auto folder = root->getProperty ("lastExportFolder").toString();
                if (folder.isNotEmpty() && juce::File (folder).isDirectory())
                    lastExportFolder = juce::File (folder);
            }
        }
    }

    initialExportOptions.trimTail = true;
    initialExportOptions.maxSeconds = kAutoExportMaxSeconds;

    store.setSnapshot (snapshot);
    monitorTarget.store (static_cast<float> (monitorVolume / 100.0), std::memory_order_relaxed);
    trimPending = true;
    settingsDirty = false;
}

void MainComponent::saveSettings()
{
    if (! settingsPersistence)
        return;

    juce::DynamicObject::Ptr root = new juce::DynamicObject();

    const auto presets = library.presets();
    const auto hasPreset = juce::isPositiveAndBelow (currentPresetIndex, static_cast<int> (presets.size()));
    if (hasPreset)
    {
        root->setProperty ("lastPresetName", presets[static_cast<size_t> (currentPresetIndex)].name);
        root->setProperty ("lastPresetFactory", presets[static_cast<size_t> (currentPresetIndex)].factory);
    }
    root->setProperty ("dirty", dirty);

    juce::DynamicObject::Ptr paramsObject = new juce::DynamicObject();
    for (const auto& spec : paramSpecs())
        paramsObject->setProperty (juce::Identifier (spec.key),
                                   static_cast<double> (store.get (spec.id)));
    root->setProperty ("params", juce::var (paramsObject.get()));
    root->setProperty ("bpm", static_cast<double> (bpm));
    root->setProperty ("patternMask", static_cast<int> (patternMask));
    root->setProperty ("autoPreview", autoPreview);
    root->setProperty ("loudnessMatch", loudnessMatchLive);
    root->setProperty ("monitor", monitorVolume);

    const auto options = exportPanel != nullptr ? exportPanel->getOptions() : initialExportOptions;
    juce::DynamicObject::Ptr exportObject = new juce::DynamicObject();
    exportObject->setProperty ("sampleRate", options.sampleRate);
    exportObject->setProperty ("bitDepth", options.bitDepth);
    exportObject->setProperty ("floatingPoint", options.floatingPoint);
    exportObject->setProperty ("stereo", options.stereo);
    exportObject->setProperty ("normalizeMode", static_cast<int> (options.normalizeMode));
    exportObject->setProperty ("normalize", options.normalizeMode != NormalizeMode::off);
    exportObject->setProperty ("trimTail", options.trimTail);
    exportObject->setProperty ("maxSeconds", options.maxSeconds);
    root->setProperty ("export", juce::var (exportObject.get()));

    juce::Array<juce::var> queueArray;
    if (exportPanel != nullptr)
    {
        for (const auto& queued : exportPanel->getQueuedSounds())
        {
            juce::DynamicObject::Ptr itemObject = new juce::DynamicObject();
            itemObject->setProperty ("name", queued.name);

            juce::DynamicObject::Ptr queueParams = new juce::DynamicObject();
            for (const auto& spec : paramSpecs())
                queueParams->setProperty (juce::Identifier (spec.key),
                                          static_cast<double> (queued.params[static_cast<size_t> (spec.id)]));
            itemObject->setProperty ("params", juce::var (queueParams.get()));
            queueArray.add (juce::var (itemObject.get()));
        }
    }
    root->setProperty ("exportQueue", queueArray);
    root->setProperty ("exportBaseName", exportPanel != nullptr ? exportPanel->getExportBaseName() : juce::String());
    root->setProperty ("lastExportFolder", lastExportFolder.getFullPathName());

    const auto directory = PresetLibrary::getAppDataDirectory();
    directory.createDirectory();
    const auto file = directory.getChildFile ("settings.json");
    file.replaceWithText (juce::JSON::toString (juce::var (root.get()), true));

    settingsDirty = false;
}

void MainComponent::markSettingsDirty()
{
    if (! settingsPersistence)
        return;

    settingsDirty = true;
    lastSettingsChangeMs = juce::Time::getMillisecondCounterHiRes();
}

// =============================================================================
// UI construction
// =============================================================================
void MainComponent::configureButton (juce::TextButton& button, const juce::String& text, const juce::String& tooltip,
                                     juce::Colour background, juce::Colour foreground)
{
    button.setButtonText (text);
    button.setTooltip (tooltip);
    button.setColour (juce::TextButton::buttonColourId, background);
    button.setColour (juce::TextButton::textColourOffId, foreground);
    button.setColour (juce::TextButton::textColourOnId, theme::ink);
    button.setWantsKeyboardFocus (false);
    addAndMakeVisible (button);
}

void MainComponent::buildHeader()
{
    presetNameLabel.setFont (theme::displayFont (24.0f, true));
    presetNameLabel.setColour (juce::Label::textColourId, theme::text);
    presetNameLabel.setJustificationType (juce::Justification::centredLeft);
    presetNameLabel.setInterceptsMouseClicks (false, false);
    presetNameLabel.setMinimumHorizontalScale (0.65f);
    addAndMakeVisible (presetNameLabel);

    presetInfoLabel.setFont (theme::uiFont (9.4f));
    presetInfoLabel.setColour (juce::Label::textColourId, theme::muted);
    presetInfoLabel.setJustificationType (juce::Justification::centredLeft);
    presetInfoLabel.setInterceptsMouseClicks (false, false);
    presetInfoLabel.setMinimumHorizontalScale (0.65f);
    addAndMakeVisible (presetInfoLabel);

    previousPresetButton = std::make_unique<IconButton> (IconButton::Icon::previous, IconButton::Style::ghost,
                                                         theme::muted,
                                                         [this] { selectAdjacentPreset (-1); });
    previousPresetButton->setTooltip ("Previous preset");
    addAndMakeVisible (*previousPresetButton);

    nextPresetButton = std::make_unique<IconButton> (IconButton::Icon::next, IconButton::Style::ghost,
                                                     theme::muted, [this] { selectAdjacentPreset (1); });
    nextPresetButton->setTooltip ("Next preset");
    addAndMakeVisible (*nextPresetButton);

    configureButton (mutateButton, "MUTATE", "Nudge a few parameters for a nearby variation.", theme::panelHigh,
                     theme::text);
    configureButton (randomButton, "RANDOM", "Roll an entirely new patch.", theme::panelHigh, theme::text);
    configureButton (initButton, "INIT", "Reset every parameter to the neutral starting patch.", theme::panelHigh,
                     theme::text);
    configureButton (undoButton, "UNDO", "Undo the last sound edit (Ctrl+Z).", theme::panelHigh, theme::text);
    configureButton (triggerButton, "TRIGGER", "Fire one hit of the current sound (T).", theme::accent, theme::ink);

    mutateButton.onClick = [this] { mutateCurrent(); };
    randomButton.onClick = [this] { randomiseCurrent(); };
    initButton.onClick = [this] { resetToInit(); };
    undoButton.onClick = [this] { undo(); };
    triggerButton.onClick = [this] { triggerManual(); };
}

void MainComponent::buildTransportStrip()
{
    playButton = std::make_unique<IconButton> (IconButton::Icon::play, IconButton::Style::filled, theme::accent,
                                               [this] { toggleTransport(); });
    playButton->setTooltip ("Start or stop the audition pattern (Space).");
    addAndMakeVisible (*playButton);

    stopButton = std::make_unique<IconButton> (IconButton::Icon::stop, IconButton::Style::outline, theme::text,
                                               [this] { stopTransport(); });
    stopButton->setTooltip ("Stop playback and silence ringing voices (Esc).");
    addAndMakeVisible (*stopButton);

    bpmSlider = std::make_unique<OptionSlider> ("TEMPO", 40.0, 220.0, false, bpm, " BPM", theme::accent, 0,
                                                [this] (double value)
                                                {
                                                    bpm = static_cast<float> (value);
                                                    engine.setTempo (bpm);
                                                    markSettingsDirty();
                                                });
    bpmSlider->setTooltip ("Audition pattern tempo, 40 to 220 BPM.");
    addAndMakeVisible (*bpmSlider);

    autoPreviewToggle = std::make_unique<ToggleSwitch> ("AUTO AUDITION", autoPreview, theme::amp,
                                                        [this] (bool state)
                                                        {
                                                            autoPreview = state;
                                                            if (autoPreview && previewPending)
                                                                lastParamChangeMs = juce::Time::getMillisecondCounterHiRes();
                                                            markSettingsDirty();
                                                        });
    autoPreviewToggle->setTooltip (
        "When on, turning any control re-fires the sound once your hand pauses for a moment.");
    addAndMakeVisible (*autoPreviewToggle);

    loudnessMatchToggle = std::make_unique<ToggleSwitch> ("LOUDNESS MATCH", loudnessMatchLive, theme::amp,
                                                          [this] (bool state)
                                                          {
                                                              loudnessMatchLive = state;
                                                              if (loudnessMatchLive)
                                                              {
                                                                  trimPending = true;
                                                                  lastParamChangeMs = juce::Time::getMillisecondCounterHiRes();
                                                              }
                                                              else
                                                              {
                                                                  trimPending = false;
                                                                  engine.setAuditionGain (1.0f);
                                                              }
                                                              markSettingsDirty();
                                                          });
    loudnessMatchToggle->setTooltip (
        "Matches perceived loudness between patches while auditioning. It never changes the exported sound.");
    addAndMakeVisible (*loudnessMatchToggle);

    monitorSlider = std::make_unique<OptionSlider> ("MONITOR", 0.0, 100.0, false, monitorVolume, "%", theme::accent,
                                                    0,
                                                    [this] (double value)
                                                    {
                                                        monitorVolume = value;
                                                        monitorTarget.store (static_cast<float> (value / 100.0),
                                                                             std::memory_order_relaxed);
                                                        markSettingsDirty();
                                                    });
    monitorSlider->setTooltip ("Monitoring level only. It does not change the exported WAV.");
    addAndMakeVisible (*monitorSlider);

    stepGrid = std::make_unique<StepGrid> (patternMask, theme::accent, theme::amp,
                                           [this] (uint16_t newMask)
                                           {
                                               patternMask = newMask;
                                               engine.setPatternMask (patternMask);
                                               markSettingsDirty();
                                           });
    addAndMakeVisible (*stepGrid);
}

ParamEditCallbacks MainComponent::makeParamCallbacks()
{
    ParamEditCallbacks callbacks;
    callbacks.onEdited = [this] { markParameterEdited(); };
    callbacks.onGestureStart = [this] { beginParameterGesture(); };
    callbacks.onRandomizeSection = [this] (ParamSection section) { randomiseSectionOnly (section); };
    callbacks.onMutateSection = [this] (ParamSection section) { mutateSectionOnly (section); };
    return callbacks;
}

void MainComponent::buildParamArea()
{
    paramCanvas = new juce::Component();
    paramsViewport.setViewedComponent (paramCanvas, true);
    paramsViewport.setScrollBarsShown (true, false);
    paramsViewport.setScrollBarThickness (8);
    paramsViewport.setOpaque (false);
    addAndMakeVisible (paramsViewport);

    const auto callbacks = makeParamCallbacks();

    auto addCard = [this, &callbacks] (const juce::String& title, juce::Colour accent, ParamSection section,
                                       std::vector<ParamId> knobs, std::vector<ParamId> sliders,
                                       std::optional<HeaderSelectorSpec> selector, bool wideSelector = false)
    {
        auto* card = new ParamCard (title, accent, section, store, callbacks, std::move (knobs),
                                    std::move (sliders), std::move (selector), wideSelector);
        paramCanvas->addAndMakeVisible (card);
        cards.push_back (card);
    };

    addCard ("SOURCE", theme::source, ParamSection::source,
             { ParamId::pitch, ParamId::pitchEnv, ParamId::pitchTime, ParamId::pulseWidth,
               ParamId::partialRatio, ParamId::partialMix, ParamId::fmRatio, ParamId::fmAmount,
               ParamId::fmFeedback, ParamId::fmDecay, ParamId::ringAmount, ParamId::ringRatio,
               ParamId::noiseAmount, ParamId::noiseTone, ParamId::fold },
             {},
             HeaderSelectorSpec { ParamId::wave, { "SINE", "TRI", "SAW", "SQR", "PULSE" } });

    addCard ("FILTER + COMB", theme::filter, ParamSection::filterComb,
             { ParamId::cutoff, ParamId::resonance, ParamId::filterEnv, ParamId::filterDecay,
               ParamId::combTune, ParamId::combFeedback, ParamId::combMix },
             {},
             HeaderSelectorSpec { ParamId::filterMode, { "LP", "BP", "HP", "NOTCH" } });

    addCard ("AMP + SHAPE", theme::amp, ParamSection::ampShape,
             { ParamId::ampAttack, ParamId::ampHold, ParamId::ampDecay, ParamId::level },
             { ParamId::drive, ParamId::crush, ParamId::decimate }, std::nullopt);

    addCard ("TRANSIENT", theme::pink, ParamSection::transient,
             { ParamId::transientLevel, ParamId::transientTune, ParamId::transientDecay }, {},
             HeaderSelectorSpec { ParamId::transientType,
                                  { "OFF", "CLAP", "CLAVE", "WOOD", "SLAP", "ANVIL", "BRAKE", "SHAKER", "TAMB",
                                    "BONGO", "DARBUKA", "GUIRO" } },
             true);

    addCard ("MOTION", theme::motion, ParamSection::motion, { ParamId::lfoRate, ParamId::lfoDepth }, {},
             HeaderSelectorSpec { ParamId::lfoTarget, { "OFF", "PITCH", "CUTOFF", "FOLD", "AMP", "PAN" } });

    addCard ("SPACE", theme::space, ParamSection::space,
             { ParamId::delayTime, ParamId::delayFeedback, ParamId::delayMix, ParamId::delayMod,
               ParamId::reverbSize, ParamId::reverbDamp, ParamId::reverbPre, ParamId::reverbMix,
               ParamId::width },
             {}, std::nullopt);
}

void MainComponent::buildRightColumn()
{
    rightCanvas = new juce::Component();
    rightViewport.setViewedComponent (rightCanvas, true);
    rightViewport.setScrollBarsShown (true, false);
    rightViewport.setScrollBarThickness (8);
    rightViewport.setOpaque (false);
    addAndMakeVisible (rightViewport);

    scopePanel = new ScopePanel (scopeData, theme::accent);
    rightCanvas->addAndMakeVisible (*scopePanel);

    exportPanel = new ExportPanel (initialExportOptions,
                                   [this] { markSettingsDirty(); },
                                   [this] { exportCurrentSound(); },
                                   [this] { exportAllSounds(); },
                                   [this] { addCurrentToExportQueue(); },
                                   [this] { exportQueuedSounds(); },
                                   [this] { markSettingsDirty(); });
    rightCanvas->addAndMakeVisible (*exportPanel);

    if (initialExportBaseName.isNotEmpty())
        exportPanel->setExportBaseName (initialExportBaseName);
    initialExportBaseName.clear();

    for (const auto& queued : initialExportQueue)
        exportPanel->addQueuedSound (queued.name, queued.params);
    initialExportQueue.clear();
}

void MainComponent::attachShortcutListener (juce::Component& component)
{
    component.addKeyListener (this);
    for (int i = 0; i < component.getNumChildComponents(); ++i)
        if (auto* child = component.getChildComponent (i))
            attachShortcutListener (*child);
}

void MainComponent::buildUi()
{
    setLookAndFeel (&lookAndFeel);
    setOpaque (true);
    setWantsKeyboardFocus (true);

    buildHeader();
    buildTransportStrip();
    buildParamArea();
    buildRightColumn();

    LibraryCallbacks libraryCallbacks;
    libraryCallbacks.onPresetSelected = [this] (int index) { applyPreset (index, true, true); };
    libraryCallbacks.onSave = [this] { promptForNameThenSave (false); };
    libraryCallbacks.onSaveAs = [this] { promptForNameThenSave (true); };
    libraryCallbacks.onDelete = [this] { deleteCurrentPreset(); };
    libraryCallbacks.onRevealFolder = [this] { library.revealUserDirectory(); };

    libraryPanel = std::make_unique<LibraryPanel> (library, libraryCallbacks);
    addAndMakeVisible (*libraryPanel);

    addChildComponent (dialog);

    tooltipWindow = std::make_unique<juce::TooltipWindow> (nullptr, 650);
    tooltipWindow->setLookAndFeel (&lookAndFeel);

    attachShortcutListener (*this);

    rng.setSeed (juce::Time::getHighResolutionTicks());
}

// =============================================================================
// Painting / layout
// =============================================================================
void MainComponent::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    g.fillAll (theme::background);

    juce::ColourGradient topGlow (theme::accent.withAlpha (0.075f),
                                  static_cast<float> (getWidth()) * 0.24f, -80.0f,
                                  theme::background.withAlpha (0.0f),
                                  static_cast<float> (getWidth()) * 0.55f, 80.0f, true);
    g.setGradientFill (topGlow);
    g.fillRect (bounds);

    juce::ColourGradient lowerGlow (theme::motion.withAlpha (0.035f),
                                    static_cast<float> (getWidth()) * 0.1f, static_cast<float> (getHeight()) * 0.95f,
                                    theme::background.withAlpha (0.0f),
                                    static_cast<float> (getWidth()) * 0.3f, static_cast<float> (getHeight()) * 0.65f,
                                    true);
    g.setGradientFill (lowerGlow);
    g.fillRect (bounds);

    // Subtle engraved grid, visible in the gaps between panels.
    g.setColour (theme::text.withAlpha (0.018f));
    for (int x = 0; x < getWidth(); x += 48)
        g.drawVerticalLine (x, 0.0f, static_cast<float> (getHeight()));
    for (int y = 0; y < getHeight(); y += 48)
        g.drawHorizontalLine (y, 0.0f, static_cast<float> (getWidth()));

    // Brand mark and wordmark.
    const auto markArea = juce::Rectangle<float> (18.0f, 22.0f, 40.0f, 40.0f);
    g.setColour (theme::accent);
    g.fillRoundedRectangle (markArea, 10.0f);
    g.setColour (theme::ink);
    const float barX[] = { 27.0f, 33.0f, 39.0f, 45.0f };
    const float barH[] = { 12.0f, 24.0f, 18.0f, 9.0f };
    for (int i = 0; i < 4; ++i)
        g.fillRoundedRectangle (barX[i], 42.0f - barH[i] * 0.5f, 4.0f, barH[i], 2.0f);

    g.setColour (theme::text);
    g.setFont (theme::displayFont (27.0f, true));
    g.drawText ("DRUMZ", 68, 19, 170, 30, juce::Justification::centredLeft, true);

    g.setColour (theme::muted);
    g.setFont (theme::uiFont (8.2f, true));
    g.drawText ("PERCUSSION LAB", 69, 48, 170, 13, juce::Justification::centredLeft, true);

    // Audition strip backing panel.
    if (! stripBounds.isEmpty())
        theme::drawPanel (g, stripBounds);

    // Footer shortcuts.
    if (! footerBounds.isEmpty())
    {
        const auto y = static_cast<float> (footerBounds.getY());
        auto x = static_cast<float> (footerBounds.getX());
        const auto keyHeight = 16.0f;
        const auto font = theme::uiFont (8.5f);

        auto drawShortcut = [&] (const juce::String& key, const juce::String& description)
        {
            const auto keyWidth = juce::jmax (18.0f, theme::uiFont (8.0f, true).getStringWidthFloat (key) + 11.0f);
            theme::drawKeyCap (g, juce::Rectangle<float> (x, y, keyWidth, keyHeight), key);
            x += keyWidth + 5.0f;

            g.setColour (theme::muted);
            g.setFont (font);
            g.drawText (description, static_cast<int> (x), footerBounds.getY(), 120, footerBounds.getHeight(),
                        juce::Justification::centredLeft, false);
            x += font.getStringWidthFloat (description) + 16.0f;
        };

        drawShortcut ("SPACE", "play / stop");
        drawShortcut ("T", "trigger");
        drawShortcut ("A", "auto audition");
        drawShortcut ("CTRL+Z", "undo");

        g.setColour (theme::dim);
        g.setFont (theme::uiFont (8.2f, true));
        g.drawText ("47 PARAMETERS   /   PROCEDURAL + SAMPLED TRANSIENTS   /   V1.1.2", footerBounds.withTrimmedLeft (0),
                    juce::Justification::centredRight, false);
    }
}

void MainComponent::resized()
{
    const auto width = getWidth();
    const auto height = getHeight();
    const auto margin = 16;
    const auto headerY = 12;
    const auto headerHeight = 62;
    const auto stripY = headerY + headerHeight + 10;
    const auto stripHeight = 64;
    const auto bodyY = stripY + stripHeight + 12;
    const auto footerHeight = 18;
    const auto footerY = height - 12 - footerHeight;
    const auto bodyBottom = footerY - 8;
    const auto bodyHeight = juce::jmax (120, bodyBottom - bodyY);

    headerBounds = { margin, headerY, width - margin * 2, headerHeight };
    stripBounds = { margin, stripY, width - margin * 2, stripHeight };
    footerBounds = { margin, footerY, width - margin * 2, footerHeight };

    // Header buttons, laid out from the right.
    const auto triggerWidth = 126;
    const auto triggerHeight = 42;
    triggerButton.setBounds (width - margin - triggerWidth, headerY + 10, triggerWidth, triggerHeight);

    auto buttonX = triggerButton.getX() - 12;
    auto placeHeaderButton = [&] (juce::TextButton& button, int buttonWidth)
    {
        buttonX -= buttonWidth;
        button.setBounds (buttonX, headerY + 15, buttonWidth, 32);
        buttonX -= 6;
    };

    placeHeaderButton (undoButton, 56);
    placeHeaderButton (initButton, 48);
    placeHeaderButton (randomButton, 66);
    placeHeaderButton (mutateButton, 66);
    const auto actionsLeft = buttonX + 6;

    const auto navX = 248;
    previousPresetButton->setBounds (navX, headerY + 17, 28, 28);
    nextPresetButton->setBounds (navX + 32, headerY + 17, 28, 28);

    const auto nameX = navX + 72;
    const auto nameWidth = juce::jmax (120, actionsLeft - 16 - nameX);
    presetNameLabel.setBounds (nameX, headerY + 2, nameWidth, 34);
    presetInfoLabel.setBounds (nameX, headerY + 35, nameWidth, 20);

    // Audition strip.
    const auto stripInnerY = stripBounds.getY();
    playButton->setBounds (stripBounds.getX() + 12, stripInnerY + 12, 40, 40);
    stopButton->setBounds (playButton->getRight() + 8, stripInnerY + 16, 32, 32);
    bpmSlider->setBounds (stopButton->getRight() + 18, stripInnerY + 18, 160, 28);

    monitorSlider->setBounds (stripBounds.getRight() - 12 - 154, stripInnerY + 18, 154, 28);
    loudnessMatchToggle->setBounds (monitorSlider->getX() - 10 - 142, stripInnerY + 19, 142, 26);
    autoPreviewToggle->setBounds (loudnessMatchToggle->getX() - 10 - 142, stripInnerY + 19, 142, 26);

    const auto stepsX = bpmSlider->getRight() + 18;
    const auto stepsAvailable = autoPreviewToggle->getX() - 12 - stepsX;
    if (stepsAvailable > 80)
    {
        const auto stepsWidth = juce::jmin (760, stepsAvailable);
        const auto stepsCentred = stepsX + juce::jmax (0, (stepsAvailable - stepsWidth) / 2);
        stepGrid->setBounds (stepsCentred, stripInnerY + 8, stepsWidth, 48);
    }
    else if (stepGrid != nullptr)
    {
        stepGrid->setBounds (stepsX, stripInnerY + 8, juce::jmax (40, stepsAvailable), 48);
    }

    // Main body columns.
    const auto sidebarWidth = 212;
    const auto rightWidth = 296;
    const auto columnGap = 12;

    if (libraryPanel != nullptr)
        libraryPanel->setBounds (margin, bodyY, sidebarWidth, bodyHeight);

    const auto centreX = margin + sidebarWidth + columnGap;
    const auto rightX = width - margin - rightWidth;
    const auto centreWidth = juce::jmax (200, rightX - columnGap - centreX);

    paramsViewport.setBounds (centreX, bodyY, centreWidth, bodyHeight);
    rightViewport.setBounds (rightX, bodyY, rightWidth, bodyHeight);

    if (cards.size() >= 6 && paramCanvas != nullptr)
    {
        int leftHeight = cards[0]->getPreferredHeight() + 10 + cards[1]->getPreferredHeight();
        int rightHeight = cards[2]->getPreferredHeight() + 10 + cards[3]->getPreferredHeight() + 10
                          + cards[4]->getPreferredHeight() + 10 + cards[5]->getPreferredHeight();
        auto contentHeight = juce::jmax (leftHeight, rightHeight) + 2;
        const auto needsScroll = contentHeight > paramsViewport.getHeight();
        const auto contentWidth = juce::jmax (240, paramsViewport.getWidth()
                                                        - (needsScroll ? paramsViewport.getScrollBarThickness() : 0));
        paramCanvas->setSize (contentWidth, contentHeight);

        const auto columnWidth = (contentWidth - 10) / 2;
        const auto rightColumnX = columnWidth + 10;

        int y = 0;
        cards[0]->setBounds (0, y, columnWidth, cards[0]->getPreferredHeight());
        y += cards[0]->getPreferredHeight() + 10;
        cards[1]->setBounds (0, y, columnWidth, cards[1]->getPreferredHeight());

        y = 0;
        cards[2]->setBounds (rightColumnX, y, columnWidth, cards[2]->getPreferredHeight());
        y += cards[2]->getPreferredHeight() + 10;
        cards[3]->setBounds (rightColumnX, y, columnWidth, cards[3]->getPreferredHeight());
        y += cards[3]->getPreferredHeight() + 10;
        cards[4]->setBounds (rightColumnX, y, columnWidth, cards[4]->getPreferredHeight());
        y += cards[4]->getPreferredHeight() + 10;
        cards[5]->setBounds (rightColumnX, y, columnWidth, cards[5]->getPreferredHeight());
    }

    if (rightCanvas != nullptr && scopePanel != nullptr && exportPanel != nullptr)
    {
        const auto contentHeight = ScopePanel::preferredHeight + 10 + ExportPanel::preferredHeight;
        const auto needsScroll = contentHeight > rightViewport.getHeight();
        const auto contentWidth = juce::jmax (200, rightViewport.getWidth()
                                                        - (needsScroll ? rightViewport.getScrollBarThickness() : 0));
        rightCanvas->setSize (contentWidth, contentHeight);

        scopePanel->setBounds (0, 0, contentWidth, ScopePanel::preferredHeight);
        exportPanel->setBounds (0, ScopePanel::preferredHeight + 10, contentWidth, ExportPanel::preferredHeight);
    }

    if (dialog.isVisible())
        dialog.setBounds (getLocalBounds());
}

// =============================================================================
// Presets
// =============================================================================
void MainComponent::refreshAllParamControls()
{
    for (auto* card : cards)
        card->refreshFromStore();
}

void MainComponent::updateHeaderText()
{
    const auto presets = library.presets();
    const auto hasPreset = juce::isPositiveAndBelow (currentPresetIndex, static_cast<int> (presets.size()));

    if (hasPreset)
    {
        const auto& preset = presets[static_cast<size_t> (currentPresetIndex)];
        presetNameLabel.setText (preset.name + (dirty ? "  *" : ""), juce::dontSendNotification);

        auto info = preset.category.toUpperCase();
        if (preset.description.isNotEmpty())
            info += "   /   " + preset.description;
        presetInfoLabel.setText (info, juce::dontSendNotification);
    }
    else
    {
        presetNameLabel.setText (juce::String ("UNTITLED") + (dirty ? "  *" : ""), juce::dontSendNotification);
        presetInfoLabel.setText ("NO PRESET LOADED", juce::dontSendNotification);
    }
}

void MainComponent::setDirty (bool shouldBeDirty)
{
    if (dirty == shouldBeDirty)
        return;

    dirty = shouldBeDirty;
    updateHeaderText();
    markSettingsDirty();
}

void MainComponent::refreshLibrarySelection (bool scrollToCurrent)
{
    if (libraryPanel != nullptr)
        libraryPanel->refresh (currentPresetIndex, scrollToCurrent);
}

void MainComponent::applyPreset (int presetIndex, bool previewAfter, bool rememberUndo)
{
    const auto presets = library.presets();
    if (! juce::isPositiveAndBelow (presetIndex, static_cast<int> (presets.size())))
        return;

    if (rememberUndo)
        pushUndo();

    const auto& preset = presets[static_cast<size_t> (presetIndex)];
    store.setSnapshot (preset.params);
    currentPresetIndex = presetIndex;
    dirty = false;

    refreshAllParamControls();
    updateHeaderText();
    refreshLibrarySelection (true);

    trimPending = true;
    lastParamChangeMs = juce::Time::getMillisecondCounterHiRes();

    if (previewAfter && autoPreview && ! engine.isTransportPlayRequested())
        previewPending = true;

    markSettingsDirty();
}

void MainComponent::selectAdjacentPreset (int delta)
{
    const auto count = static_cast<int> (library.presets().size());
    if (count == 0)
        return;

    const auto current = juce::isPositiveAndBelow (currentPresetIndex, count) ? currentPresetIndex : 0;
    const auto next = (current + delta + count) % count;
    applyPreset (next, true, true);
}

void MainComponent::savePreset (bool forcePrompt)
{
    promptForNameThenSave (forcePrompt);
}

void MainComponent::promptForNameThenSave (bool forcePrompt)
{
    const auto presets = library.presets();
    const auto hasPreset = juce::isPositiveAndBelow (currentPresetIndex, static_cast<int> (presets.size()));
    const Preset* current = hasPreset ? &presets[static_cast<size_t> (currentPresetIndex)] : nullptr;

    if (! forcePrompt && current != nullptr && ! current->factory)
    {
        writeUserPreset (current->name, current->description, true);
        return;
    }

    auto initialName = juce::String ("New Patch");
    auto description = juce::String ("User patch");

    if (current != nullptr)
    {
        initialName = current->name + " Copy";
        description = current->description.isNotEmpty() ? current->description : "User patch";
    }

    if (dialog.isVisible())
        return;

    auto safe = juce::Component::SafePointer<MainComponent> (this);
    dialog.open ("SAVE PRESET", "Name this sound. It will be stored in your user library.", true, initialName, "SAVE",
                 theme::accent,
                 [safe, description] (juce::String name)
                 {
                     auto* self = safe.getComponent();
                     if (self == nullptr)
                         return;

                     if (self->library.userPresetFileExists (name))
                         self->showOverwriteConfirmation (name, description);
                     else
                     {
                         self->writeUserPreset (name, description, false);
                         self->grabKeyboardFocus();
                     }
                 });
}

void MainComponent::showOverwriteConfirmation (juce::String name, const juce::String& description)
{
    auto safe = juce::Component::SafePointer<MainComponent> (this);
    dialog.open ("OVERWRITE PRESET", "A user preset called '" + name + "' already exists. Replace the old version?",
                 false, {}, "REPLACE", theme::danger,
                 [safe, name, description] (juce::String)
                 {
                     if (auto* self = safe.getComponent())
                     {
                         self->writeUserPreset (name, description, true);
                         self->grabKeyboardFocus();
                     }
                 });
}

void MainComponent::writeUserPreset (juce::String name, const juce::String& description, bool overwriteExisting)
{
    juce::String error;
    if (! library.writeUserPreset (name, description, store.snapshot(), overwriteExisting, &error))
    {
        if (exportPanel != nullptr)
            exportPanel->setStatus ("PRESET SAVE FAILED: " + error, theme::danger);
        return;
    }

    const auto index = library.findPreset (name, false);
    if (index >= 0)
        currentPresetIndex = index;

    dirty = false;
    updateHeaderText();
    refreshAllParamControls();
    refreshLibrarySelection (true);
    markSettingsDirty();

    if (exportPanel != nullptr)
        exportPanel->setStatus ("PRESET SAVED: " + name, theme::amp);
}

void MainComponent::deleteCurrentPreset()
{
    const auto presets = library.presets();
    if (! juce::isPositiveAndBelow (currentPresetIndex, static_cast<int> (presets.size())))
        return;

    const auto& preset = presets[static_cast<size_t> (currentPresetIndex)];
    if (preset.factory)
        return;

    auto safe = juce::Component::SafePointer<MainComponent> (this);
    dialog.open ("DELETE PRESET", "Remove '" + preset.name + "' from your user library? This cannot be undone.", false, {},
                 "DELETE", theme::danger,
                 [safe] (juce::String)
                 {
                     auto* self = safe.getComponent();
                     if (self == nullptr)
                         return;

                     juce::String error;
                     const auto deletedIndex = self->currentPresetIndex;
                     if (self->library.deleteUserPreset (deletedIndex, &error))
                     {
                         const auto remaining = static_cast<int> (self->library.presets().size());
                         if (remaining == 0)
                         {
                             self->currentPresetIndex = -1;
                             self->store.resetToDefaults();
                             self->dirty = false;
                             self->refreshAllParamControls();
                             self->updateHeaderText();
                             self->refreshLibrarySelection (false);
                             self->trimPending = true;
                             self->lastParamChangeMs = juce::Time::getMillisecondCounterHiRes();
                         }
                         else
                         {
                             self->applyPreset (juce::jlimit (0, remaining - 1, deletedIndex), true, false);
                         }
                         self->markSettingsDirty();
                     }
                     else if (self->exportPanel != nullptr)
                     {
                         self->exportPanel->setStatus ("DELETE FAILED: " + error, theme::danger);
                     }

                     self->grabKeyboardFocus();
                 });
}

// =============================================================================
// Editing
// =============================================================================
void MainComponent::markParameterEdited()
{
    if (! dirty)
    {
        dirty = true;
        updateHeaderText();
    }

    previewPending = true;
    trimPending = true;
    lastParamChangeMs = juce::Time::getMillisecondCounterHiRes();
    markSettingsDirty();
}

void MainComponent::beginParameterGesture()
{
    pushUndo();
}

void MainComponent::pushUndo()
{
    const auto snapshot = store.snapshot();
    if (! undoStack.empty() && undoStack.back() == snapshot)
    {
        updateUndoButton();
        return;
    }

    undoStack.push_back (snapshot);
    if (undoStack.size() > 48)
        undoStack.erase (undoStack.begin());
    updateUndoButton();
}

void MainComponent::undo()
{
    if (undoStack.empty())
        return;

    const auto snapshot = undoStack.back();
    undoStack.pop_back();
    store.setSnapshot (snapshot);
    dirty = true;

    refreshAllParamControls();
    updateHeaderText();
    updateUndoButton();

    previewPending = true;
    trimPending = true;
    lastParamChangeMs = juce::Time::getMillisecondCounterHiRes();
    markSettingsDirty();
}

void MainComponent::updateUndoButton()
{
    undoButton.setEnabled (! undoStack.empty());
}

void MainComponent::randomiseCurrent()
{
    pushUndo();
    store.setSnapshot (randomiseAll (rng));
    refreshAllParamControls();
    markParameterEdited();
    updateUndoButton();
}

void MainComponent::mutateCurrent()
{
    pushUndo();
    store.setSnapshot (mutateSnapshot (store.snapshot(), rng, 0.15f));
    refreshAllParamControls();
    markParameterEdited();
    updateUndoButton();
}

void MainComponent::randomiseSectionOnly (ParamSection section)
{
    pushUndo();
    store.setSnapshot (randomiseSection (store.snapshot(), section, rng));
    refreshAllParamControls();
    markParameterEdited();
    updateUndoButton();
}

void MainComponent::mutateSectionOnly (ParamSection section)
{
    pushUndo();
    store.setSnapshot (mutateSection (store.snapshot(), section, rng, 0.15f));
    refreshAllParamControls();
    markParameterEdited();
    updateUndoButton();
}

void MainComponent::resetToInit()
{
    pushUndo();
    store.setSnapshot (makeDefaultSnapshot());
    refreshAllParamControls();
    markParameterEdited();
    updateUndoButton();
}

// =============================================================================
// Transport / audition
// =============================================================================
void MainComponent::toggleTransport()
{
    setTransportRequested (! engine.isTransportPlayRequested());
}

void MainComponent::setTransportRequested (bool shouldPlay)
{
    engine.setTransportPlaying (shouldPlay);

    if (playButton != nullptr)
    {
        playButton->setIcon (shouldPlay ? IconButton::Icon::pause : IconButton::Icon::play);
        playButton->setTooltip (shouldPlay ? "Stop the audition pattern (Space)."
                                           : "Start the audition pattern (Space).");
    }

    if (shouldPlay)
    {
        if (loudnessMatchLive && trimPending)
            updateAuditionTrim();
        previewPending = false;
    }
    else if (stepGrid != nullptr)
    {
        stepGrid->setPlayhead (-1);
    }
}

void MainComponent::stopTransport()
{
    setTransportRequested (false);
    engine.requestAllNotesOff();
    previewPending = false;
}

void MainComponent::triggerManual()
{
    previewPending = false;
    engine.triggerPolyphonic();
}

void MainComponent::auditionOnce()
{
    triggerManual();
}

void MainComponent::triggerPreviewNow()
{
    engine.triggerPreview();
    lastPreviewTriggerMs = juce::Time::getMillisecondCounterHiRes();
    previewPending = false;
}

void MainComponent::schedulePreview()
{
    previewPending = true;
    lastParamChangeMs = juce::Time::getMillisecondCounterHiRes();
}

void MainComponent::updateAuditionTrim()
{
    trimPending = false;

    if (! loudnessMatchLive)
    {
        engine.setAuditionGain (1.0f);
        return;
    }

    // The live trim is derived from the same loudness target used for loudness-matched export.
    // It is applied to monitoring only, so exported audio and the saved parameters are untouched.
    engine.setAuditionGain (monitoringGainForPatch (store.snapshot(), 48000.0, 2.0));
}

void MainComponent::updateAudioStatus()
{
    if (scopePanel == nullptr)
        return;

    auto* device = deviceManager.getCurrentAudioDevice();
    if (device != nullptr)
    {
        const auto rate = device->getCurrentSampleRate();
        const auto rateKhz = rate / 1000.0;
        const auto text = "LIVE  " + juce::String (rateKhz, (std::abs (rateKhz - std::round (rateKhz)) < 0.05 ? 0 : 1))
                          + " kHz";
        scopePanel->setStatus (text, theme::amp);
        scopePanel->setAudioAvailable (true);
    }
    else
    {
        scopePanel->setStatus ("NO OUTPUT", theme::danger);
        scopePanel->setAudioAvailable (false);
    }
}

// =============================================================================
// Export
// =============================================================================
void MainComponent::addCurrentToExportQueue()
{
    if (exportPanel == nullptr)
        return;

    const auto presets = library.presets();
    const auto hasPreset = juce::isPositiveAndBelow (currentPresetIndex, static_cast<int> (presets.size()));

    auto name = hasPreset ? presets[static_cast<size_t> (currentPresetIndex)].name : juce::String ("Drumz Sound");
    name = name.trim();
    if (name.isEmpty())
        name = "Drumz Sound";

    if (dirty)
        name += " (edited)";

    exportPanel->addQueuedSound (name, store.snapshot());
    exportPanel->setStatus ("ADDED TO LIST: " + name.toUpperCase(), theme::accent);
    markSettingsDirty();
}

void MainComponent::exportQueuedSounds()
{
    if (exportPanel == nullptr || exportPanel->getQueueSize() == 0)
        return;

    const auto folder = lastExportFolder.isDirectory() ? lastExportFolder
                                                       : juce::File::getSpecialLocation (juce::File::userMusicDirectory);

    fileChooser = std::make_unique<juce::FileChooser> ("Choose a folder for the export list", folder, "*");

    auto safe = juce::Component::SafePointer<MainComponent> (this);
    fileChooser->launchAsync (juce::FileBrowserComponent::openMode
                                  | juce::FileBrowserComponent::canSelectDirectories,
                              [safe] (const juce::FileChooser& chooser)
                              {
                                  auto* self = safe.getComponent();
                                  if (self == nullptr || self->exportPanel == nullptr
                                      || self->exportPanel->getQueueSize() == 0)
                                      return;

                                  const auto targetFolder = chooser.getResult();
                                  if (targetFolder == juce::File())
                                      return;

                                  auto sounds = self->exportPanel->getQueuedSounds();
                                  const auto count = sounds.size();
                                  self->exportPanel->setStatus (
                                      "RENDERING " + juce::String (static_cast<int> (count)) + " SOUNDS...",
                                      theme::accent);

                                  auto options = self->exportPanel->getOptions();
                                  auto baseName = self->exportPanel->getExportBaseName();

                                  auto callback = [safe] (int exported, int failed, bool cancelled, juce::File folder)
                                  {
                                      if (auto* owner = safe.getComponent())
                                          owner->handleBatchFinished (exported, failed, cancelled, folder);
                                  };

                                  auto* thread = new BatchExportThread (std::move (sounds), std::move (baseName), options,
                                                                        targetFolder, std::move (callback));
                                  thread->launchThread();
                                  self->grabKeyboardFocus();
                              });
}

void MainComponent::exportCurrentSound()
{
    if (exportPanel == nullptr)
        return;

    const auto presets = library.presets();
    const auto hasPreset = juce::isPositiveAndBelow (currentPresetIndex, static_cast<int> (presets.size()));
    auto stem = hasPreset ? PresetLibrary::sanitiseFilename (presets[static_cast<size_t> (currentPresetIndex)].name)
                          : juce::String ("Drumz Sound");
    if (stem.isEmpty())
        stem = "Drumz Sound";

    const auto folder = lastExportFolder.isDirectory() ? lastExportFolder
                                                       : juce::File::getSpecialLocation (juce::File::userMusicDirectory);
    const auto suggested = nextAvailableExportFile (folder, stem);

    fileChooser = std::make_unique<juce::FileChooser> ("Export WAV", suggested, "*.wav");

    auto safe = juce::Component::SafePointer<MainComponent> (this);
    fileChooser->launchAsync (juce::FileBrowserComponent::saveMode
                                  | juce::FileBrowserComponent::canSelectFiles
                                  | juce::FileBrowserComponent::warnAboutOverwriting,
                              [safe] (const juce::FileChooser& chooser)
                              {
                                  auto* self = safe.getComponent();
                                  if (self == nullptr)
                                      return;

                                  auto file = chooser.getResult();
                                  if (file == juce::File())
                                      return;

                                  if (! file.hasFileExtension ("wav"))
                                      file = file.withFileExtension ("wav");

                                  self->handleSingleExport (file);
                                  self->grabKeyboardFocus();
                              });
}

void MainComponent::handleSingleExport (const juce::File& targetFile)
{
    if (exportPanel == nullptr)
        return;

    const auto options = exportPanel->getOptions();
    juce::String error;
    const auto ok = exportPresetToFile (targetFile, store.snapshot(), options, &error);

    if (ok)
    {
        lastExportFolder = targetFile.getParentDirectory();
        exportPanel->setStatus ("SAVED: " + targetFile.getFileName(), theme::amp);
        markSettingsDirty();
    }
    else
    {
        exportPanel->setStatus ("EXPORT FAILED: " + error, theme::danger);
    }
}

void MainComponent::exportAllSounds()
{
    if (exportPanel == nullptr)
        return;

    const auto folder = lastExportFolder.isDirectory() ? lastExportFolder
                                                       : juce::File::getSpecialLocation (juce::File::userMusicDirectory);

    fileChooser = std::make_unique<juce::FileChooser> ("Choose a folder for the WAV library", folder, "*");

    auto safe = juce::Component::SafePointer<MainComponent> (this);
    fileChooser->launchAsync (juce::FileBrowserComponent::openMode
                                  | juce::FileBrowserComponent::canSelectDirectories,
                              [safe] (const juce::FileChooser& chooser)
                              {
                                  auto* self = safe.getComponent();
                                  if (self == nullptr || self->exportPanel == nullptr)
                                      return;

                                  const auto targetFolder = chooser.getResult();
                                  if (targetFolder == juce::File())
                                      return;

                                  self->exportPanel->setStatus ("RENDERING LIBRARY...", theme::accent);

                                  std::vector<QueuedSound> sounds;
                                  const auto presets = self->library.presets();
                                  sounds.reserve (presets.size());
                                  for (const auto& preset : presets)
                                      sounds.push_back (QueuedSound { exportFileStem (preset, true), preset.params });
                                  auto options = self->exportPanel->getOptions();

                                  auto callback = [safe] (int exported, int failed, bool cancelled, juce::File folder)
                                  {
                                      if (auto* owner = safe.getComponent())
                                          owner->handleBatchFinished (exported, failed, cancelled, folder);
                                  };

                                  auto* thread = new BatchExportThread (std::move (sounds), juce::String(), options,
                                                                        targetFolder, std::move (callback));
                                  thread->launchThread();
                                  self->grabKeyboardFocus();
                              });
}

void MainComponent::handleBatchFinished (int exported, int failed, bool cancelled, const juce::File& folder)
{
    if (exportPanel == nullptr)
        return;

    if (failed > 0)
        exportPanel->setStatus ("EXPORTED " + juce::String (exported) + "   /   FAILED " + juce::String (failed),
                                theme::danger);
    else if (cancelled)
        exportPanel->setStatus ("CANCELLED AFTER " + juce::String (exported), theme::muted);
    else
        exportPanel->setStatus ("EXPORTED " + juce::String (exported) + " FILES TO " + folder.getFileName(),
                                theme::amp);

    if (folder.isDirectory())
    {
        lastExportFolder = folder;
        markSettingsDirty();
    }
}

// =============================================================================
// Timer / keyboard
// =============================================================================
void MainComponent::timerCallback()
{
    const auto now = juce::Time::getMillisecondCounterHiRes();

    if (stepGrid != nullptr)
        stepGrid->setPlayhead (engine.getCurrentStep());

    if (scopePanel != nullptr)
        scopePanel->refreshScope();

    updateAudioStatus();

    if (loudnessMatchLive && trimPending && ! dialog.isVisible() && now - lastParamChangeMs >= kAutoPreviewSettleMs)
        updateAuditionTrim();

    if (autoPreview && previewPending && ! engine.isTransportPlayRequested() && ! dialog.isVisible()
        && now - lastParamChangeMs >= kAutoPreviewSettleMs && now - lastPreviewTriggerMs >= kAutoPreviewMinimumMs)
    {
        triggerPreviewNow();
    }

    if (settingsDirty && now - lastSettingsChangeMs >= kSettingsAutosaveMs)
        saveSettings();
}

bool MainComponent::keyPressed (const juce::KeyPress& key)
{
    return handleShortcut (key);
}

bool MainComponent::keyPressed (const juce::KeyPress& key, juce::Component*)
{
    return handleShortcut (key);
}

bool MainComponent::handleShortcut (const juce::KeyPress& key)
{
    if (dialog.isVisible())
        return false;

    if (auto* focused = juce::Component::getCurrentlyFocusedComponent())
        if (dynamic_cast<juce::TextEditor*> (focused) != nullptr)
            return false;

    const auto code = key.getKeyCode();
    const auto modifiers = key.getModifiers();

    if (code == juce::KeyPress::spaceKey && ! modifiers.isAltDown() && ! modifiers.isCommandDown())
    {
        toggleTransport();
        return true;
    }

    if (code == juce::KeyPress::escapeKey)
    {
        stopTransport();
        return true;
    }

    if (code == 'T' && ! modifiers.isCommandDown() && ! modifiers.isAltDown())
    {
        triggerManual();
        return true;
    }

    if (code == 'A' && ! modifiers.isCommandDown() && ! modifiers.isAltDown())
    {
        if (autoPreviewToggle != nullptr)
            autoPreviewToggle->setToggleState (! autoPreview, true);
        return true;
    }

    if (code == 'Z' && modifiers.isCommandDown())
    {
        undo();
        return true;
    }

    if (code == 'S' && modifiers.isCommandDown())
    {
        promptForNameThenSave (false);
        return true;
    }

    return false;
}
} // namespace drumz
