#pragma once

#include "Params.h"
#include "Presets.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

namespace drumz
{
enum class NormalizeMode
{
    off = 0,
    peak = 1,
    loudness = 2
};

inline constexpr double kLoudnessTargetLufs = -18.0;
inline constexpr double kPeakCeilingDbfs = -1.0;
inline constexpr double kAutoExportMaxSeconds = 12.0;

struct ExportOptions
{
    double sampleRate = 48000.0;
    int bitDepth = 24;
    bool floatingPoint = false;
    bool stereo = false;
    NormalizeMode normalizeMode = NormalizeMode::loudness;
    bool trimTail = true;
    double maxSeconds = kAutoExportMaxSeconds;
};

/** A sound waiting in the export list. It stores the full patch at the moment it was added. */
struct QueuedSound
{
    juce::String name;
    ParamSnapshot params {};
};

struct LoudnessReading
{
    double integratedLufs = -1000.0;
    bool valid = false;
};

struct ExportRender
{
    juce::AudioBuffer<float> buffer;
    bool silent = true;
    double peak = 0.0;
    double measuredLufs = -1000.0;   // before normalization, when measured
    double appliedGainDb = 0.0;      // normalization gain, if any
    bool peakLimited = false;        // loudness target could not be reached below the peak ceiling
};

/** K-weighted, gated integrated loudness following the ITU-R BS.1770 method. */
LoudnessReading measureIntegratedLoudness (const juce::AudioBuffer<float>& buffer, double sampleRate);

/** Linear audition gain that matches a patch to the same loudness target used for export. */
float monitoringGainForPatch (const ParamSnapshot& parameters, double sampleRate = 48000.0,
                              double maxSeconds = 2.0);

/** Renders a one-shot, trims its tail, fades the end and normalizes when requested. */
ExportRender renderForExport (const ParamSnapshot& params, const ExportOptions& options);

/** Renders one voice and returns a sampler-ready buffer. */
juce::AudioBuffer<float> renderPreview (const ParamSnapshot& params, double sampleRate = 48000.0,
                                        double maxSeconds = 6.0);

bool exportPresetToFile (const juce::File& targetFile, const ParamSnapshot& params, const ExportOptions& options,
                         juce::String* error = nullptr);

bool exportPreset (const juce::File& targetFolder, const Preset& preset, const ExportOptions& options,
                   bool includeCategoryInName, juce::String* error = nullptr, juce::File* writtenFile = nullptr);

/** Renders a named snapshot into a folder, picking the next free auto-increment filename. */
bool exportSoundToFolder (const juce::File& targetFolder, const juce::String& name, const ParamSnapshot& params,
                          const ExportOptions& options, juce::String* error = nullptr,
                          juce::File* writtenFile = nullptr);

juce::String exportFileStem (const Preset& preset, bool includeCategory);

/** Returns the first non-existing file for stem.wav, stem 2.wav, stem 3.wav, ... in a folder. */
juce::File nextAvailableExportFile (const juce::File& folder, const juce::String& stem,
                                    const juce::String& extension = ".wav");

/** Generates a short, readable lowercase base name such as "amber-fox". */
juce::String makeRandomExportBaseName (juce::Random& random);

juce::String describeExportFormat (const ExportOptions& options);
juce::String describeNormalisation (const ExportOptions& options);
} // namespace drumz
