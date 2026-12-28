#pragma once

#include <juce_core/juce_core.h>

#include <array>
#include <atomic>
#include <vector>

namespace drumz
{
enum class ParamId : int
{
    wave = 0,
    pitch,
    pitchEnv,
    pitchTime,
    pulseWidth,
    partialRatio,
    partialMix,
    fmRatio,
    fmAmount,
    fmFeedback,
    fmDecay,
    ringAmount,
    ringRatio,
    noiseAmount,
    noiseTone,
    fold,
    filterMode,
    cutoff,
    resonance,
    filterEnv,
    filterDecay,
    combTune,
    combFeedback,
    combMix,
    drive,
    crush,
    decimate,
    ampAttack,
    ampHold,
    ampDecay,
    level,
    lfoTarget,
    lfoRate,
    lfoDepth,
    delayTime,
    delayFeedback,
    delayMix,
    delayMod,
    reverbSize,
    reverbDamp,
    reverbPre,
    reverbMix,
    width,
    transientType,
    transientLevel,
    transientTune,
    transientDecay,
    Count
};

constexpr int kNumParams = static_cast<int> (ParamId::Count);
using ParamSnapshot = std::array<float, kNumParams>;

/** The six sound-design sections shown in the UI. */
enum class ParamSection
{
    source,
    filterComb,
    ampShape,
    motion,
    space,
    transient
};

ParamSection sectionForParam (ParamId id) noexcept;

enum class ParamUnit
{
    Hz,
    Seconds,
    Milliseconds,
    Percent,
    Semitones,
    Decibels,
    Ratio,
    Choice,
    Plain
};

enum class ParamControl
{
    Knob,
    Slider,
    Choice
};

struct ParamSpec
{
    ParamId id = ParamId::Count;
    const char* key = "";
    const char* name = "";
    float minValue = 0.0f;
    float maxValue = 1.0f;
    float defaultValue = 0.0f;
    bool logarithmic = false;
    ParamUnit unit = ParamUnit::Plain;
    ParamControl control = ParamControl::Knob;
    int decimals = 0;
    const char* description = "";
    std::vector<juce::String> choices;
};

/** Returns the global parameter table in ParamId order. */
const std::vector<ParamSpec>& paramSpecs();
const ParamSpec& specFor (ParamId id);
ParamId paramIdFromKey (const juce::String& key);

float clampParam (const ParamSpec& spec, float value) noexcept;
float toNormalized (const ParamSpec& spec, float value) noexcept;
float fromNormalized (const ParamSpec& spec, float normalized) noexcept;

juce::String formatParamValue (ParamId id, float value);
juce::String formatParamValue (const ParamSpec& spec, float value);
juce::String formatParamChoice (const ParamSpec& spec, float value);

ParamSnapshot makeDefaultSnapshot() noexcept;
ParamSnapshot sanitizeSnapshot (const ParamSnapshot& candidate) noexcept;

/** Lock-free parameter storage. The audio thread only performs atomic loads. */
class ParameterStore
{
public:
    ParameterStore();

    float get (ParamId id) const noexcept;
    float getNormalized (ParamId id) const noexcept;
    void set (ParamId id, float actualValue) noexcept;
    void setNormalized (ParamId id, float normalizedValue) noexcept;
    void setSnapshot (const ParamSnapshot& snapshot) noexcept;
    ParamSnapshot snapshot() const noexcept;
    void resetToDefaults() noexcept;

private:
    std::array<std::atomic<float>, kNumParams> values;

    JUCE_DECLARE_NON_COPYABLE (ParameterStore)
};
} // namespace drumz
