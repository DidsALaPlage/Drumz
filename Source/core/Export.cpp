#include "Export.h"

#include "Engine.h"
#include "WavWriter.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace drumz
{
namespace
{
constexpr double kPeakCeiling = 0.8912509381; // -1 dBFS
constexpr double kLoudnessOffset = -0.691;
constexpr double kAbsoluteGateLufs = -70.0;
constexpr double kRelativeGateLu = -10.0;

struct Biquad
{
    double b0 = 1.0;
    double b1 = 0.0;
    double b2 = 0.0;
    double a1 = 0.0;
    double a2 = 0.0;
    double z1 = 0.0;
    double z2 = 0.0;

    inline double process (double x) noexcept
    {
        const auto y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
};

Biquad makeKWeightingShelf (double sampleRate)
{
    // ITU-R BS.1770 pre-filter (high shelf), re-derived for the current sample rate.
    constexpr double f0 = 1681.974450955533;
    constexpr double gainDb = 3.999843853973347;
    constexpr double q = 0.7071752369554196;

    const auto k = std::tan (3.14159265358979323846 * f0 / sampleRate);
    const auto vh = std::pow (10.0, gainDb / 20.0);
    const auto vb = std::pow (vh, 0.4996667741545416);
    const auto a0 = 1.0 + k / q + k * k;

    Biquad filter;
    filter.b0 = (vh + vb * k / q + k * k) / a0;
    filter.b1 = 2.0 * (k * k - vh) / a0;
    filter.b2 = (vh - vb * k / q + k * k) / a0;
    filter.a1 = 2.0 * (k * k - 1.0) / a0;
    filter.a2 = (1.0 - k / q + k * k) / a0;
    return filter;
}

Biquad makeKWeightingHighPass (double sampleRate)
{
    // ITU-R BS.1770 RLB high-pass, re-derived for the current sample rate.
    constexpr double f0 = 38.13547087602444;
    constexpr double q = 0.5003270373238773;

    const auto k = std::tan (3.14159265358979323846 * f0 / sampleRate);
    const auto a0 = 1.0 + k / q + k * k;

    Biquad filter;
    filter.b0 = 1.0 / a0;
    filter.b1 = -2.0 / a0;
    filter.b2 = 1.0 / a0;
    filter.a1 = 2.0 * (k * k - 1.0) / a0;
    filter.a2 = (1.0 - k / q + k * k) / a0;
    return filter;
}

float peakOf (const juce::AudioBuffer<float>& buffer) noexcept
{
    float peak = 0.0f;
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        peak = juce::jmax (peak, buffer.getMagnitude (ch, 0, buffer.getNumSamples()));
    return peak;
}

void applyFadeOut (juce::AudioBuffer<float>& buffer, int fadeSamples)
{
    const auto total = juce::jmin (fadeSamples, buffer.getNumSamples());
    if (total <= 1)
        return;

    const auto start = buffer.getNumSamples() - total;
    for (int i = 0; i < total; ++i)
    {
        const auto progress = static_cast<float> (i) / static_cast<float> (total - 1);
        const auto gain = 0.5f * (1.0f + std::cos (3.14159265358979323846f * progress));
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
            buffer.setSample (ch, start + i, buffer.getSample (ch, start + i) * gain);
    }
}

double gainDecibels (double gain) noexcept
{
    return gain > 0.0 ? 20.0 * std::log10 (gain) : -1000.0;
}

double loudnessGain (double targetLufs, double measuredLufs) noexcept
{
    return std::pow (10.0, (targetLufs - measuredLufs) / 20.0);
}
} // namespace

LoudnessReading measureIntegratedLoudness (const juce::AudioBuffer<float>& buffer, double sampleRate)
{
    LoudnessReading reading;

    const auto numChannels = juce::jmin (2, buffer.getNumChannels());
    const auto numSamples = buffer.getNumSamples();
    if (numChannels <= 0 || numSamples <= 0 || sampleRate <= 0.0)
        return reading;

    const auto blockSize = juce::jmax (1, static_cast<int> (std::llround (0.4 * sampleRate)));
    const auto hopSize = juce::jmax (1, static_cast<int> (std::llround (0.1 * sampleRate)));

    std::vector<int> starts;
    std::vector<int> lengths;

    if (numSamples < blockSize)
    {
        starts.push_back (0);
        lengths.push_back (numSamples);
    }
    else
    {
        for (int start = 0; start + blockSize <= numSamples; start += hopSize)
        {
            starts.push_back (start);
            lengths.push_back (blockSize);
        }
    }

    if (starts.empty())
        return reading;

    std::vector<double> blockEnergy (starts.size(), 0.0);
    std::vector<double> cumulative (static_cast<size_t> (numSamples) + 1, 0.0);

    for (int channel = 0; channel < numChannels; ++channel)
    {
        const auto shelf = makeKWeightingShelf (sampleRate);
        const auto highPass = makeKWeightingHighPass (sampleRate);
        auto shelfFilter = shelf;
        auto highPassFilter = highPass;

        cumulative[0] = 0.0;
        const auto* samples = buffer.getReadPointer (channel);

        for (int i = 0; i < numSamples; ++i)
        {
            const auto filtered = highPassFilter.process (shelfFilter.process (static_cast<double> (samples[i])));
            cumulative[static_cast<size_t> (i + 1)] = cumulative[static_cast<size_t> (i)] + filtered * filtered;
        }

        for (size_t block = 0; block < starts.size(); ++block)
        {
            const auto start = static_cast<size_t> (starts[block]);
            const auto length = static_cast<size_t> (lengths[block]);
            const auto energy = (cumulative[start + length] - cumulative[start]) / static_cast<double> (length);
            blockEnergy[block] += energy; // all channels have weight 1.0 for mono/stereo
        }
    }

    double absoluteSum = 0.0;
    int absoluteCount = 0;

    for (const auto energy : blockEnergy)
    {
        const auto blockLufs = kLoudnessOffset + 10.0 * std::log10 (juce::jmax (energy, 1.0e-20));
        if (blockLufs > kAbsoluteGateLufs)
        {
            absoluteSum += energy;
            ++absoluteCount;
        }
    }

    if (absoluteCount == 0 || absoluteSum <= 0.0)
        return reading;

    const auto relativeGate = kLoudnessOffset + 10.0 * std::log10 (absoluteSum / absoluteCount) + kRelativeGateLu;

    double gatedSum = 0.0;
    int gatedCount = 0;

    for (const auto energy : blockEnergy)
    {
        const auto blockLufs = kLoudnessOffset + 10.0 * std::log10 (juce::jmax (energy, 1.0e-20));
        if (blockLufs > kAbsoluteGateLufs && blockLufs > relativeGate)
        {
            gatedSum += energy;
            ++gatedCount;
        }
    }

    if (gatedCount == 0 || gatedSum <= 0.0)
        return reading;

    reading.integratedLufs = kLoudnessOffset + 10.0 * std::log10 (gatedSum / gatedCount);
    reading.valid = std::isfinite (reading.integratedLufs);
    return reading;
}

juce::AudioBuffer<float> renderPreview (const ParamSnapshot& params, double sampleRate, double maxSeconds)
{
    return renderOneShot (params, sampleRate, maxSeconds);
}

ExportRender renderForExport (const ParamSnapshot& params, const ExportOptions& options)
{
    ExportRender result;

    const auto sampleRate = juce::jlimit (8000.0, 192000.0, options.sampleRate);
    const auto maxSeconds = juce::jlimit (0.1, 12.0, options.maxSeconds);

    auto rendered = renderOneShot (params, sampleRate, maxSeconds);
    const auto renderedPeak = peakOf (rendered);

    if (renderedPeak < 1.0e-7f)
    {
        result.silent = true;
        result.buffer = juce::AudioBuffer<float> (options.stereo ? 2 : 1, static_cast<int> (sampleRate * 0.05));
        result.buffer.clear();
        return result;
    }

    int endSample = rendered.getNumSamples();

    if (options.trimTail)
    {
        // -50 dB relative to the loudest peak: low enough to keep audible tails, high enough
        // that one-shot samples do not carry seconds of inaudible reverb or feedback residue.
        const auto threshold = juce::jmax (1.0e-7f, renderedPeak * 0.00316227766f);
        int lastAudible = -1;

        for (int i = rendered.getNumSamples() - 1; i >= 0; --i)
        {
            const auto magnitude = juce::jmax (std::abs (rendered.getSample (0, i)),
                                               std::abs (rendered.getSample (1, i)));
            if (magnitude > threshold)
            {
                lastAudible = i;
                break;
            }
        }

        if (lastAudible < 0)
        {
            result.silent = true;
            result.buffer = juce::AudioBuffer<float> (options.stereo ? 2 : 1, static_cast<int> (sampleRate * 0.05));
            result.buffer.clear();
            return result;
        }

        const auto padding = static_cast<int> (std::ceil (sampleRate * 0.02));
        const auto minimumLength = static_cast<int> (std::ceil (sampleRate * 0.02));
        endSample = juce::jmin (rendered.getNumSamples(), juce::jmax (lastAudible + padding, minimumLength));
    }

    rendered.setSize (2, endSample, true, true, true);

    const auto fadeSamples = juce::jmin (static_cast<int> (std::ceil (sampleRate * 0.008)),
                                         endSample / 2);
    applyFadeOut (rendered, fadeSamples);

    if (options.stereo)
    {
        result.buffer = rendered;
    }
    else
    {
        result.buffer.setSize (1, endSample, false, true, false);
        for (int i = 0; i < endSample; ++i)
            result.buffer.setSample (0, i, 0.5f * (rendered.getSample (0, i) + rendered.getSample (1, i)));
    }

    double totalGain = 1.0;

    if (options.normalizeMode == NormalizeMode::peak)
    {
        const auto peak = peakOf (result.buffer);
        if (peak > 1.0e-8f)
        {
            totalGain = kPeakCeiling / peak;
            result.buffer.applyGain (static_cast<float> (totalGain));
        }
    }
    else if (options.normalizeMode == NormalizeMode::loudness)
    {
        const auto rawPeak = peakOf (result.buffer);
        if (rawPeak > 1.0e-8f)
        {
            // Loudness is measured at the peak-normalised level. The BS.1770 absolute gate is
            // level dependent, so measuring very quiet pre-normalised audio would misjudge its
            // gating. At this reference level the result is stable and comparable across patches.
            const auto peakGain = kPeakCeiling / rawPeak;
            totalGain = peakGain;

            result.buffer.applyGain (static_cast<float> (peakGain));

            const auto reading = measureIntegratedLoudness (result.buffer, sampleRate);
            result.measuredLufs = reading.integratedLufs;

            if (reading.valid)
            {
                const auto relativeGain = loudnessGain (kLoudnessTargetLufs, reading.integratedLufs);

                if (relativeGain >= 1.0)
                {
                    // Reaching the target would push the peak above the ceiling. Leave the sound
                    // at its peak-normalised loudness instead of squashing its transients.
                    result.peakLimited = true;
                }
                else
                {
                    result.buffer.applyGain (static_cast<float> (relativeGain));
                    totalGain = peakGain * relativeGain;
                }
            }
            else
            {
                result.peakLimited = true;
            }
        }
    }

    result.appliedGainDb = gainDecibels (totalGain);
    result.peak = peakOf (result.buffer);
    result.silent = result.peak < 1.0e-7f;
    return result;
}

float monitoringGainForPatch (const ParamSnapshot& parameters, double sampleRate, double maxSeconds)
{
    ExportOptions options;
    options.sampleRate = juce::jlimit (8000.0, 192000.0, sampleRate);
    options.stereo = true;
    options.normalizeMode = NormalizeMode::loudness;
    options.trimTail = true;
    options.maxSeconds = juce::jlimit (0.5, 3.0, maxSeconds);

    const auto analysis = renderForExport (parameters, options);
    if (analysis.silent)
        return 1.0f;

    return static_cast<float> (std::pow (10.0, analysis.appliedGainDb / 20.0));
}

bool exportPresetToFile (const juce::File& targetFile, const ParamSnapshot& params, const ExportOptions& options,
                         juce::String* error)
{
    const auto rendered = renderForExport (params, options);
    if (rendered.silent)
    {
        if (error != nullptr)
            *error = "The rendered sound is silent.";
        return false;
    }

    if (! writeWavFile (targetFile, rendered.buffer, options.sampleRate, options.floatingPoint ? 32 : options.bitDepth,
                        options.floatingPoint, error))
        return false;

    return true;
}

juce::String exportFileStem (const Preset& preset, bool includeCategory)
{
    if (includeCategory && preset.category.isNotEmpty())
        return PresetLibrary::sanitiseFilename (preset.category) + " - " + PresetLibrary::sanitiseFilename (preset.name);
    return PresetLibrary::sanitiseFilename (preset.name);
}

juce::File nextAvailableExportFile (const juce::File& folder, const juce::String& stem,
                                    const juce::String& extension)
{
    const auto suffix = extension.startsWith (".") ? extension : "." + extension;
    auto candidate = folder.getChildFile (stem + suffix);

    int number = 2;
    while (candidate.exists())
    {
        candidate = folder.getChildFile (stem + " " + juce::String (number) + suffix);
        ++number;
    }

    return candidate;
}

juce::String makeRandomExportBaseName (juce::Random& random)
{
    static const char* const adjectives[] = {
        "amber",  "ashen", "brisk",  "coral", "dusty", "fleet", "frost",  "fuzzy",  "golden", "hollow",
        "jade",   "lime",  "lunar",  "mellow", "mica", "misty", "moss",   "neon",   "nimble", "ochre",
        "onyx",   "opal",  "pale",   "quiet",  "rapid", "rust", "sage",   "silver", "slate",  "solar",
        "static", "tidal", "velvet", "vivid",  "warm",  "wild",  "zinc"
    };
    static const char* const nouns[] = {
        "badger", "beetle", "bison",  "cinder", "comet",  "crow",  "ember", "falcon", "fern",  "finch",
        "fox",    "gecko",  "goblin", "heron",  "husk",   "lynx",  "marten", "moth",  "newt",  "orbit",
        "otter",  "owl",    "panda",  "pebble", "prism",  "raven", "reed",  "rivet",  "robin", "shard",
        "spark",  "stag",   "stone",  "thorn",  "toad",   "vane",  "wren"
    };

    const auto adjective = adjectives[random.nextInt (juce::numElementsInArray (adjectives))];
    const auto noun = nouns[random.nextInt (juce::numElementsInArray (nouns))];
    return juce::String (adjective) + "-" + noun;
}

bool exportSoundToFolder (const juce::File& targetFolder, const juce::String& name, const ParamSnapshot& params,
                          const ExportOptions& options, juce::String* error, juce::File* writtenFile)
{
    if (! targetFolder.exists())
        targetFolder.createDirectory();

    auto stem = PresetLibrary::sanitiseFilename (name);
    if (stem.isEmpty())
        stem = "Drumz Sound";

    const auto file = nextAvailableExportFile (targetFolder, stem);

    if (writtenFile != nullptr)
        *writtenFile = file;

    return exportPresetToFile (file, params, options, error);
}

bool exportPreset (const juce::File& targetFolder, const Preset& preset, const ExportOptions& options,
                   bool includeCategoryInName, juce::String* error, juce::File* writtenFile)
{
    return exportSoundToFolder (targetFolder, exportFileStem (preset, includeCategoryInName), preset.params, options,
                                error, writtenFile);
}

juce::String describeExportFormat (const ExportOptions& options)
{
    juce::String rate;
    if (std::abs (options.sampleRate - 44100.0) < 1.0)
        rate = "44.1 kHz";
    else if (std::abs (options.sampleRate - 48000.0) < 1.0)
        rate = "48 kHz";
    else if (std::abs (options.sampleRate - 88200.0) < 1.0)
        rate = "88.2 kHz";
    else if (std::abs (options.sampleRate - 96000.0) < 1.0)
        rate = "96 kHz";
    else
        rate = juce::String (options.sampleRate / 1000.0, 1) + " kHz";

    const auto bits = options.floatingPoint ? juce::String ("32-bit float") : juce::String (options.bitDepth) + "-bit PCM";
    return rate + "  /  " + bits + "  /  " + (options.stereo ? "Stereo" : "Mono");
}

juce::String describeNormalisation (const ExportOptions& options)
{
    switch (options.normalizeMode)
    {
        case NormalizeMode::peak:
            return "peak -1 dBFS";
        case NormalizeMode::loudness:
            return "loudness " + juce::String (static_cast<int> (kLoudnessTargetLufs)) + " LUFS";
        case NormalizeMode::off:
        default:
            return "raw";
    }
}
} // namespace drumz
