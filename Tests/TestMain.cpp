#include "Engine.h"
#include "Export.h"
#include "Params.h"
#include "Presets.h"
#include "Randomizer.h"
#include "Transients.h"
#include "Voice.h"
#include "WavWriter.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <array>
#include <cmath>
#include <iostream>
#include <map>
#include <set>
#include <vector>

namespace
{
int failures = 0;
int checks = 0;

void check (bool condition, const juce::String& message)
{
    ++checks;
    if (! condition)
    {
        ++failures;
        std::cout << "  FAIL: " << message << "\n";
    }
}

std::unique_ptr<juce::AudioFormatReader> openWav (const juce::File& file)
{
    juce::WavAudioFormat wav;
    return std::unique_ptr<juce::AudioFormatReader> (wav.createReaderFor (file.createInputStream().release(), true));
}

float bufferPeak (const juce::AudioBuffer<float>& buffer)
{
    float peak = 0.0f;
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        peak = juce::jmax (peak, buffer.getMagnitude (ch, 0, buffer.getNumSamples()));
    return peak;
}

float bufferRms (const juce::AudioBuffer<float>& buffer)
{
    double sum = 0.0;
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
    {
        const auto* data = buffer.getReadPointer (ch);
        for (int i = 0; i < buffer.getNumSamples(); ++i)
            sum += static_cast<double> (data[i]) * data[i];
    }
    const auto count = juce::jmax (1, buffer.getNumChannels() * buffer.getNumSamples());
    return static_cast<float> (std::sqrt (sum / count));
}

void testParameterTable()
{
    std::cout << "Parameter table\n";
    const auto& specs = drumz::paramSpecs();
    check (static_cast<int> (specs.size()) == drumz::kNumParams, "spec table has the enum's parameter count");

    std::set<juce::String> keys;
    for (int i = 0; i < static_cast<int> (specs.size()); ++i)
    {
        const auto& spec = specs[static_cast<size_t> (i)];
        check (static_cast<int> (spec.id) == i, "spec order matches ParamId: " + juce::String (spec.key));
        check (juce::String (spec.key).isNotEmpty(), "parameter key is non-empty");
        check (juce::String (spec.name).isNotEmpty(), "parameter name is non-empty");
        check (keys.insert (spec.key).second, "parameter key is unique: " + juce::String (spec.key));
        check (spec.minValue < spec.maxValue, "parameter range is valid: " + juce::String (spec.key));
        check (spec.defaultValue >= spec.minValue && spec.defaultValue <= spec.maxValue,
               "default is in range: " + juce::String (spec.key));
        if (spec.control == drumz::ParamControl::Choice)
            check (! spec.choices.empty(), "choice parameter has options");
        else
            check (! spec.logarithmic || spec.minValue > 0.0f, "log parameter has a positive minimum");
    }

    check (juce::String (drumz::specFor (drumz::ParamId::width).key) == "width", "specFor(width)");
    check (drumz::paramIdFromKey ("fmFeedback") == drumz::ParamId::fmFeedback, "key lookup");
    check (drumz::paramIdFromKey ("nope") == drumz::ParamId::Count, "unknown key lookup");

    check (drumz::sectionForParam (drumz::ParamId::wave) == drumz::ParamSection::source, "wave is a source parameter");
    check (drumz::sectionForParam (drumz::ParamId::fold) == drumz::ParamSection::source, "fold is a source parameter");
    check (drumz::sectionForParam (drumz::ParamId::filterMode) == drumz::ParamSection::filterComb,
           "filterMode is a filter/comb parameter");
    check (drumz::sectionForParam (drumz::ParamId::combMix) == drumz::ParamSection::filterComb,
           "combMix is a filter/comb parameter");
    check (drumz::sectionForParam (drumz::ParamId::drive) == drumz::ParamSection::ampShape,
           "drive is an amp/shape parameter");
    check (drumz::sectionForParam (drumz::ParamId::level) == drumz::ParamSection::ampShape,
           "level is an amp/shape parameter");
    check (drumz::sectionForParam (drumz::ParamId::lfoTarget) == drumz::ParamSection::motion,
           "lfoTarget is a motion parameter");
    check (drumz::sectionForParam (drumz::ParamId::lfoDepth) == drumz::ParamSection::motion,
           "lfoDepth is a motion parameter");
    check (drumz::sectionForParam (drumz::ParamId::delayTime) == drumz::ParamSection::space,
           "delayTime is a space parameter");
    check (drumz::sectionForParam (drumz::ParamId::width) == drumz::ParamSection::space,
           "width is a space parameter");
    check (drumz::sectionForParam (drumz::ParamId::transientType) == drumz::ParamSection::transient,
           "transientType is a transient parameter");
    check (drumz::sectionForParam (drumz::ParamId::transientDecay) == drumz::ParamSection::transient,
           "transientDecay is a transient parameter");

    for (const auto& spec : specs)
    {
        if (spec.control == drumz::ParamControl::Choice)
            continue;

        for (const auto candidate : { spec.minValue, spec.defaultValue, spec.maxValue })
        {
            const auto normal = drumz::toNormalized (spec, candidate);
            const auto roundTrip = drumz::fromNormalized (spec, normal);
            const auto tolerance = juce::jmax (0.002f, std::abs (candidate) * 0.002f);
            check (std::abs (roundTrip - candidate) <= tolerance,
                   "normalised round-trip: " + juce::String (spec.key));
        }
    }

    drumz::ParameterStore store;
    check (store.snapshot() == drumz::makeDefaultSnapshot(), "store starts at defaults");
    store.set (drumz::ParamId::pitch, 99999.0f);
    check (store.get (drumz::ParamId::pitch) == drumz::specFor (drumz::ParamId::pitch).maxValue,
           "store clamps values");
    store.setNormalized (drumz::ParamId::pitch, 0.5f);
    const auto n = store.getNormalized (drumz::ParamId::pitch);
    check (std::abs (n - 0.5f) < 0.01f, "store normalised access");
}

void testFactoryAndExports (const juce::File& scratch)
{
    std::cout << "Factory presets and export\n";
    drumz::PresetLibrary library (scratch.getChildFile ("presets"));
    const auto loaded = library.reload();
    if (! loaded)
        std::cout << "  loader error: " << library.getLastError() << "\n";
    check (loaded, "factory library loads");
    const auto& presets = library.presets();
    check (presets.size() == 32, "factory library contains 32 presets");

    std::map<juce::String, int> categoryCounts;
    std::set<juce::String> names;
    for (const auto& preset : presets)
    {
        ++categoryCounts[preset.category];
        check (names.insert (preset.name.toLowerCase()).second, "preset name is unique: " + preset.name);
        check (preset.description.isNotEmpty(), "preset has a description: " + preset.name);
    }

    check (categoryCounts.size() == 8, "eight preset families");
    for (const auto& [category, count] : categoryCounts)
        check (count == 4, "four presets in " + category);

    drumz::ExportOptions options;
    options.sampleRate = 48000.0;
    options.bitDepth = 24;
    options.stereo = false;
    options.normalizeMode = drumz::NormalizeMode::peak;
    options.trimTail = true;
    options.maxSeconds = 6.0;

    const auto exportDir = scratch.getChildFile ("exports");
    exportDir.createDirectory();

    double shortest = 1.0e9;
    double longest = 0.0;
    std::set<int> durationBuckets;

    for (const auto& preset : presets)
    {
        const auto stem = drumz::exportFileStem (preset, true);
        const auto file = exportDir.getChildFile (stem + ".wav");
        juce::String error;
        const auto written = drumz::exportPresetToFile (file, preset.params, options, &error);

        if (! written)
        {
            check (false, "export " + preset.name + ": " + error);
            continue;
        }

        auto reader = openWav (file);
        if (reader == nullptr)
        {
            check (false, "WAV reader opens " + preset.name);
            continue;
        }

        const auto duration = static_cast<double> (reader->lengthInSamples) / reader->sampleRate;
        shortest = juce::jmin (shortest, duration);
        longest = juce::jmax (longest, duration);
        durationBuckets.insert (static_cast<int> (duration * 10.0));

        juce::AudioBuffer<float> audio (2, static_cast<int> (reader->lengthInSamples));
        reader->read (&audio, 0, audio.getNumSamples(), 0, true, true);
        auto peak = 0.0f;
        auto rms = 0.0f;
        int zeroCrossings = 0;
        const auto* mono = audio.getReadPointer (0);
        for (int i = 0; i < audio.getNumSamples(); ++i)
        {
            peak = juce::jmax (peak, std::abs (mono[i]));
            rms += mono[i] * mono[i];
            if (i > 0 && ((mono[i - 1] < 0.0f) != (mono[i] < 0.0f)))
                ++zeroCrossings;
        }
        rms = std::sqrt (rms / static_cast<float> (juce::jmax (1, audio.getNumSamples())));
        const auto zcRate = static_cast<double> (zeroCrossings) / juce::jmax (0.001, duration);

        check (reader->numChannels == 1, "mono export: " + preset.name);
        check (reader->bitsPerSample == 24, "24-bit export: " + preset.name);
        check (std::abs (reader->sampleRate - 48000.0) < 0.5, "48 kHz export: " + preset.name);
        check (peak > 0.85f && peak < 0.93f, "normalised to -1 dBFS: " + preset.name);
        check (std::isfinite (rms) && rms > 0.001f, "audible RMS: " + preset.name);
        check (duration > 0.02 && duration <= 6.001, "sensible duration: " + preset.name);

        bool finite = true;
        for (int i = 0; i < audio.getNumSamples() && finite; ++i)
            if (! std::isfinite (mono[i]))
                finite = false;
        check (finite, "finite samples: " + preset.name);

        std::cout << "  " << preset.name.paddedRight (' ', 16) << "  " << juce::String (duration, 2).paddedLeft (' ', 4)
                  << " s   peak " << juce::String (peak, 3) << "   rms " << juce::String (rms, 3)
                  << "   zc/s " << juce::String (zcRate, 0) << "\n";
    }

    std::cout << "  duration range: " << juce::String (shortest, 2) << " .. " << juce::String (longest, 2)
              << " s, buckets: " << static_cast<int> (durationBuckets.size()) << "\n";
    check (durationBuckets.size() >= 6, "factory bank has a useful spread of one-shot lengths");

    // ------------------------------------------- overwriting an existing WAV
    {
        const auto overwriteFile = exportDir.getChildFile ("overwrite-test.wav");
        auto longOptions = options;
        longOptions.maxSeconds = 3.0;
        longOptions.trimTail = false;
        auto longSound = drumz::makeDefaultSnapshot();
        longSound[static_cast<size_t> (drumz::ParamId::ampDecay)] = 2.5f;
        check (drumz::exportPresetToFile (overwriteFile, longSound, longOptions), "long overwrite fixture writes");
        const auto longSize = overwriteFile.getSize();

        auto shortOptions = options;
        shortOptions.maxSeconds = 0.2;
        shortOptions.trimTail = false;
        check (drumz::exportPresetToFile (overwriteFile, drumz::makeDefaultSnapshot(), shortOptions),
               "short overwrite succeeds");
        const auto shortSize = overwriteFile.getSize();
        auto overwriteReader = openWav (overwriteFile);
        check (overwriteReader != nullptr, "overwritten WAV is readable");
        if (overwriteReader != nullptr)
        {
            const auto expectedSamples = static_cast<juce::int64> (std::ceil (0.2 * 48000.0));
            check (overwriteReader->lengthInSamples == expectedSamples, "overwrite truncates to the shorter sound");
        }
        check (shortSize < longSize, "overwrite replaces the file instead of appending to it");
    }

    // ------------------------------------------------------------- file naming
    {
        const auto namingFolder = scratch.getChildFile ("naming-test");
        namingFolder.createDirectory();

        const auto next1 = drumz::nextAvailableExportFile (namingFolder, "Mud Golem");
        check (next1 == namingFolder.getChildFile ("Mud Golem.wav"), "first available export name is unnumbered");
        next1.create();

        const auto next2 = drumz::nextAvailableExportFile (namingFolder, "Mud Golem");
        check (next2 == namingFolder.getChildFile ("Mud Golem 2.wav"), "existing export name gets suffix 2");
        next2.create();

        const auto next3 = drumz::nextAvailableExportFile (namingFolder, "Mud Golem");
        check (next3 == namingFolder.getChildFile ("Mud Golem 3.wav"), "export name increments again");

        const auto otherExtension = drumz::nextAvailableExportFile (namingFolder, "Mud Golem", "aiff");
        check (otherExtension == namingFolder.getChildFile ("Mud Golem.aiff"),
               "export-name helper handles another extension");

        drumz::Preset duplicatePreset;
        duplicatePreset.name = "Number Test";
        duplicatePreset.category = "Test";
        duplicatePreset.params = presets.front().params;

        auto smallOptions = options;
        smallOptions.maxSeconds = 0.5;
        const auto duplicateFolder = scratch.getChildFile ("batch-duplicates");
        juce::String error;
        juce::File firstFile;
        juce::File secondFile;

        check (drumz::exportPreset (duplicateFolder, duplicatePreset, smallOptions, true, &error, &firstFile),
               "batch export names first file");
        check (drumz::exportPreset (duplicateFolder, duplicatePreset, smallOptions, true, &error, &secondFile),
               "batch export names second file");
        check (firstFile == duplicateFolder.getChildFile ("Test - Number Test.wav"),
               "first batch file uses category and name");
        check (secondFile == duplicateFolder.getChildFile ("Test - Number Test 2.wav"),
               "second batch file increments instead of overwriting");
        check (firstFile.existsAsFile() && secondFile.existsAsFile(), "both incremented batch files exist");
    }

    // ----------------------------------------------------------- export list
    {
        const auto queueFolder = scratch.getChildFile ("queue-export");
        auto smallOptions = options;
        smallOptions.maxSeconds = 0.5;

        std::set<juce::String> fileNames;
        auto allWritten = true;
        for (int i = 0; i < 12; ++i)
        {
            juce::File writtenFile;
            juce::String error;
            if (! drumz::exportSoundToFolder (queueFolder, "Queue Test", presets.front().params, smallOptions, &error,
                                              &writtenFile))
                allWritten = false;
            fileNames.insert (writtenFile.getFileName());
        }

        check (allWritten, "export list writes every sound");
        check (fileNames.size() == 12, "export list keeps every duplicate name separate");
        check (fileNames.count ("Queue Test.wav") == 1, "export list starts with the plain name");
        check (fileNames.count ("Queue Test 12.wav") == 1, "export list auto-increments through twelve sounds");
    }

    // ----------------------------------------------------------- auto length
    {
        auto autoOptions = options;
        autoOptions.trimTail = true;
        autoOptions.maxSeconds = drumz::kAutoExportMaxSeconds;

        auto fixedOptions = autoOptions;
        fixedOptions.trimTail = false;

        const auto autoRendered = drumz::renderForExport (presets.front().params, autoOptions);
        const auto fixedRendered = drumz::renderForExport (presets.front().params, fixedOptions);
        const auto autoSeconds = static_cast<double> (autoRendered.buffer.getNumSamples()) / autoOptions.sampleRate;
        const auto fixedSeconds = static_cast<double> (fixedRendered.buffer.getNumSamples()) / fixedOptions.sampleRate;

        check (autoSeconds > 0.02 && autoSeconds < 2.5, "short sound is trimmed to just long enough");
        check (fixedSeconds >= drumz::kAutoExportMaxSeconds - 0.001, "long render still respects the safety cap");
        check (autoSeconds < fixedSeconds, "automatic tail trim shortens the one-shot");
    }

    // ------------------------------------------------------- random base names
    {
        juce::Random seededA (12345);
        juce::Random seededB (12345);
        const auto first = drumz::makeRandomExportBaseName (seededA);
        check (first == drumz::makeRandomExportBaseName (seededB), "base-name generator is repeatable per seed");
        check (first.isNotEmpty() && first.length() <= 15 && first.containsOnly ("abcdefghijklmnopqrstuvwxyz-")
                   && first.indexOfChar ('-') > 0,
               "generated base name is short, lowercase and hyphenated");

        juce::Random random (67890);
        std::set<juce::String> generated;
        auto allReadable = true;
        for (int i = 0; i < 200; ++i)
        {
            const auto name = drumz::makeRandomExportBaseName (random);
            generated.insert (name);

            int dashes = 0;
            for (const auto c : name)
                if (c == '-')
                    ++dashes;

            if (name.isEmpty() || name.length() > 15 || dashes != 1
                || ! name.containsOnly ("abcdefghijklmnopqrstuvwxyz-"))
                allReadable = false;
        }

        check (allReadable, "all generated base names are readable filename stems");
        check (generated.size() >= 100, "base-name generator has good variety");

        juce::Random namingRandom (24680);
        const auto baseName = drumz::makeRandomExportBaseName (namingRandom);
        auto baseOptions = options;
        baseOptions.maxSeconds = 0.3;

        const auto baseFolder = scratch.getChildFile ("random-base-export");
        juce::File firstBaseFile;
        juce::File secondBaseFile;
        juce::String baseError;

        check (drumz::exportSoundToFolder (baseFolder, baseName, presets.front().params, baseOptions, &baseError,
                                           &firstBaseFile),
               "generated base exports its first sound");
        check (drumz::exportSoundToFolder (baseFolder, baseName, presets[1].params, baseOptions, &baseError,
                                           &secondBaseFile),
               "generated base exports its second sound");
        check (firstBaseFile.getFileName() == baseName + ".wav", "first list file uses the generated base");
        check (secondBaseFile.getFileName() == baseName + " 2.wav", "second list file increments the generated base");
    }

    // ------------------------------------------------------------------ formats
    const auto& reference = presets.front();
    for (const auto& spec : std::vector<drumz::ExportOptions> {
             [] { drumz::ExportOptions o; o.sampleRate = 44100.0; o.bitDepth = 16; o.stereo = false; return o; }(),
             [] { drumz::ExportOptions o; o.sampleRate = 48000.0; o.bitDepth = 24; o.stereo = true; return o; }(),
             [] { drumz::ExportOptions o; o.sampleRate = 96000.0; o.bitDepth = 32; o.floatingPoint = true; o.stereo = true; return o; }(),
             [] { drumz::ExportOptions o; o.sampleRate = 48000.0; o.bitDepth = 32; o.floatingPoint = false; o.stereo = false; return o; }() })
    {
        const auto file = exportDir.getChildFile ("format_"
                                                  + juce::String (static_cast<int> (spec.sampleRate)) + "_"
                                                  + juce::String (spec.bitDepth) + "_"
                                                  + (spec.floatingPoint ? "float" : "int") + "_"
                                                  + (spec.stereo ? "stereo" : "mono") + ".wav");
        juce::String error;
        check (drumz::exportPresetToFile (file, reference.params, spec, &error), "format export: " + error);

        auto reader = openWav (file);
        check (reader != nullptr, "format WAV opens");
        if (reader != nullptr)
        {
            check (std::abs (reader->sampleRate - spec.sampleRate) < 0.5, "format sample rate");
            check (reader->numChannels == (spec.stereo ? 2 : 1), "format channel count");
            check (reader->bitsPerSample == spec.bitDepth, "format bit depth");
            check (reader->usesFloatingPointData == spec.floatingPoint, "format sample encoding");
            check (reader->lengthInSamples > 0, "format has samples");
        }
    }

    // ----------------------------------------------------------- user presets
    auto userDir = scratch.getChildFile ("user-presets");
    drumz::PresetLibrary userLibrary (userDir);
    check (userLibrary.reload(), "fresh user library loads");
    check (userLibrary.presets().size() == presets.size(), "no user presets yet");

    auto custom = drumz::makeDefaultSnapshot();
    custom[static_cast<size_t> (drumz::ParamId::pitch)] = 123.0f;
    custom[static_cast<size_t> (drumz::ParamId::wave)] = 3.0f;
    juce::String error;
    check (userLibrary.writeUserPreset ("Squelch Test", "round-trip", custom, false, &error),
           "user preset saves: " + error);
    check (userLibrary.presets().size() == presets.size() + 1, "user preset appears after save");
    check (userLibrary.userPresetFileExists ("Squelch Test"), "user preset file exists");

    const auto userIndex = userLibrary.findPreset ("Squelch Test", false);
    check (userIndex >= 0, "user preset can be found");
    if (userIndex >= 0)
    {
        const auto& stored = userLibrary.presets()[static_cast<size_t> (userIndex)];
        check (std::abs (stored.params[static_cast<size_t> (drumz::ParamId::pitch)] - 123.0f) < 0.001f,
               "user preset pitch round-trips");
        check (stored.params[static_cast<size_t> (drumz::ParamId::wave)] == 3.0f,
               "user preset choice round-trips");
        check (stored.description == "round-trip", "user preset description round-trips");
        check (stored.category == "User", "user preset category is User");
    }

    check (! userLibrary.writeUserPreset ("Squelch Test", "collision", custom, false, &error),
           "user preset refuses silent overwrite");
    check (userLibrary.writeUserPreset ("Squelch Test", "overwritten", custom, true, &error),
           "user preset overwrite succeeds");

    const auto brokenFile = userDir.getChildFile ("broken.json");
    brokenFile.replaceWithText ("{ this is not valid json ");
    userLibrary.reload();
    check (userLibrary.presets().size() == presets.size() + 1, "broken user preset is skipped");

    if (userIndex >= 0)
    {
        const auto newIndex = userLibrary.findPreset ("Squelch Test", false);
        check (newIndex >= 0, "user preset survives reload");
        check (userLibrary.deleteUserPreset (newIndex, &error), "user preset deletes");
        check (userLibrary.presets().size() == presets.size(), "user preset removed from library");
    }

    check (drumz::PresetLibrary::sanitiseFilename ("A/B:C*D? ") == "A_B_C_D_", "filename sanitising");
    check (drumz::PresetLibrary::sanitiseFilename ("...") == "Preset", "empty filename fallback");

    // --------------------------------------------------------------- stability
    auto stress = drumz::makeDefaultSnapshot();
    stress[static_cast<size_t> (drumz::ParamId::wave)] = 4.0f;
    stress[static_cast<size_t> (drumz::ParamId::pitch)] = 300.0f;
    stress[static_cast<size_t> (drumz::ParamId::fmAmount)] = 100.0f;
    stress[static_cast<size_t> (drumz::ParamId::fmFeedback)] = 100.0f;
    stress[static_cast<size_t> (drumz::ParamId::ringAmount)] = 100.0f;
    stress[static_cast<size_t> (drumz::ParamId::noiseAmount)] = 100.0f;
    stress[static_cast<size_t> (drumz::ParamId::fold)] = 100.0f;
    stress[static_cast<size_t> (drumz::ParamId::resonance)] = 100.0f;
    stress[static_cast<size_t> (drumz::ParamId::filterEnv)] = 100.0f;
    stress[static_cast<size_t> (drumz::ParamId::combFeedback)] = 97.0f;
    stress[static_cast<size_t> (drumz::ParamId::combMix)] = 100.0f;
    stress[static_cast<size_t> (drumz::ParamId::drive)] = 100.0f;
    stress[static_cast<size_t> (drumz::ParamId::crush)] = 100.0f;
    stress[static_cast<size_t> (drumz::ParamId::decimate)] = 100.0f;
    stress[static_cast<size_t> (drumz::ParamId::ampAttack)] = 0.0005f;
    stress[static_cast<size_t> (drumz::ParamId::ampHold)] = 2.0f;
    stress[static_cast<size_t> (drumz::ParamId::ampDecay)] = 4.0f;
    stress[static_cast<size_t> (drumz::ParamId::delayFeedback)] = 95.0f;
    stress[static_cast<size_t> (drumz::ParamId::delayMix)] = 100.0f;
    stress[static_cast<size_t> (drumz::ParamId::delayMod)] = 100.0f;
    stress[static_cast<size_t> (drumz::ParamId::reverbSize)] = 100.0f;
    stress[static_cast<size_t> (drumz::ParamId::reverbMix)] = 100.0f;
    stress[static_cast<size_t> (drumz::ParamId::width)] = 200.0f;
    stress[static_cast<size_t> (drumz::ParamId::level)] = 6.0f;
    stress[static_cast<size_t> (drumz::ParamId::lfoTarget)] = 1.0f;
    stress[static_cast<size_t> (drumz::ParamId::lfoRate)] = 30.0f;
    stress[static_cast<size_t> (drumz::ParamId::lfoDepth)] = 100.0f;

    const auto stressAudio = drumz::renderOneShot (stress, 48000.0, 6.0);
    bool stressFinite = true;
    float stressPeak = 0.0f;
    for (int ch = 0; ch < 2; ++ch)
    {
        const auto* data = stressAudio.getReadPointer (ch);
        for (int i = 0; i < stressAudio.getNumSamples(); ++i)
        {
            stressFinite = stressFinite && std::isfinite (data[i]);
            stressPeak = juce::jmax (stressPeak, std::abs (data[i]));
        }
    }
    check (stressFinite, "extreme settings stay finite");
    check (stressPeak <= 1.0001f, "extreme settings stay bounded");
    check (stressPeak > 0.1f, "extreme settings still produce sound");

    // ----------------------------------------------------------- live engine
    drumz::DrumEngine previewEngine;
    previewEngine.prepare (48000.0);
    juce::AudioBuffer<float> block (2, 512);
    auto previewParams = presets.front().params;
    previewParams[static_cast<size_t> (drumz::ParamId::delayMix)] = 0.0f;
    previewParams[static_cast<size_t> (drumz::ParamId::reverbMix)] = 0.0f;
    previewEngine.triggerPreview();
    block.clear();
    previewEngine.renderBlock (block, 0, block.getNumSamples(), previewParams);
    check (bufferPeak (block) > 0.0001f, "preview trigger produces audio in the live engine");

    {
        auto quietParams = drumz::makeDefaultSnapshot();
        quietParams[static_cast<size_t> (drumz::ParamId::level)] = -20.0f;

        auto renderWithAuditionGain = [&] (float gain)
        {
            drumz::DrumEngine trimEngine;
            trimEngine.prepare (48000.0);
            trimEngine.setAuditionGain (gain);
            trimEngine.triggerPreview();

            juce::AudioBuffer<float> trimBlock (2, 4800);
            trimBlock.clear();
            trimEngine.renderBlock (trimBlock, 0, trimBlock.getNumSamples(), quietParams);
            return bufferRms (trimBlock);
        };

        const auto fullLevel = renderWithAuditionGain (1.0f);
        const auto halfLevel = renderWithAuditionGain (0.5f);
        check (fullLevel > 0.001f, "audition trim test produces audio");
        check (std::abs ((halfLevel / fullLevel) - 0.5f) < 0.01f,
               "audition trim scales direct triggers by the expected gain");
    }

    drumz::DrumEngine engine;
    engine.prepare (48000.0);
    engine.setTempo (120.0f);
    engine.setPatternMask (0xFFFFu);
    engine.setTransportPlaying (true);
    float livePeak = 0.0f;
    int maxStep = -1;
    for (int b = 0; b < 80; ++b)
    {
        block.clear();
        engine.renderBlock (block, 0, block.getNumSamples(), previewParams);
        livePeak = juce::jmax (livePeak, bufferPeak (block));
        maxStep = juce::jmax (maxStep, engine.getCurrentStep());
    }
    check (livePeak > 0.001f, "transport renders audible steps");
    check (maxStep >= 1, "transport advances through the pattern");
    check (engine.getCurrentStep() >= 0, "current step is exposed to the UI");

    engine.setTransportPlaying (false);
    for (int b = 0; b < 8; ++b)
    {
        block.clear();
        engine.renderBlock (block, 0, block.getNumSamples(), previewParams);
    }
    check (engine.getCurrentStep() == -1, "stop clears the playhead");
    check (bufferPeak (block) < 0.0001f, "stop fades the voices out");

    engine.triggerPolyphonic();
    block.clear();
    engine.renderBlock (block, 0, block.getNumSamples(), previewParams);
    check (bufferPeak (block) > 0.0001f, "manual trigger produces audio after stop");
}

juce::AudioBuffer<float> makeSineTone (float amplitude, double sampleRate, double seconds)
{
    const auto numSamples = static_cast<int> (std::ceil (seconds * sampleRate));
    juce::AudioBuffer<float> buffer (2, numSamples);

    for (int i = 0; i < numSamples; ++i)
    {
        const auto value = amplitude * static_cast<float> (std::sin (2.0 * 3.14159265358979323846 * 997.0
                                                                    * static_cast<double> (i) / sampleRate));
        buffer.setSample (0, i, value);
        buffer.setSample (1, i, value);
    }

    return buffer;
}

void testLoudnessMeter()
{
    std::cout << "Loudness meter\n";
    const auto quiet = drumz::measureIntegratedLoudness (makeSineTone (0.05f, 48000.0, 2.0), 48000.0);
    const auto loud = drumz::measureIntegratedLoudness (makeSineTone (0.10f, 48000.0, 2.0), 48000.0);

    check (quiet.valid, "meter reads a steady tone");
    check (loud.valid, "meter reads a louder steady tone");
    if (quiet.valid && loud.valid)
    {
        const auto difference = loud.integratedLufs - quiet.integratedLufs;
        check (std::abs (difference - 6.0206) < 0.25, "doubling amplitude adds about 6 dB of loudness");
    }

    juce::AudioBuffer<float> silent (2, 48000);
    silent.clear();
    check (! drumz::measureIntegratedLoudness (silent, 48000.0).valid, "meter rejects silence");
}

void testLoudnessMatching (const juce::File& scratch)
{
    std::cout << "Loudness matching\n";

    drumz::PresetLibrary library (scratch.getChildFile ("loudness-presets"));
    if (! library.reload() || library.presets().empty())
    {
        check (false, "loudness test library loads");
        return;
    }

    const auto& presets = library.presets();
    constexpr auto target = drumz::kLoudnessTargetLufs;
    constexpr auto ceiling = 0.891251; // -1 dBFS

    drumz::ExportOptions loudOptions;
    loudOptions.sampleRate = 48000.0;
    loudOptions.bitDepth = 24;
    loudOptions.stereo = false;
    loudOptions.normalizeMode = drumz::NormalizeMode::loudness;
    loudOptions.trimTail = true;
    loudOptions.maxSeconds = 6.0;

    auto peakOptions = loudOptions;
    peakOptions.normalizeMode = drumz::NormalizeMode::peak;

    double loudMin = 1.0e9;
    double loudMax = -1.0e9;
    double peakMin = 1.0e9;
    double peakMax = -1.0e9;
    double worstTargetError = 0.0;
    int withinHalfLu = 0;
    int peakLimitedCount = 0;
    double highestPeak = 0.0;

    for (const auto& preset : presets)
    {
        const auto loud = drumz::renderForExport (preset.params, loudOptions);
        const auto peak = drumz::renderForExport (preset.params, peakOptions);
        const auto loudMeter = drumz::measureIntegratedLoudness (loud.buffer, loudOptions.sampleRate);
        const auto peakMeter = drumz::measureIntegratedLoudness (peak.buffer, peakOptions.sampleRate);

        check (! loud.silent, "loudness render is audible: " + preset.name);
        check (loudMeter.valid, "loudness render measures: " + preset.name);
        check (peakMeter.valid, "peak render measures: " + preset.name);
        check (loud.peak <= ceiling + 0.002f, "loudness render respects the peak ceiling: " + preset.name);
        check (peak.peak > 0.85f && peak.peak < 0.93f, "peak render hits -1 dBFS: " + preset.name);
        check (std::isfinite (loud.appliedGainDb), "loudness gain is finite: " + preset.name);

        if (loud.peakLimited)
            ++peakLimitedCount;

        highestPeak = juce::jmax (highestPeak, loud.peak);

        if (loudMeter.valid && peakMeter.valid)
        {
            loudMin = juce::jmin (loudMin, loudMeter.integratedLufs);
            loudMax = juce::jmax (loudMax, loudMeter.integratedLufs);
            peakMin = juce::jmin (peakMin, peakMeter.integratedLufs);
            peakMax = juce::jmax (peakMax, peakMeter.integratedLufs);

            if (! loud.peakLimited)
            {
                worstTargetError = juce::jmax (worstTargetError, std::abs (loudMeter.integratedLufs - target));
                check (std::abs (loudMeter.integratedLufs - target) < 0.35,
                       "loudness target reached: " + preset.name);
            }

            if (std::abs (loudMeter.integratedLufs - target) <= 0.5)
                ++withinHalfLu;
        }

        std::cout << "  " << preset.name.paddedRight (' ', 16) << "  peak-mode " << juce::String (peakMeter.integratedLufs, 1)
                  << " LUFS   loud-mode " << juce::String (loudMeter.integratedLufs, 1) << " LUFS   peak "
                  << juce::String (loud.peak, 3) << (loud.peakLimited ? "   peak-limited" : "") << "\n";
    }

    const auto loudSpread = loudMax - loudMin;
    const auto peakSpread = peakMax - peakMin;

    std::cout << "  peak-normalised range: " << juce::String (peakMin, 1) << " .. " << juce::String (peakMax, 1)
              << " LUFS  (" << juce::String (peakSpread, 1) << " LU spread)\n";
    std::cout << "  loudness-matched range: " << juce::String (loudMin, 1) << " .. " << juce::String (loudMax, 1)
              << " LUFS  (" << juce::String (loudSpread, 1) << " LU spread)\n";
    std::cout << "  " << withinHalfLu << " / " << presets.size() << " within 0.5 LU of " << target
              << " LUFS; " << peakLimitedCount << " peak-limited; worst unconstrained target error "
              << juce::String (worstTargetError, 2) << " LU\n";

    check (loudSpread < peakSpread - 1.0, "loudness matching narrows the perceived-level spread");
    check (withinHalfLu >= static_cast<int> (presets.size()) - 6, "most factory sounds land near the loudness target");
    check (highestPeak <= ceiling + 0.002f, "loudness exports never exceed the peak ceiling");
    check (peakLimitedCount < static_cast<int> (presets.size()), "the loudness target is reachable for most sounds");

    for (const auto& name : { "Mud Golem", "Mercury Drip", "Rubber Log" })
    {
        const auto index = library.findFirstPreset (name);
        if (index < 0)
            continue;

        const auto gain = drumz::monitoringGainForPatch (library.presets()[static_cast<size_t> (index)].params, 48000.0,
                                                         2.0);
        check (std::isfinite (gain) && gain >= 0.02f && gain <= 8.0f,
               "audition gain is in range: " + juce::String (name));
        std::cout << "  audition trim " << juce::String (name).paddedRight (' ', 14) << " "
                  << juce::String (20.0 * std::log10 (static_cast<double> (gain)), 1) << " dB\n";
    }
}

bool isValidSnapshot (const drumz::ParamSnapshot& snapshot)
{
    for (const auto& spec : drumz::paramSpecs())
    {
        const auto value = snapshot[static_cast<size_t> (spec.id)];

        if (spec.control == drumz::ParamControl::Choice)
        {
            if (value < -0.0001f || value > spec.maxValue + 0.0001f
                || std::abs (value - std::round (value)) > 0.001f)
                return false;
        }
        else if (value < spec.minValue - 0.0001f || value > spec.maxValue + 0.0001f)
        {
            return false;
        }
    }

    return true;
}

void testSectionRandomizer()
{
    std::cout << "Section randomizer\n";

    juce::Random rng (0x5ec710a1);
    const auto base = drumz::randomiseAll (rng);

    const std::array<int, 6> expectedCounts { 16, 8, 7, 3, 9, 4 };
    const std::array<drumz::ParamSection, 6> sections {
        drumz::ParamSection::source, drumz::ParamSection::filterComb, drumz::ParamSection::ampShape,
        drumz::ParamSection::motion, drumz::ParamSection::space, drumz::ParamSection::transient
    };

    for (size_t sectionIndex = 0; sectionIndex < sections.size(); ++sectionIndex)
    {
        const auto section = sections[sectionIndex];
        int parameterCount = 0;

        for (const auto& spec : drumz::paramSpecs())
            if (drumz::sectionForParam (spec.id) == section)
                ++parameterCount;

        check (parameterCount == expectedCounts[sectionIndex],
               "section has the expected parameter count: " + juce::String (static_cast<int> (section)));

        bool randomIsolated = true;
        bool mutateIsolated = true;
        bool randomValid = true;
        bool mutateValid = true;
        bool randomChangesSection = false;
        bool mutateChangesSection = false;

        for (int iteration = 0; iteration < 12; ++iteration)
        {
            const auto randomised = drumz::randomiseSection (base, section, rng);
            const auto mutated = drumz::mutateSection (base, section, rng, 0.15f);

            randomValid = randomValid && isValidSnapshot (randomised);
            mutateValid = mutateValid && isValidSnapshot (mutated);

            bool randomDiffers = false;
            bool mutateDiffers = false;

            for (const auto& spec : drumz::paramSpecs())
            {
                const auto i = static_cast<size_t> (spec.id);
                const auto inSection = drumz::sectionForParam (spec.id) == section;

                if (! inSection)
                {
                    if (randomised[i] != base[i])
                        randomIsolated = false;
                    if (mutated[i] != base[i])
                        mutateIsolated = false;
                }
                else
                {
                    randomDiffers = randomDiffers || randomised[i] != base[i];
                    mutateDiffers = mutateDiffers || mutated[i] != base[i];
                }
            }

            randomChangesSection = randomChangesSection || randomDiffers;
            mutateChangesSection = mutateChangesSection || mutateDiffers;

            if (section == drumz::ParamSection::motion)
            {
                const auto target = static_cast<int> (std::round (randomised[static_cast<size_t> (
                    drumz::ParamId::lfoTarget)]));
                const auto target2 = static_cast<int> (std::round (mutated[static_cast<size_t> (
                    drumz::ParamId::lfoTarget)]));

                if (target == 0)
                    randomValid = randomValid
                                  && randomised[static_cast<size_t> (drumz::ParamId::lfoDepth)] == 0.0f;

                if (target2 == 0)
                    mutateValid = mutateValid
                                  && mutated[static_cast<size_t> (drumz::ParamId::lfoDepth)] == 0.0f;
            }
        }

        check (randomIsolated, "randomiseSection leaves other sections untouched");
        check (mutateIsolated, "mutateSection leaves other sections untouched");
        check (randomValid, "randomiseSection output is valid");
        check (mutateValid, "mutateSection output is valid");
        check (randomChangesSection, "randomiseSection changes its own section");
        check (mutateChangesSection, "mutateSection changes its own section");
    }

    for (const auto& spec : drumz::paramSpecs())
    {
        const auto section = drumz::sectionForParam (spec.id);
        check (static_cast<int> (section) >= 0 && static_cast<int> (section) < 6,
               "every parameter maps to a section");
    }
}

void testTransients()
{
    std::cout << "Transients\n";
    drumz::preloadTransientBank();
    const auto& bank = drumz::transientBank();
    check (bank.size() == 11, "embedded transient bank contains eleven sounds");
    check (drumz::transientBankSize() == static_cast<int> (bank.size()), "transient bank size accessor matches");

    int loaded = 0;
    bool finite = true;
    bool normalised = true;
    bool lengthsOk = true;

    for (const auto& sample : bank)
    {
        if (! sample.samples.empty())
            ++loaded;

        const auto duration = sample.samples.empty()
                                  ? 0.0
                                  : static_cast<double> (sample.samples.size()) / sample.sampleRate;
        if (sample.sampleRate != 44100.0 || duration < 0.15 || duration > 0.5)
            lengthsOk = false;

        float peak = 0.0f;
        for (const auto value : sample.samples)
        {
            if (! std::isfinite (value))
                finite = false;
            peak = juce::jmax (peak, std::abs (value));
        }

        if (peak < 0.85f || peak > 0.95f)
            normalised = false;
    }

    check (loaded == 11, "every embedded transient decodes");
    check (finite, "transient samples are finite");
    check (normalised, "transient samples are peak-normalised");
    check (lengthsOk, "transient samples are short and at 44.1 kHz");

    auto off = drumz::makeDefaultSnapshot();
    off[static_cast<size_t> (drumz::ParamId::transientType)] = 0.0f;
    off[static_cast<size_t> (drumz::ParamId::transientLevel)] = 100.0f;
    auto levelZero = off;
    levelZero[static_cast<size_t> (drumz::ParamId::transientLevel)] = 0.0f;

    const auto offAudio = drumz::renderOneShot (off, 48000.0, 0.4);
    const auto levelZeroAudio = drumz::renderOneShot (levelZero, 48000.0, 0.4);
    bool bypassed = offAudio.getNumSamples() == levelZeroAudio.getNumSamples();
    for (int i = 0; i < offAudio.getNumSamples() && bypassed; ++i)
        bypassed = offAudio.getSample (0, i) == levelZeroAudio.getSample (0, i);

    check (bypassed, "transient layer is bypassed when TYPE is OFF");

    const auto reference = drumz::makeDefaultSnapshot();
    const auto referenceAudio = drumz::renderOneShot (reference, 48000.0, 0.5);

    for (int type = 1; type <= 11; ++type)
    {
        auto params = drumz::makeDefaultSnapshot();
        params[static_cast<size_t> (drumz::ParamId::transientType)] = static_cast<float> (type);
        params[static_cast<size_t> (drumz::ParamId::transientLevel)] = 80.0f;

        const auto audio = drumz::renderOneShot (params, 48000.0, 0.5);
        bool differs = false;

        if (audio.getNumSamples() == referenceAudio.getNumSamples())
        {
            for (int i = 0; i < audio.getNumSamples() && ! differs; ++i)
            {
                const auto delta = std::abs (audio.getSample (0, i) - referenceAudio.getSample (0, i))
                                   + std::abs (audio.getSample (1, i) - referenceAudio.getSample (1, i));
                if (delta > 0.02f)
                    differs = true;
            }
        }

        check (differs, "transient type changes the voice: " + juce::String (type));
    }

    auto masked = drumz::makeDefaultSnapshot();
    masked[static_cast<size_t> (drumz::ParamId::cutoff)] = 40.0f;
    masked[static_cast<size_t> (drumz::ParamId::resonance)] = 90.0f;
    masked[static_cast<size_t> (drumz::ParamId::ampAttack)] = 0.30f;
    masked[static_cast<size_t> (drumz::ParamId::ampDecay)] = 0.08f;
    masked[static_cast<size_t> (drumz::ParamId::fold)] = 100.0f;
    masked[static_cast<size_t> (drumz::ParamId::drive)] = 100.0f;
    masked[static_cast<size_t> (drumz::ParamId::crush)] = 100.0f;
    masked[static_cast<size_t> (drumz::ParamId::decimate)] = 100.0f;
    auto maskedWet = masked;
    maskedWet[static_cast<size_t> (drumz::ParamId::transientType)] = 1.0f;
    maskedWet[static_cast<size_t> (drumz::ParamId::transientLevel)] = 70.0f;

    const auto maskedDryAudio = drumz::renderOneShot (masked, 48000.0, 0.5);
    const auto maskedWetAudio = drumz::renderOneShot (maskedWet, 48000.0, 0.5);
    bool maskedDiffers = false;
    for (int i = 0; i < maskedDryAudio.getNumSamples() && ! maskedDiffers; ++i)
        maskedDiffers = std::abs (maskedDryAudio.getSample (0, i) - maskedWetAudio.getSample (0, i)) > 0.05f;
    check (maskedDiffers, "transient stays audible with heavy filter, amp and shape settings");

    auto quietWet = masked;
    quietWet[static_cast<size_t> (drumz::ParamId::transientType)] = 8.0f;
    quietWet[static_cast<size_t> (drumz::ParamId::transientLevel)] = 35.0f;
    quietWet[static_cast<size_t> (drumz::ParamId::transientDecay)] = 0.015f;
    const auto quietAudio = drumz::renderOneShot (quietWet, 48000.0, 0.5);
    bool quietDiffers = false;
    for (int i = 0; i < maskedDryAudio.getNumSamples() && ! quietDiffers; ++i)
        quietDiffers = std::abs (maskedDryAudio.getSample (0, i) - quietAudio.getSample (0, i)) > 0.03f;
    check (quietDiffers, "transient survives low level and short decay without losing its attack");

    auto highDry = drumz::makeDefaultSnapshot();
    highDry[static_cast<size_t> (drumz::ParamId::wave)] = 2.0f;
    highDry[static_cast<size_t> (drumz::ParamId::pitch)] = 2200.0f;
    highDry[static_cast<size_t> (drumz::ParamId::ampDecay)] = 0.08f;
    highDry[static_cast<size_t> (drumz::ParamId::transientType)] = 0.0f;
    auto highWet = highDry;
    highWet[static_cast<size_t> (drumz::ParamId::transientType)] = 1.0f;
    highWet[static_cast<size_t> (drumz::ParamId::transientLevel)] = 50.0f;

    const auto highDryAudio = drumz::renderOneShot (highDry, 48000.0, 0.5);
    const auto highWetAudio = drumz::renderOneShot (highWet, 48000.0, 0.5);
    bool highDiffers = false;
    for (int i = 0; i < highDryAudio.getNumSamples() && ! highDiffers; ++i)
        highDiffers = std::abs (highDryAudio.getSample (0, i) - highWetAudio.getSample (0, i)) > 0.05f;
    check (highDiffers, "transient stays audible on a bright high-pitched patch");

    juce::Random sectionRandom (0x0c1a55e5);
    bool sectionAlwaysActive = true;
    for (int i = 0; i < 24; ++i)
    {
        const auto randomised = drumz::randomiseSection (drumz::makeDefaultSnapshot(), drumz::ParamSection::transient,
                                                         sectionRandom);
        if (randomised[static_cast<size_t> (drumz::ParamId::transientType)] < 0.5f)
            sectionAlwaysActive = false;
    }
    check (sectionAlwaysActive, "RAND in the transient section always enables a transient");

    auto activeBase = drumz::makeDefaultSnapshot();
    activeBase[static_cast<size_t> (drumz::ParamId::transientType)] = 1.0f;
    const auto sectionChanged = drumz::randomiseSection (activeBase, drumz::ParamSection::transient, sectionRandom);
    check (sectionChanged[static_cast<size_t> (drumz::ParamId::transientType)] > 0.5f
               && sectionChanged[static_cast<size_t> (drumz::ParamId::transientType)] != 1.0f,
           "RAND in the transient section changes away from the current transient type");

    bool sectionMutateKeepsActive = true;
    for (int i = 0; i < 24; ++i)
    {
        const auto mutated = drumz::mutateSection (activeBase, drumz::ParamSection::transient, sectionRandom, 0.15f);
        if (mutated[static_cast<size_t> (drumz::ParamId::transientType)] < 0.5f)
            sectionMutateKeepsActive = false;
    }
    check (sectionMutateKeepsActive, "MUTATE in the transient section never switches it off");

    // An immediate preview trigger after changing a parameter must start with the
    // new target values, not an in-flight smoothed snapshot.
    {
        auto settled = drumz::makeDefaultSnapshot();
        settled[static_cast<size_t> (drumz::ParamId::transientType)] = 0.0f;
        settled[static_cast<size_t> (drumz::ParamId::transientLevel)] = 0.0f;
        auto wet = settled;
        wet[static_cast<size_t> (drumz::ParamId::transientType)] = 1.0f;
        wet[static_cast<size_t> (drumz::ParamId::transientLevel)] = 70.0f;

        drumz::DrumEngine immediateEngine;
        immediateEngine.prepare (48000.0);
        juce::AudioBuffer<float> warmBlock (2, 512);
        warmBlock.clear();
        immediateEngine.renderBlock (warmBlock, 0, warmBlock.getNumSamples(), settled);
        immediateEngine.triggerPreview();

        juce::AudioBuffer<float> immediateBlock (2, 4800);
        immediateBlock.clear();
        immediateEngine.renderBlock (immediateBlock, 0, immediateBlock.getNumSamples(), wet);

        drumz::DrumEngine referenceEngine;
        referenceEngine.prepare (48000.0);
        warmBlock.clear();
        referenceEngine.renderBlock (warmBlock, 0, warmBlock.getNumSamples(), wet);
        referenceEngine.triggerPreview();

        juce::AudioBuffer<float> referenceBlock (2, 4800);
        referenceBlock.clear();
        referenceEngine.renderBlock (referenceBlock, 0, referenceBlock.getNumSamples(), wet);

        float largestDelta = 0.0f;
        for (int ch = 0; ch < immediateBlock.getNumChannels(); ++ch)
            for (int i = 0; i < immediateBlock.getNumSamples(); ++i)
                largestDelta = juce::jmax (largestDelta,
                                           std::abs (immediateBlock.getSample (ch, i)
                                                     - referenceBlock.getSample (ch, i)));

        check (bufferPeak (immediateBlock) > 0.01f, "immediate transient preview produces audio");
        check (largestDelta < 0.0001f, "preview trigger starts with the exact target transient settings");
    }

    juce::Random auditRandom (0x0badcafe);
    constexpr int auditCases = 24;
    int audibleCases = 0;
    float smallestDifference = 1.0f;
    for (int i = 0; i < auditCases; ++i)
    {
        auto dry = drumz::randomiseAll (auditRandom);
        dry[static_cast<size_t> (drumz::ParamId::transientType)] = 0.0f;
        const auto wet = drumz::randomiseSection (dry, drumz::ParamSection::transient, auditRandom);

        const auto dryAudio = drumz::renderOneShot (dry, 48000.0, 0.5);
        const auto wetAudio = drumz::renderOneShot (wet, 48000.0, 0.5);
        float difference = 0.0f;
        for (int n = 0; n < dryAudio.getNumSamples(); ++n)
            difference = juce::jmax (difference, std::abs (dryAudio.getSample (0, n) - wetAudio.getSample (0, n)));

        smallestDifference = juce::jmin (smallestDifference, difference);
        if (difference > 0.05f)
            ++audibleCases;
    }

    std::cout << "  " << audibleCases << " / " << auditCases << " random transient sections clearly audible (min diff "
              << smallestDifference << ")\n";
    check (audibleCases >= auditCases - 2, "random transient section is audible over random patches");

    auto offBase = drumz::makeDefaultSnapshot();
    offBase[static_cast<size_t> (drumz::ParamId::transientType)] = 0.0f;
    const auto offMutated = drumz::mutateSection (offBase, drumz::ParamSection::transient, sectionRandom, 0.15f);
    check (offMutated[static_cast<size_t> (drumz::ParamId::transientType)] > 0.5f,
           "MUTATE in the transient section switches on a transient when it was off");
}

void testRandomizer()
{
    std::cout << "Randomizer\n";
    juce::Random rng (0x51a7c0de);

    int radable = 0;
    const auto rounds = 12;

    for (int round = 0; round < rounds; ++round)
    {
        const auto random = drumz::randomiseAll (rng);
        bool valid = true;

        for (const auto& spec : drumz::paramSpecs())
        {
            const auto value = random[static_cast<size_t> (spec.id)];
            if (spec.control == drumz::ParamControl::Choice)
            {
                valid = valid && value >= 0.0f && value <= spec.maxValue
                        && std::abs (value - std::round (value)) < 0.001f;
            }
            else
            {
                valid = valid && value >= spec.minValue - 0.001f && value <= spec.maxValue + 0.001f;
            }
        }

        check (valid, "random patch stays inside every parameter range");

        const auto audio = drumz::renderOneShot (random, 48000.0, 0.8);
        const bool audible = bufferPeak (audio) > 0.0005f;
        if (audible)
            ++radable;

        const auto mutated = drumz::mutateSnapshot (random, rng, 0.14f);
        bool mutationValid = true;
        for (const auto& spec : drumz::paramSpecs())
        {
            const auto value = mutated[static_cast<size_t> (spec.id)];
            mutationValid = mutationValid && value >= spec.minValue - 0.001f && value <= spec.maxValue + 0.001f;
        }
        check (mutationValid, "mutated patch stays inside every parameter range");
    }

    std::cout << "  " << radable << " / " << rounds << " random patches produced audio in the first 0.8 s\n";
    check (radable >= rounds - 2, "random patches are playable");
}

int bench()
{
    const auto scratch = juce::File::getSpecialLocation (juce::File::tempDirectory)
                             .getChildFile ("DrumzBench_" + juce::String::toHexString (juce::Time::currentTimeMillis()));
    scratch.createDirectory();

    drumz::PresetLibrary library (scratch);
    library.reload();
    const auto index = library.findFirstPreset ("Hollow Choir");

    if (index < 0)
    {
        std::cout << "benchmark: preset not found\n";
        scratch.deleteRecursively();
        return 1;
    }

    auto reverbParams = library.presets()[static_cast<size_t> (index)].params;
    auto dryParams = reverbParams;
    dryParams[static_cast<size_t> (drumz::ParamId::reverbMix)] = 0.0f;
    dryParams[static_cast<size_t> (drumz::ParamId::delayMix)] = 0.0f;

    for (const auto& [name, params] : std::vector<std::pair<const char*, drumz::ParamSnapshot>> {
             { "reverb + delay", reverbParams }, { "dry", dryParams } })
    {
        const auto start = juce::Time::getMillisecondCounterHiRes();
        const auto repeats = 4;
        for (int i = 0; i < repeats; ++i)
            juce::ignoreUnused (drumz::renderOneShot (params, 48000.0, 4.0));
        const auto elapsed = juce::Time::getMillisecondCounterHiRes() - start;
        const auto secondsPerFourSecondRender = elapsed / 1000.0 / repeats;
        std::cout << "benchmark " << name << ": " << juce::String (secondsPerFourSecondRender, 3)
                  << " s for a 4 s voice (" << juce::String (4.0 / secondsPerFourSecondRender, 2)
                  << "x real time)\n";
    }

    scratch.deleteRecursively();
    return 0;
}

int run()
{
    const auto scratch = juce::File::getSpecialLocation (juce::File::tempDirectory)
                             .getChildFile ("DrumzTests_" + juce::String::toHexString (juce::Time::currentTimeMillis()));
    scratch.createDirectory();

    testParameterTable();
    testLoudnessMeter();
    testFactoryAndExports (scratch);
    testLoudnessMatching (scratch);
    testTransients();
    testRandomizer();
    testSectionRandomizer();

    scratch.deleteRecursively();

    std::cout << "\n" << (checks - failures) << " / " << checks << " checks passed.\n";

    if (failures > 0)
    {
        std::cout << failures << " FAILED.\n";
        return 1;
    }

    std::cout << "OK\n";
    return 0;
}
} // namespace

int printLengths()
{
    const auto scratch = juce::File::getSpecialLocation (juce::File::tempDirectory)
                             .getChildFile ("DrumzLengths_" + juce::String::toHexString (juce::Time::currentTimeMillis()));
    scratch.createDirectory();

    drumz::PresetLibrary library (scratch);
    library.reload();

    drumz::ExportOptions options;
    options.sampleRate = 48000.0;
    options.bitDepth = 24;
    options.stereo = true;
    options.normalizeMode = drumz::NormalizeMode::peak;
    options.trimTail = true;
    options.maxSeconds = 12.0;

    for (const auto& preset : library.presets())
    {
        const auto rendered = drumz::renderForExport (preset.params, options);
        const auto duration = static_cast<double> (rendered.buffer.getNumSamples()) / options.sampleRate;
        std::cout << preset.name.paddedRight (' ', 16) << "  " << juce::String (duration, 3) << " s\n";
    }

    scratch.deleteRecursively();
    return 0;
}

int runLoudnessOnly()
{
    const auto scratch = juce::File::getSpecialLocation (juce::File::tempDirectory)
                             .getChildFile ("DrumzLoudnessTests_"
                                            + juce::String::toHexString (juce::Time::currentTimeMillis()));
    scratch.createDirectory();

    testLoudnessMeter();
    testLoudnessMatching (scratch);
    scratch.deleteRecursively();

    std::cout << "\n" << (checks - failures) << " / " << checks << " checks passed.\n";
    if (failures > 0)
    {
        std::cout << failures << " FAILED.\n";
        return 1;
    }

    std::cout << "OK\n";
    return 0;
}

int main (int argc, char** argv)
{
    std::cout << std::unitbuf;
    try
    {
        if (argc > 1 && juce::String (argv[1]) == "--bench")
            return bench();

        if (argc > 1 && juce::String (argv[1]) == "--loudness")
            return runLoudnessOnly();

        if (argc > 1 && juce::String (argv[1]) == "--lengths")
            return printLengths();

        return run();
    }
    catch (const std::exception& e)
    {
        std::cout << "Unhandled exception: " << e.what() << "\n";
        return 2;
    }
}
