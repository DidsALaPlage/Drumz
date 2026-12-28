#include "Voice.h"

#include "Transients.h"

#include <algorithm>
#include <cmath>

namespace drumz
{
namespace
{
constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 6.28318530717958647692f;
constexpr float kSilenceThreshold = 1.0e-5f;

inline size_t idx (ParamId id) noexcept
{
    return static_cast<size_t> (id);
}

inline float wrap01 (double value) noexcept
{
    value -= std::floor (value);
    return static_cast<float> (value);
}

inline float polyBlep (float t, float dt) noexcept
{
    if (dt <= 0.0f)
        return 0.0f;

    if (t < dt)
    {
        t /= dt;
        return t + t - t * t - 1.0f;
    }

    if (t > 1.0f - dt)
    {
        t = (t - 1.0f) / dt;
        return t * t + t + t + 1.0f;
    }

    return 0.0f;
}

inline float foldIntoUnity (float x) noexcept
{
    // Triangle-fold anything outside [-1, 1] back through the edges.
    const auto wrapped = std::fmod (x + 1.0f, 4.0f);
    const auto positive = wrapped < 0.0f ? wrapped + 4.0f : wrapped;
    const auto folded = positive > 2.0f ? 4.0f - positive : positive;
    return folded - 1.0f;
}

inline float readRing (const std::vector<float>& buffer, int writeIndex, double delaySamples) noexcept
{
    const auto size = static_cast<int> (buffer.size());
    if (size < 4)
        return 0.0f;

    const auto maximumDelay = static_cast<double> (size - 2);
    const auto d = juce::jlimit (1.0, maximumDelay, delaySamples);
    auto readPosition = static_cast<double> (writeIndex) - d;

    while (readPosition < 0.0)
        readPosition += static_cast<double> (size);

    const auto i0 = static_cast<int> (readPosition) % size;
    const auto i1 = (i0 + 1) % size;
    const auto frac = static_cast<float> (readPosition - std::floor (readPosition));
    return buffer[static_cast<size_t> (i0)] * (1.0f - frac) + buffer[static_cast<size_t> (i1)] * frac;
}

inline float softClip (float x) noexcept
{
    return std::tanh (x);
}
} // namespace

VoiceParams makeVoiceParams (const ParamSnapshot& s) noexcept
{
    VoiceParams p;
    p.wave = static_cast<int> (s[idx (ParamId::wave)]);

    p.pitch = s[idx (ParamId::pitch)];
    p.pitchEnv = s[idx (ParamId::pitchEnv)];
    p.pitchTime = s[idx (ParamId::pitchTime)];
    p.pulseWidth = s[idx (ParamId::pulseWidth)];
    p.partialRatio = s[idx (ParamId::partialRatio)];
    p.partialMix = s[idx (ParamId::partialMix)];
    p.fmRatio = s[idx (ParamId::fmRatio)];
    p.fmAmount = s[idx (ParamId::fmAmount)];
    p.fmFeedback = s[idx (ParamId::fmFeedback)];
    p.fmDecay = s[idx (ParamId::fmDecay)];
    p.ringAmount = s[idx (ParamId::ringAmount)];
    p.ringRatio = s[idx (ParamId::ringRatio)];
    p.noiseAmount = s[idx (ParamId::noiseAmount)];
    p.noiseTone = s[idx (ParamId::noiseTone)];
    p.fold = s[idx (ParamId::fold)];

    p.filterMode = static_cast<int> (s[idx (ParamId::filterMode)]);
    p.cutoff = s[idx (ParamId::cutoff)];
    p.resonance = s[idx (ParamId::resonance)];
    p.filterEnv = s[idx (ParamId::filterEnv)];
    p.filterDecay = s[idx (ParamId::filterDecay)];
    p.combTune = s[idx (ParamId::combTune)];
    p.combFeedback = s[idx (ParamId::combFeedback)];
    p.combMix = s[idx (ParamId::combMix)];

    p.drive = s[idx (ParamId::drive)];
    p.crush = s[idx (ParamId::crush)];
    p.decimate = s[idx (ParamId::decimate)];

    p.ampAttack = s[idx (ParamId::ampAttack)];
    p.ampHold = s[idx (ParamId::ampHold)];
    p.ampDecay = s[idx (ParamId::ampDecay)];
    p.level = s[idx (ParamId::level)];

    p.lfoTarget = static_cast<int> (s[idx (ParamId::lfoTarget)]);
    p.lfoRate = s[idx (ParamId::lfoRate)];
    p.lfoDepth = s[idx (ParamId::lfoDepth)];

    p.delayTime = s[idx (ParamId::delayTime)];
    p.delayFeedback = s[idx (ParamId::delayFeedback)];
    p.delayMix = s[idx (ParamId::delayMix)];
    p.delayMod = s[idx (ParamId::delayMod)];

    p.reverbSize = s[idx (ParamId::reverbSize)];
    p.reverbDamp = s[idx (ParamId::reverbDamp)];
    p.reverbPre = s[idx (ParamId::reverbPre)];
    p.reverbMix = s[idx (ParamId::reverbMix)];
    p.width = s[idx (ParamId::width)];

    p.transientType = static_cast<int> (s[idx (ParamId::transientType)]);
    p.transientLevel = s[idx (ParamId::transientLevel)];
    p.transientTune = s[idx (ParamId::transientTune)];
    p.transientDecay = s[idx (ParamId::transientDecay)];

    return p;
}

DrumVoice::DrumVoice()
{
    prepare (48000.0);
}

void DrumVoice::prepare (double newSampleRate)
{
    sampleRate = juce::jmax (8000.0, newSampleRate);

    const auto combSize = static_cast<size_t> (std::ceil (sampleRate / 20.0)) + 4;
    const auto delaySize = static_cast<size_t> (std::ceil (sampleRate * 2.0)) + 8;
    const auto preDelaySize = static_cast<size_t> (std::ceil (sampleRate * 0.2)) + 8;

    combBuffer.assign (combSize, 0.0f);
    delayL.assign (delaySize, 0.0f);
    delayR.assign (delaySize, 0.0f);
    preDelayL.assign (preDelaySize, 0.0f);
    preDelayR.assign (preDelaySize, 0.0f);

    noiseLowCoeff = static_cast<float> (1.0 - std::exp (-2.0 * 3.14159265358979323846 * 320.0 / sampleRate));
    reverb.setSampleRate (sampleRate);
    reset();
}

void DrumVoice::clearDspState() noexcept
{
    for (auto& v : combBuffer) v = 0.0f;
    for (auto& v : delayL) v = 0.0f;
    for (auto& v : delayR) v = 0.0f;
    for (auto& v : preDelayL) v = 0.0f;
    for (auto& v : preDelayR) v = 0.0f;

    combWrite = 0;
    delayWrite = 0;
    preDelayWrite = 0;

    phase = 0.0;
    partialPhase = 0.0;
    modPhase = 0.0;
    ringPhase = 0.0;
    fmFeedbackState = 0.0f;
    noiseLow = 0.0f;
    transientPosition = 0.0;

    ic1eq = 0.0f;
    ic2eq = 0.0f;
    svfA1 = 0.0f;
    svfA2 = 0.0f;
    svfA3 = 0.0f;
    svfK = 1.0f;
    filterCounter = 0;

    heldSample = 0.0f;
    decimateCounter = 0.0;
    delayFeedbackL = 0.0f;
    delayFeedbackR = 0.0f;

    t = 0.0;
    ampFinished = false;
    tailSilenceSamples = 0;
    fadeRemaining = 0.0f;
    fadeTotal = 1.0f;
    fadingOut = false;

    reverb.reset();
}

void DrumVoice::reset() noexcept
{
    active = false;
    clearDspState();
}

void DrumVoice::start (const VoiceParams& newParams, uint64_t newSerial) noexcept
{
    clearDspState();
    params = newParams;
    serial = newSerial;
    active = true;

    rngState = 0x9e3779b9u ^ static_cast<uint32_t> (newSerial * 2654435761u + 0x85ebca6bu);
    if (rngState == 0u)
        rngState = 1u;

    updateReverbParameters();
}

void DrumVoice::setParams (const VoiceParams& newParams) noexcept
{
    const auto transientChanged = newParams.transientType != params.transientType;
    params = newParams;
    if (transientChanged)
        transientPosition = 0.0;
    updateReverbParameters();
}

void DrumVoice::updateReverbParameters() noexcept
{
    juce::Reverb::Parameters rp;
    rp.roomSize = juce::jlimit (0.12f, 0.92f, 0.12f + juce::jlimit (0.0f, 1.0f, params.reverbSize * 0.01f) * 0.80f);
    rp.damping = juce::jlimit (0.0f, 1.0f, params.reverbDamp * 0.01f);
    rp.wetLevel = 1.0f;
    rp.dryLevel = 0.0f;
    rp.width = 1.0f;
    rp.freezeMode = 0.0f;
    reverb.setParameters (rp);
}

void DrumVoice::fadeOut (float fadeSeconds) noexcept
{
    if (! active)
        return;

    fadingOut = true;
    fadeTotal = juce::jmax (1.0f, static_cast<float> (sampleRate) * juce::jmax (0.0005f, fadeSeconds));
    fadeRemaining = fadeTotal;
}

float DrumVoice::renderSource (float lfo) noexcept
{
    const auto pitchTime = juce::jmax (0.0005f, params.pitchTime);
    const auto pitchEnvelope = std::exp (-static_cast<float> (t) * 4.0f / pitchTime);

    auto semitones = params.pitchEnv * pitchEnvelope;
    if (params.lfoTarget == 1)
        semitones += lfo * juce::jlimit (0.0f, 1.0f, params.lfoDepth * 0.01f) * 12.0f;

    auto frequency = params.pitch * std::pow (2.0f, semitones / 12.0f);
    frequency = juce::jlimit (0.05f, static_cast<float> (sampleRate) * 0.45f, frequency);

    const auto dt = frequency / static_cast<float> (sampleRate);
    phase += dt;
    phase -= std::floor (phase);

    // FM modulator, optionally with operator feedback.
    const auto modIncrement = static_cast<double> (frequency) * params.fmRatio / sampleRate;
    modPhase += modIncrement;
    modPhase -= std::floor (modPhase);

    const auto feedback = juce::jlimit (0.0f, 1.0f, params.fmFeedback * 0.01f);
    const auto modSignal = std::sin (kTwoPi * static_cast<float> (modPhase) + fmFeedbackState * feedback * 4.0f);
    fmFeedbackState = modSignal;

    const auto fmEnvelope = std::exp (-static_cast<float> (t) * 4.0f / juce::jmax (0.003f, params.fmDecay));
    const auto fmIndex = juce::jlimit (0.0f, 1.0f, params.fmAmount * 0.01f) * 10.0f * fmEnvelope * modSignal;

    const auto carrierPhase = wrap01 (phase + static_cast<double> (fmIndex) / 6.28318530717958647692);
    const auto width = juce::jlimit (0.05f, 0.95f, params.pulseWidth * 0.01f);

    float carrier = 0.0f;
    switch (params.wave)
    {
        case 0:
            carrier = std::sin (kTwoPi * carrierPhase);
            break;
        case 1:
            carrier = 4.0f * std::abs (carrierPhase - 0.5f) - 1.0f;
            break;
        case 2:
            carrier = 2.0f * carrierPhase - 1.0f - polyBlep (carrierPhase, static_cast<float> (dt));
            break;
        case 3:
            carrier = carrierPhase < 0.5f ? 1.0f : -1.0f;
            carrier += polyBlep (carrierPhase, static_cast<float> (dt));
            carrier -= polyBlep (wrap01 (static_cast<double> (carrierPhase) - 0.5), static_cast<float> (dt));
            break;
        case 4:
        default:
            carrier = carrierPhase < width ? 1.0f : -1.0f;
            carrier += polyBlep (carrierPhase, static_cast<float> (dt));
            carrier -= polyBlep (wrap01 (static_cast<double> (carrierPhase) - width), static_cast<float> (dt));
            break;
    }

    // Inharmonic sine partial.
    const auto partialFrequency = juce::jlimit (0.05, sampleRate * 0.45, static_cast<double> (frequency) * params.partialRatio);
    partialPhase += partialFrequency / sampleRate;
    partialPhase -= std::floor (partialPhase);
    const auto partial = std::sin (kTwoPi * static_cast<float> (partialPhase));
    const auto partialMix = juce::jlimit (0.0f, 1.0f, params.partialMix * 0.01f);
    carrier += partial * partialMix * 0.7f;

    // Ring modulation.
    const auto ringAmount = juce::jlimit (0.0f, 1.0f, params.ringAmount * 0.01f);
    if (ringAmount > 0.0001f)
    {
        const auto ringIncrement = static_cast<double> (frequency) * params.ringRatio / sampleRate;
        ringPhase += ringIncrement;
        ringPhase -= std::floor (ringPhase);
        const auto ringSignal = std::sin (kTwoPi * static_cast<float> (ringPhase));
        carrier = carrier * (1.0f - ringAmount) + carrier * ringSignal * ringAmount;
    }

    // Noise, from dark at 0% to white at 50% to hissy at 100%.
    float noise = 0.0f;
    const auto noiseAmount = juce::jlimit (0.0f, 1.0f, params.noiseAmount * 0.01f);
    if (noiseAmount > 0.0001f)
    {
        auto x = rngState;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        rngState = x;
        const auto white = static_cast<float> (static_cast<int32_t> (x)) * (1.0f / 2147483648.0f);

        noiseLow += noiseLowCoeff * (white - noiseLow);
        const auto tone = juce::jlimit (0.0f, 1.0f, params.noiseTone * 0.01f);
        if (tone <= 0.5f)
        {
            const auto k = tone * 2.0f;
            noise = noiseLow * (1.0f - k) + white * k;
        }
        else
        {
            const auto high = white - noiseLow;
            const auto k = (tone - 0.5f) * 2.0f;
            noise = white * (1.0f - k) + high * 1.5f * k;
        }
    }

    auto source = carrier * (1.0f - noiseAmount) + noise * noiseAmount;

    // Wavefold. A tiny amount is bypassed so FOLD at 0 is completely clean.
    auto foldAmount = params.fold * 0.01f;
    if (params.lfoTarget == 3)
        foldAmount += lfo * juce::jlimit (0.0f, 1.0f, params.lfoDepth * 0.01f) * 0.5f;
    foldAmount = juce::jlimit (0.0f, 1.0f, foldAmount);

    if (foldAmount > 0.0005f)
        source = foldIntoUnity (source * (1.0f + foldAmount * 15.0f));

    return source;
}

float DrumVoice::renderTransient() noexcept
{
    if (params.transientType <= 0)
        return 0.0f;

    const auto& bank = transientBank();
    const auto bankIndex = params.transientType - 1;
    if (bankIndex < 0 || bankIndex >= static_cast<int> (bank.size()))
        return 0.0f;

    const auto& sample = bank[static_cast<size_t> (bankIndex)];
    if (sample.samples.empty() || sample.sampleRate <= 0.0)
        return 0.0f;

    const auto step = (sample.sampleRate / sampleRate)
                      * std::pow (2.0, static_cast<double> (params.transientTune) / 12.0);

    float result = 0.0f;
    if (transientPosition >= 0.0 && transientPosition < static_cast<double> (sample.samples.size()))
    {
        const auto i0 = static_cast<size_t> (transientPosition);
        const auto i1 = juce::jmin (i0 + 1, sample.samples.size() - 1);
        const auto frac = static_cast<float> (transientPosition - static_cast<double> (i0));
        const auto sampleValue = sample.samples[i0] * (1.0f - frac) + sample.samples[i1] * frac;
        // The transient is a parallel layer over an already-normalised synth body, so
        // give it extra gain to stay present against bright/high-pitched patches.
        // At the default 50% level this is roughly a full-scale sample peak.
        const auto level = juce::jlimit (0.0f, 1.0f, params.transientLevel * 0.01f) * 2.0f;
        const auto decay = juce::jmax (0.003f, params.transientDecay);
        // Preserve the initial attack before the Decay control starts to fade the layer.
        // Most of the samples peak in the first 10-22 ms, so decaying from t=0 would make
        // short Decay settings swallow the transient itself.
        const auto decayElapsed = juce::jmax (0.0f, static_cast<float> (t) - 0.02f);
        const auto envelope = std::exp (-decayElapsed / decay);
        result = sampleValue * level * envelope;
    }

    transientPosition += step;
    return result;
}

float DrumVoice::applyFilter (float input, float lfo) noexcept
{
    if (--filterCounter <= 0)
    {
        const auto filterEnvelope = std::exp (-static_cast<float> (t) * 4.0f / juce::jmax (0.003f, params.filterDecay));
        auto octaves = params.filterEnv * 0.01f * 5.0f * filterEnvelope;

        if (params.lfoTarget == 2)
            octaves += lfo * juce::jlimit (0.0f, 1.0f, params.lfoDepth * 0.01f) * 4.0f;

        auto cutoff = params.cutoff * std::pow (2.0f, octaves);
        cutoff = juce::jlimit (20.0f, static_cast<float> (sampleRate) * 0.45f, cutoff);

        const auto g = std::tan (kPi * cutoff / static_cast<float> (sampleRate));
        const auto resonance = juce::jlimit (0.0f, 1.0f, params.resonance * 0.01f);
        const auto q = 0.5f + 17.5f * std::pow (resonance, 2.2f);
        svfK = 1.0f / q;
        svfA1 = 1.0f / (1.0f + g * (g + svfK));
        svfA2 = g * svfA1;
        svfA3 = g * svfA2;
        filterCounter = 8;
    }

    const auto v3 = input - ic2eq;
    const auto v1 = svfA1 * ic1eq + svfA2 * v3;
    const auto v2 = ic2eq + svfA2 * ic1eq + svfA3 * v3;
    ic1eq = 2.0f * v1 - ic1eq;
    ic2eq = 2.0f * v2 - ic2eq;

    if (! std::isfinite (ic1eq) || ! std::isfinite (ic2eq))
    {
        ic1eq = 0.0f;
        ic2eq = 0.0f;
        return 0.0f;
    }

    switch (params.filterMode)
    {
        case 1:  return v1 * svfK;                                  // normalized band pass
        case 2:  return input - svfK * v1 - v2;                     // high pass
        case 3:  return v2 + (input - svfK * v1 - v2);              // notch
        case 0:
        default: return v2;                                         // low pass
    }
}

float DrumVoice::applyComb (float input) noexcept
{
    const auto mix = juce::jlimit (0.0f, 1.0f, params.combMix * 0.01f);
    if (mix <= 0.0005f)
        return input;

    const auto tune = juce::jlimit (20.0f, 2000.0f, params.combTune);
    const auto delaySamples = juce::jlimit (1.0, static_cast<double> (combBuffer.size() - 2),
                                            sampleRate / static_cast<double> (tune));
    const auto read = readRing (combBuffer, combWrite, delaySamples);
    const auto feedback = juce::jlimit (0.0f, 0.97f, params.combFeedback * 0.01f);
    const auto normalizedInput = input * (1.0f - 0.5f * feedback);
    const auto written = normalizedInput + feedback * read;

    combBuffer[static_cast<size_t> (combWrite)] = written;
    combWrite = (combWrite + 1) % static_cast<int> (combBuffer.size());

    return input * (1.0f - mix) + written * mix;
}

float DrumVoice::applyShape (float input) noexcept
{
    auto x = input;

    const auto drive = juce::jlimit (0.0f, 1.0f, params.drive * 0.01f);
    if (drive > 0.002f)
    {
        const auto gain = 1.0f + drive * 24.0f;
        x = std::tanh (x * gain) / std::tanh (gain);
    }

    const auto crush = juce::jlimit (0.0f, 1.0f, params.crush * 0.01f);
    if (crush > 0.002f)
    {
        const auto bits = 16.0f - 14.0f * crush;
        const auto levels = std::pow (2.0f, bits) - 1.0f;
        const auto step = 2.0f / levels;
        x = juce::jlimit (-1.0f, 1.0f, std::round (x / step) * step);
    }

    const auto decimate = juce::jlimit (0.0f, 1.0f, params.decimate * 0.01f);
    if (decimate > 0.001f)
    {
        const auto holdSamples = 1.0 + static_cast<double> (decimate) * static_cast<double> (decimate) * 63.0;
        decimateCounter += 1.0;
        if (decimateCounter >= holdSamples)
        {
            decimateCounter -= holdSamples;
            heldSample = x;
        }
        x = heldSample;
    }
    else
    {
        heldSample = x;
        decimateCounter = 0.0;
    }

    return x;
}

void DrumVoice::applyDelayAndSpace (float input, float& left, float& right, float lfo) noexcept
{
    float dL = input;
    float dR = input;

    // Stereo, cross-fed, modulated delay.
    const auto delayMix = juce::jlimit (0.0f, 1.0f, params.delayMix * 0.01f);
    if (delayMix > 0.0005f)
    {
        const auto baseSeconds = juce::jlimit (0.001f, 1.0f, params.delayTime * 0.001f);
        const auto modAmount = juce::jlimit (0.0f, 1.0f, params.delayMod * 0.01f);
        const auto modA = std::sin (kTwoPi * 0.23f * static_cast<float> (t));
        const auto modB = std::sin (kTwoPi * 0.29f * static_cast<float> (t) + 1.7f);
        const auto timeL = baseSeconds * (1.0 + 0.22 * modAmount * modA) * sampleRate;
        const auto timeR = baseSeconds * 1.16 * (1.0 + 0.22 * modAmount * modB) * sampleRate;

        const auto wetL = readRing (delayL, delayWrite, timeL);
        const auto wetR = readRing (delayR, delayWrite, timeR);
        const auto feedback = juce::jlimit (0.0f, 0.95f, params.delayFeedback * 0.01f);

        const auto writeL = input + feedback * delayFeedbackR;
        const auto writeR = input + feedback * delayFeedbackL;
        delayL[static_cast<size_t> (delayWrite)] = writeL;
        delayR[static_cast<size_t> (delayWrite)] = writeR;
        delayWrite = (delayWrite + 1) % static_cast<int> (delayL.size());

        // A gentle low-pass in the cross-feedback path keeps high feedback from turning harsh.
        delayFeedbackL += 0.35f * (wetR - delayFeedbackL);
        delayFeedbackR += 0.35f * (wetL - delayFeedbackR);

        dL = input * (1.0f - delayMix) + wetL * delayMix;
        dR = input * (1.0f - delayMix) + wetR * delayMix;
    }
    else
    {
        delayFeedbackL = 0.0f;
        delayFeedbackR = 0.0f;
    }

    // Pre-delayed stereo reverb.
    const auto reverbMix = juce::jlimit (0.0f, 1.0f, params.reverbMix * 0.01f);
    if (reverbMix > 0.0005f)
    {
        const auto preDelaySamples = juce::jlimit (0.0f, 200.0f, params.reverbPre) * 0.001f * sampleRate;
        float preL = dL;
        float preR = dR;

        if (preDelaySamples >= 1.0)
        {
            preL = readRing (preDelayL, preDelayWrite, preDelaySamples);
            preR = readRing (preDelayR, preDelayWrite, preDelaySamples);
        }

        preDelayL[static_cast<size_t> (preDelayWrite)] = dL;
        preDelayR[static_cast<size_t> (preDelayWrite)] = dR;
        preDelayWrite = (preDelayWrite + 1) % static_cast<int> (preDelayL.size());

        float wetL = preL;
        float wetR = preR;
        reverb.processStereo (&wetL, &wetR, 1);

        dL = dL * (1.0f - reverbMix) + wetL * reverbMix;
        dR = dR * (1.0f - reverbMix) + wetR * reverbMix;
    }

    // Mid/side width.
    const auto width = juce::jlimit (0.0f, 2.0f, params.width * 0.01f);
    const auto mid = 0.5f * (dL + dR);
    const auto side = 0.5f * (dL - dR);
    dL = mid + side * width;
    dR = mid - side * width;

    // Optional autopan.
    if (params.lfoTarget == 5)
    {
        const auto pan = lfo * juce::jlimit (0.0f, 1.0f, params.lfoDepth * 0.01f);
        if (pan > 0.0f)
            dL *= (1.0f - pan);
        else
            dR *= (1.0f + pan);
    }

    const auto outputGain = std::pow (10.0f, params.level / 20.0f);
    left = dL * outputGain;
    right = dR * outputGain;
}

void DrumVoice::renderSample (float& outL, float& outR) noexcept
{
    outL = 0.0f;
    outR = 0.0f;

    if (! active)
        return;

    const auto lfo = params.lfoTarget != 0 ? std::sin (kTwoPi * params.lfoRate * static_cast<float> (t)) : 0.0f;

    // Amplitude envelope: A-H-D with a smooth step in, then a squared decay to zero.
    const auto attack = juce::jmax (0.0005f, params.ampAttack);
    const auto hold = juce::jmax (0.0f, params.ampHold);
    const auto decay = juce::jmax (0.005f, params.ampDecay);
    const auto total = static_cast<double> (attack) + static_cast<double> (hold) + static_cast<double> (decay);

    float amp = 0.0f;
    if (t >= total)
    {
        amp = 0.0f;
        ampFinished = true;
    }
    else if (t < attack)
    {
        amp = static_cast<float> (t / attack);
    }
    else if (t < static_cast<double> (attack + hold))
    {
        amp = 1.0f;
    }
    else
    {
        const auto progress = static_cast<float> ((t - attack - hold) / decay);
        const auto inv = juce::jmax (0.0f, 1.0f - progress);
        amp = inv * inv;
    }

    if (params.lfoTarget == 4)
        amp *= 1.0f - 0.5f * juce::jlimit (0.0f, 1.0f, params.lfoDepth * 0.01f) * (1.0f - lfo);

    // The sampled transient is a parallel attack layer after the synth's filter,
    // amp and shape stages, so it stays audible even when the procedural voice is
    // heavily filtered, folded, crushed or slowed down. It joins before delay/reverb.
    auto shaped = 0.0f;
    if (! ampFinished)
    {
        auto source = renderSource (lfo);
        auto filtered = applyFilter (source, lfo);
        auto combined = applyComb (filtered);
        shaped = applyShape (combined * amp);
    }

    shaped += renderTransient();

    float l = 0.0f;
    float r = 0.0f;
    applyDelayAndSpace (shaped, l, r, lfo);

    l = softClip (l);
    r = softClip (r);

    if (fadingOut)
    {
        fadeRemaining -= 1.0f;
        if (fadeRemaining <= 0.0f)
        {
            active = false;
            l = 0.0f;
            r = 0.0f;
        }
        else
        {
            const auto gain = fadeRemaining / fadeTotal;
            l *= gain;
            r *= gain;
        }
    }

    outL = l;
    outR = r;

    if (ampFinished)
    {
        if (juce::jmax (std::abs (l), std::abs (r)) < kSilenceThreshold)
            ++tailSilenceSamples;
        else
            tailSilenceSamples = 0;
    }
    else
    {
        tailSilenceSamples = 0;
    }

    if (t > 25.0 || tailSilenceSamples > static_cast<int> (sampleRate * 0.25))
        active = false;

    t += 1.0 / sampleRate;
}
} // namespace drumz
