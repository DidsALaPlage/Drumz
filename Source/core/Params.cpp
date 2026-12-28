#include "Params.h"

#include <cmath>

namespace drumz
{
namespace
{
ParamSpec makeKnob (ParamId id, const char* key, const char* name, float minValue, float maxValue,
                    float defaultValue, bool logarithmic, ParamUnit unit, int decimals, const char* description)
{
    ParamSpec s;
    s.id = id;
    s.key = key;
    s.name = name;
    s.minValue = minValue;
    s.maxValue = maxValue;
    s.defaultValue = defaultValue;
    s.logarithmic = logarithmic;
    s.unit = unit;
    s.control = ParamControl::Knob;
    s.decimals = decimals;
    s.description = description;
    return s;
}

ParamSpec makeSlider (ParamId id, const char* key, const char* name, float minValue, float maxValue,
                      float defaultValue, ParamUnit unit, const char* description)
{
    auto s = makeKnob (id, key, name, minValue, maxValue, defaultValue, false, unit, 0, description);
    s.control = ParamControl::Slider;
    return s;
}

ParamSpec makeChoice (ParamId id, const char* key, const char* name, std::vector<juce::String> choices,
                      int defaultValue, const char* description)
{
    ParamSpec s;
    s.id = id;
    s.key = key;
    s.name = name;
    s.minValue = 0.0f;
    s.maxValue = static_cast<float> (choices.size() - 1);
    s.defaultValue = static_cast<float> (defaultValue);
    s.logarithmic = false;
    s.unit = ParamUnit::Choice;
    s.control = ParamControl::Choice;
    s.decimals = 0;
    s.description = description;
    s.choices = std::move (choices);
    return s;
}

bool essentiallyInteger (float v) noexcept
{
    return std::abs (v - std::round (v)) < 0.001f;
}

juce::String formatHz (float v)
{
    if (v < 100.0f)
        return juce::String::formatted ("%.1f Hz", v);
    if (v < 1000.0f)
        return juce::String::formatted ("%.0f Hz", v);
    if (v < 10000.0f)
        return juce::String::formatted ("%.2f kHz", v / 1000.0f);
    return juce::String::formatted ("%.1f kHz", v / 1000.0f);
}

juce::String formatSeconds (float v)
{
    if (v < 0.01f)
        return juce::String::formatted ("%.2f ms", v * 1000.0f);
    if (v < 1.0f)
        return juce::String::formatted ("%.0f ms", v * 1000.0f);
    return juce::String::formatted ("%.2f s", v);
}

juce::String formatMilliseconds (float v)
{
    if (v >= 999.5f)
        return juce::String::formatted ("%.2f s", v / 1000.0f);
    if (v < 10.0f)
        return juce::String::formatted ("%.1f ms", v);
    return juce::String::formatted ("%.0f ms", v);
}

juce::String formatRatio (float v)
{
    return juce::String::formatted ("%.2f x", v);
}
} // namespace

const std::vector<ParamSpec>& paramSpecs()
{
    static const std::vector<ParamSpec> specs = []
    {
        std::vector<ParamSpec> p;
        p.reserve (kNumParams);

        // SOURCE
        p.push_back (makeChoice (ParamId::wave, "wave", "WAVE",
                                 { "SINE", "TRIANGLE", "SAW", "SQUARE", "PULSE" }, 0,
                                 "Carrier waveform. Pulse uses the Pulse Width control."));
        p.push_back (makeKnob (ParamId::pitch, "pitch", "PITCH", 20.0f, 4000.0f, 160.0f, true, ParamUnit::Hz, 1,
                               "Base pitch of the voice in Hertz, before pitch modulation."));
        p.push_back (makeKnob (ParamId::pitchEnv, "pitchEnv", "PITCH ENV", -48.0f, 48.0f, 0.0f, false,
                               ParamUnit::Semitones, 0,
                               "Starting pitch offset in semitones. It sweeps to the base pitch."));
        p.push_back (makeKnob (ParamId::pitchTime, "pitchTime", "SWEEP TIME", 0.002f, 2.0f, 0.05f, true,
                               ParamUnit::Seconds, 2,
                               "Time for the pitch envelope to settle. Short values snap, long values growl."));
        p.push_back (makeKnob (ParamId::pulseWidth, "pulseWidth", "PULSE WIDTH", 5.0f, 95.0f, 25.0f, false,
                               ParamUnit::Percent, 0, "Duty cycle of the PULSE waveform. Only active on PULSE."));
        p.push_back (makeKnob (ParamId::partialRatio, "partialRatio", "PARTIAL RATIO", 0.25f, 8.0f, 2.0f, true,
                               ParamUnit::Ratio, 2,
                               "Inharmonic second sine oscillator, as a ratio of the base pitch."));
        p.push_back (makeKnob (ParamId::partialMix, "partialMix", "PARTIAL MIX", 0.0f, 100.0f, 0.0f, false,
                               ParamUnit::Percent, 0, "Blend of the second partial into the carrier."));
        p.push_back (makeKnob (ParamId::fmRatio, "fmRatio", "FM RATIO", 0.25f, 20.0f, 2.0f, true, ParamUnit::Ratio,
                               2, "Frequency ratio of the FM modulator. Non-integers make metallic, alien tones."));
        p.push_back (makeKnob (ParamId::fmAmount, "fmAmount", "FM AMOUNT", 0.0f, 100.0f, 0.0f, false,
                               ParamUnit::Percent, 0,
                               "Modulation index pushed into the carrier. High values turn bells into noise."));
        p.push_back (makeKnob (ParamId::fmFeedback, "fmFeedback", "FM FEEDBACK", 0.0f, 100.0f, 0.0f, false,
                               ParamUnit::Percent, 0,
                               "Feeds the FM modulator back into itself. Adds unstable, screaming harmonics."));
        p.push_back (makeKnob (ParamId::fmDecay, "fmDecay", "FM DECAY", 0.003f, 2.0f, 0.12f, true,
                               ParamUnit::Seconds, 2,
                               "Decay time of the FM modulation. Short values give a bright transient."));
        p.push_back (makeKnob (ParamId::ringAmount, "ringAmount", "RING AMOUNT", 0.0f, 100.0f, 0.0f, false,
                               ParamUnit::Percent, 0, "Ring modulation amount with a second inharmonic oscillator."));
        p.push_back (makeKnob (ParamId::ringRatio, "ringRatio", "RING RATIO", 0.25f, 12.0f, 1.4142f, true,
                               ParamUnit::Ratio, 2, "Frequency ratio of the ring modulator."));
        p.push_back (makeKnob (ParamId::noiseAmount, "noiseAmount", "NOISE", 0.0f, 100.0f, 0.0f, false,
                               ParamUnit::Percent, 0, "Blends filtered white noise with the oscillator."));
        p.push_back (makeKnob (ParamId::noiseTone, "noiseTone", "NOISE TONE", 0.0f, 100.0f, 50.0f, false,
                               ParamUnit::Percent, 0,
                               "Noise color: 0 is dark and rumbling, 50 is white, 100 is thin and hissy."));
        p.push_back (makeKnob (ParamId::fold, "fold", "FOLD", 0.0f, 100.0f, 0.0f, false, ParamUnit::Percent, 0,
                               "Wavefolder drive. Bends peaks back through themselves for torn, screaming tones."));

        // FILTER + COMB
        p.push_back (makeChoice (ParamId::filterMode, "filterMode", "FILTER MODE",
                                 { "LOW PASS", "BAND PASS", "HIGH PASS", "NOTCH" }, 0,
                                 "State-variable filter response."));
        p.push_back (makeKnob (ParamId::cutoff, "cutoff", "CUTOFF", 30.0f, 18000.0f, 6000.0f, true, ParamUnit::Hz,
                               0, "Filter cutoff frequency."));
        p.push_back (makeKnob (ParamId::resonance, "resonance", "RESONANCE", 0.0f, 100.0f, 20.0f, false,
                               ParamUnit::Percent, 0,
                               "Filter emphasis. Push it into whistles, squelches and near self-oscillation."));
        p.push_back (makeKnob (ParamId::filterEnv, "filterEnv", "ENV AMOUNT", -100.0f, 100.0f, 0.0f, false,
                               ParamUnit::Percent, 0,
                               "Bipolar filter envelope depth, about +/- 5 octaves. Negative values sweep down."));
        p.push_back (makeKnob (ParamId::filterDecay, "filterDecay", "ENV DECAY", 0.003f, 3.0f, 0.15f, true,
                               ParamUnit::Seconds, 2, "Decay time of the filter envelope."));
        p.push_back (makeKnob (ParamId::combTune, "combTune", "COMB TUNE", 20.0f, 2000.0f, 180.0f, true,
                               ParamUnit::Hz, 0,
                               "Tuned feedback comb. Low values make tubes and bodies, high values make wires."));
        p.push_back (makeKnob (ParamId::combFeedback, "combFeedback", "COMB FEEDBACK", 0.0f, 97.0f, 40.0f, false,
                               ParamUnit::Percent, 0, "Resonance of the feedback comb. High values ring and whistle."));
        p.push_back (makeKnob (ParamId::combMix, "combMix", "COMB MIX", 0.0f, 100.0f, 0.0f, false,
                               ParamUnit::Percent, 0, "Blends the comb-filtered body with the filtered source."));

        // SHAPE (shown with the amp in the UI)
        p.push_back (makeSlider (ParamId::drive, "drive", "DRIVE", 0.0f, 100.0f, 0.0f, ParamUnit::Percent,
                                 "Post-envelope saturation. High values add harmonics and squash the tail."));
        p.push_back (makeSlider (ParamId::crush, "crush", "CRUSH", 0.0f, 100.0f, 0.0f, ParamUnit::Percent,
                                 "Bit-depth reduction, from 16 bits at 0 to 2 bits at 100."));
        p.push_back (makeSlider (ParamId::decimate, "decimate", "RATE REDUCE", 0.0f, 100.0f, 0.0f, ParamUnit::Percent,
                                 "Sample-and-hold rate reduction, up to 64x. Crunchy, aliased, digital debris."));

        // AMP
        p.push_back (makeKnob (ParamId::ampAttack, "ampAttack", "ATTACK", 0.0005f, 1.0f, 0.002f, true,
                               ParamUnit::Seconds, 2, "Amplitude fade-in. Very short allows clicks; long allows swells."));
        p.push_back (makeKnob (ParamId::ampHold, "ampHold", "HOLD", 0.0f, 2.0f, 0.0f, false, ParamUnit::Seconds, 2,
                               "Time the amplitude envelope stays open before decaying."));
        p.push_back (makeKnob (ParamId::ampDecay, "ampDecay", "DECAY", 0.005f, 4.0f, 0.35f, true,
                               ParamUnit::Seconds, 2, "Amplitude decay time. The core one-shot length."));
        p.push_back (makeKnob (ParamId::level, "level", "LEVEL", -24.0f, 6.0f, -3.0f, false, ParamUnit::Decibels, 1,
                               "Output level of the voice. Export normalization can compensate afterwards."));

        // MOTION
        p.push_back (makeChoice (ParamId::lfoTarget, "lfoTarget", "LFO TARGET",
                                 { "OFF", "PITCH", "CUTOFF", "FOLD", "AMP", "PAN" }, 0,
                                 "Where the sine LFO is routed. One LFO runs from the moment of the hit."));
        p.push_back (makeKnob (ParamId::lfoRate, "lfoRate", "LFO RATE", 0.1f, 30.0f, 4.0f, true, ParamUnit::Hz, 1,
                               "LFO speed. Slow values breathe, fast values growl, wobble and stutter."));
        p.push_back (makeKnob (ParamId::lfoDepth, "lfoDepth", "LFO DEPTH", 0.0f, 100.0f, 0.0f, false,
                               ParamUnit::Percent, 0, "Amount of LFO modulation applied to the selected target."));

        // SPACE
        p.push_back (makeKnob (ParamId::delayTime, "delayTime", "DELAY TIME", 1.0f, 1000.0f, 180.0f, true,
                               ParamUnit::Milliseconds, 0,
                               "Delay time. Changes smear and pitch-shift the echo while it rings."));
        p.push_back (makeKnob (ParamId::delayFeedback, "delayFeedback", "FEEDBACK", 0.0f, 95.0f, 25.0f, false,
                               ParamUnit::Percent, 0,
                               "Delay feedback. The left and right taps cross-feed for a wide ping-pong tail."));
        p.push_back (makeKnob (ParamId::delayMix, "delayMix", "DELAY MIX", 0.0f, 100.0f, 0.0f, false,
                               ParamUnit::Percent, 0, "Wet/dry blend of the stereo delay."));
        p.push_back (makeKnob (ParamId::delayMod, "delayMod", "DELAY MOD", 0.0f, 100.0f, 0.0f, false,
                               ParamUnit::Percent, 0,
                               "Modulates and offsets both delay taps. High values give a wobbly, elastic smear."));
        p.push_back (makeKnob (ParamId::reverbSize, "reverbSize", "REVERB SIZE", 0.0f, 100.0f, 40.0f, false,
                               ParamUnit::Percent, 0, "Room size of the reverb. Long values build huge, slow tails."));
        p.push_back (makeKnob (ParamId::reverbDamp, "reverbDamp", "DAMPING", 0.0f, 100.0f, 50.0f, false,
                               ParamUnit::Percent, 0, "High-frequency damping inside the reverb."));
        p.push_back (makeKnob (ParamId::reverbPre, "reverbPre", "PRE-DELAY", 0.0f, 200.0f, 0.0f, false,
                               ParamUnit::Milliseconds, 0,
                               "Waits before the reverb starts, separating the hit from its space."));
        p.push_back (makeKnob (ParamId::reverbMix, "reverbMix", "REVERB MIX", 0.0f, 100.0f, 0.0f, false,
                               ParamUnit::Percent, 0, "Wet/dry blend of the reverb."));
        p.push_back (makeKnob (ParamId::width, "width", "WIDTH", 0.0f, 200.0f, 100.0f, false, ParamUnit::Percent, 0,
                               "Stereo width of the delay/reverb image. 0 is mono, 200 is over-wide."));

        // TRANSIENT
        p.push_back (makeChoice (ParamId::transientType, "transientType", "TYPE",
                                 { "OFF", "CLAP", "CLAVE", "WOOD", "SLAP", "ANVIL", "BRAKE", "SHAKER", "TAMB", "BONGO",
                                   "DARBUKA", "GUIRO" },
                                 0,
                                 "Short CC0 sampled attack layered into the synth source. OFF keeps the voice fully "
                                 "procedural."));
        p.push_back (makeKnob (ParamId::transientLevel, "transientLevel", "LEVEL", 0.0f, 100.0f, 50.0f, false,
                               ParamUnit::Percent, 0,
                               "Level of the sampled transient layer. The layer is bypassed when TYPE is OFF."));
        p.push_back (makeKnob (ParamId::transientTune, "transientTune", "TUNE", -24.0f, 24.0f, 0.0f, false,
                               ParamUnit::Semitones, 0,
                               "Pitch of the sampled transient in semitones, relative to its recorded pitch."));
        p.push_back (makeKnob (ParamId::transientDecay, "transientDecay", "DECAY", 0.005f, 0.5f, 0.08f, true,
                               ParamUnit::Seconds, 2,
                               "Tail decay applied after the sampled transient's initial attack. Short values make "
                               "a click; long values let the attack ring."));

        return p;
    }();

    return specs;
}

ParamSection sectionForParam (ParamId id) noexcept
{
    const auto index = static_cast<int> (id);
    if (index <= static_cast<int> (ParamId::fold))
        return ParamSection::source;
    if (index <= static_cast<int> (ParamId::combMix))
        return ParamSection::filterComb;
    if (index <= static_cast<int> (ParamId::level))
        return ParamSection::ampShape;
    if (index <= static_cast<int> (ParamId::lfoDepth))
        return ParamSection::motion;
    if (index <= static_cast<int> (ParamId::width))
        return ParamSection::space;
    return ParamSection::transient;
}

const ParamSpec& specFor (ParamId id)
{
    const auto& specs = paramSpecs();
    const auto index = static_cast<int> (id);
    jassert (juce::isPositiveAndBelow (index, static_cast<int> (specs.size())));
    return specs[static_cast<size_t> (juce::jlimit (0, static_cast<int> (specs.size()) - 1, index))];
}

ParamId paramIdFromKey (const juce::String& key)
{
    for (const auto& spec : paramSpecs())
        if (key == spec.key)
            return spec.id;
    return ParamId::Count;
}

float clampParam (const ParamSpec& spec, float value) noexcept
{
    if (! std::isfinite (value))
        return spec.defaultValue;

    value = juce::jlimit (spec.minValue, spec.maxValue, value);

    if (spec.control == ParamControl::Choice)
        value = std::round (value);
    else if (spec.id == ParamId::pulseWidth || spec.id == ParamId::level)
        value = std::round (value * 10.0f) / 10.0f;

    return value;
}

float toNormalized (const ParamSpec& spec, float value) noexcept
{
    value = clampParam (spec, value);
    if (spec.unit == ParamUnit::Choice)
        return spec.maxValue > spec.minValue ? (value - spec.minValue) / (spec.maxValue - spec.minValue) : 0.0f;

    if (spec.logarithmic && spec.minValue > 0.0f)
        return static_cast<float> (std::log (static_cast<double> (value) / spec.minValue)
                                   / std::log (static_cast<double> (spec.maxValue) / spec.minValue));

    return spec.maxValue > spec.minValue ? (value - spec.minValue) / (spec.maxValue - spec.minValue) : 0.0f;
}

float fromNormalized (const ParamSpec& spec, float normalized) noexcept
{
    normalized = juce::jlimit (0.0f, 1.0f, std::isfinite (normalized) ? normalized : 0.0f);

    if (spec.logarithmic && spec.minValue > 0.0f)
        return clampParam (spec, static_cast<float> (spec.minValue
                                                     * std::pow (static_cast<double> (spec.maxValue) / spec.minValue,
                                                                 normalized)));

    return clampParam (spec, spec.minValue + (spec.maxValue - spec.minValue) * normalized);
}

juce::String formatParamChoice (const ParamSpec& spec, float value)
{
    const auto index = static_cast<int> (std::round (value));
    if (juce::isPositiveAndBelow (index, static_cast<int> (spec.choices.size())))
        return spec.choices[static_cast<size_t> (index)];
    return "-";
}

juce::String formatParamValue (ParamId id, float value)
{
    return formatParamValue (specFor (id), value);
}

juce::String formatParamValue (const ParamSpec& spec, float value)
{
    switch (spec.unit)
    {
        case ParamUnit::Choice:
            return formatParamChoice (spec, value);

        case ParamUnit::Hz:
            return formatHz (value);

        case ParamUnit::Seconds:
            return formatSeconds (value);

        case ParamUnit::Milliseconds:
            return formatMilliseconds (value);

        case ParamUnit::Semitones:
            return juce::String::formatted ("%+.0f st", value);

        case ParamUnit::Decibels:
            return std::abs (value) < 0.05f ? juce::String ("0.0 dB")
                                            : juce::String::formatted ("%+.1f dB", value);

        case ParamUnit::Ratio:
            return formatRatio (value);

        case ParamUnit::Percent:
        {
            if (spec.id == ParamId::drive)
            {
                const auto n = juce::jlimit (0.0f, 1.0f, value / 100.0f);
                const auto gainDb = 20.0f * std::log10 (1.0f + n * 24.0f);
                return gainDb < 0.05f ? juce::String ("0.0 dB") : juce::String::formatted ("%+.1f dB", gainDb);
            }
            if (spec.id == ParamId::crush)
            {
                const auto bits = 16.0f - 14.0f * juce::jlimit (0.0f, 1.0f, value / 100.0f);
                return juce::String::formatted ("%.1f bit", bits);
            }
            if (spec.id == ParamId::decimate)
            {
                const auto n = juce::jlimit (0.0f, 1.0f, value / 100.0f);
                const auto factor = 1.0f + n * n * 63.0f;
                return factor < 1.05f ? juce::String ("1x") : juce::String::formatted ("%.0fx", factor);
            }
            if (spec.id == ParamId::filterEnv)
                return value > 0.05f ? juce::String::formatted ("%+.0f%%", value)
                                     : juce::String::formatted ("%.0f%%", value);
            return juce::String::formatted ("%.0f%%", value);
        }

        case ParamUnit::Plain:
        default:
            return juce::String (value, spec.decimals);
    }
}

ParamSnapshot makeDefaultSnapshot() noexcept
{
    ParamSnapshot s {};
    for (const auto& spec : paramSpecs())
        s[static_cast<size_t> (spec.id)] = spec.defaultValue;
    return s;
}

ParamSnapshot sanitizeSnapshot (const ParamSnapshot& candidate) noexcept
{
    ParamSnapshot s {};
    for (const auto& spec : paramSpecs())
    {
        const auto i = static_cast<size_t> (spec.id);
        s[i] = clampParam (spec, candidate[i]);
    }
    return s;
}

ParameterStore::ParameterStore()
{
    resetToDefaults();
}

float ParameterStore::get (ParamId id) const noexcept
{
    return values[static_cast<size_t> (id)].load (std::memory_order_relaxed);
}

float ParameterStore::getNormalized (ParamId id) const noexcept
{
    return toNormalized (specFor (id), get (id));
}

void ParameterStore::set (ParamId id, float actualValue) noexcept
{
    const auto& spec = specFor (id);
    values[static_cast<size_t> (id)].store (clampParam (spec, actualValue), std::memory_order_relaxed);
}

void ParameterStore::setNormalized (ParamId id, float normalizedValue) noexcept
{
    const auto& spec = specFor (id);
    set (id, fromNormalized (spec, normalizedValue));
}

void ParameterStore::setSnapshot (const ParamSnapshot& snapshot) noexcept
{
    for (const auto& spec : paramSpecs())
        values[static_cast<size_t> (spec.id)].store (clampParam (spec, snapshot[static_cast<size_t> (spec.id)]),
                                                     std::memory_order_relaxed);
}

ParamSnapshot ParameterStore::snapshot() const noexcept
{
    ParamSnapshot s {};
    for (const auto& spec : paramSpecs())
        s[static_cast<size_t> (spec.id)] = values[static_cast<size_t> (spec.id)].load (std::memory_order_relaxed);
    return s;
}

void ParameterStore::resetToDefaults() noexcept
{
    setSnapshot (makeDefaultSnapshot());
}
} // namespace drumz
