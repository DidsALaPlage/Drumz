#include "Engine.h"

#include "Transients.h"

#include <algorithm>
#include <cmath>

namespace drumz
{
namespace
{
/** Transparent below -0.9 dBFS, then a smooth limiter up to full scale. */
inline float softLimit (float x) noexcept
{
    constexpr float threshold = 0.9f;
    const auto magnitude = std::abs (x);
    if (magnitude <= threshold)
        return x;

    const auto excess = (magnitude - threshold) / (1.0f - threshold);
    const auto limited = threshold + (1.0f - threshold) * std::tanh (excess);
    return std::copysign (limited, x);
}
} // namespace

DrumEngine::DrumEngine()
{
    preloadTransientBank();
    prepare (48000.0);
}

void DrumEngine::prepare (double newSampleRate)
{
    sampleRate = juce::jlimit (8000.0, 192000.0, newSampleRate);

    for (auto& voice : voices)
        voice.prepare (sampleRate);

    seqRunning = false;
    seqStep = 0;
    samplesToNextStep = 0.0;
    currentStep.store (-1, std::memory_order_release);
    controlsNeedSnap = true;
    auditionGainCurrent = auditionGainTarget.load (std::memory_order_acquire);

    seenPolyRequests = polyTriggerRequests.load (std::memory_order_acquire);
    seenPreviewRequests = previewTriggerRequests.load (std::memory_order_acquire);
    seenAllNotesOffRequests = allNotesOffRequests.load (std::memory_order_acquire);
}

void DrumEngine::reset()
{
    for (auto& voice : voices)
        voice.reset();

    seqRunning = false;
    seqStep = 0;
    samplesToNextStep = 0.0;
    currentStep.store (-1, std::memory_order_release);
    controlsNeedSnap = true;
    auditionGainCurrent = auditionGainTarget.load (std::memory_order_acquire);

    seenPolyRequests = polyTriggerRequests.load (std::memory_order_acquire);
    seenPreviewRequests = previewTriggerRequests.load (std::memory_order_acquire);
    seenAllNotesOffRequests = allNotesOffRequests.load (std::memory_order_acquire);
}

void DrumEngine::triggerPolyphonic() noexcept
{
    polyTriggerRequests.fetch_add (1, std::memory_order_release);
}

void DrumEngine::triggerPreview() noexcept
{
    previewTriggerRequests.fetch_add (1, std::memory_order_release);
}

void DrumEngine::requestAllNotesOff() noexcept
{
    allNotesOffRequests.fetch_add (1, std::memory_order_release);
}

void DrumEngine::setTransportPlaying (bool shouldPlay) noexcept
{
    transportPlayingRequested.store (shouldPlay, std::memory_order_release);
}

bool DrumEngine::isTransportPlayRequested() const noexcept
{
    return transportPlayingRequested.load (std::memory_order_acquire);
}

void DrumEngine::setTempo (float newBpm) noexcept
{
    tempoBpm.store (juce::jlimit (40.0f, 220.0f, newBpm), std::memory_order_release);
}

float DrumEngine::getTempo() const noexcept
{
    return tempoBpm.load (std::memory_order_acquire);
}

void DrumEngine::setPatternMask (uint16_t mask) noexcept
{
    patternMask.store (mask, std::memory_order_release);
}

uint16_t DrumEngine::getPatternMask() const noexcept
{
    return patternMask.load (std::memory_order_acquire);
}

int DrumEngine::getCurrentStep() const noexcept
{
    return currentStep.load (std::memory_order_acquire);
}

void DrumEngine::setAuditionGain (float linearGain) noexcept
{
    if (! std::isfinite (linearGain))
        linearGain = 1.0f;

    auditionGainTarget.store (juce::jlimit (0.02f, 8.0f, linearGain), std::memory_order_release);
}

void DrumEngine::smoothControls (const ParamSnapshot& target, int numSamples)
{
    if (controlsNeedSnap)
    {
        controlSnapshot = target;
        controlsNeedSnap = false;
        return;
    }

    const auto coeff = 1.0 - std::exp (-static_cast<double> (numSamples) / (0.018 * sampleRate));

    for (const auto& spec : paramSpecs())
    {
        const auto i = static_cast<size_t> (spec.id);
        if (spec.control == ParamControl::Choice)
        {
            controlSnapshot[i] = target[i];
            continue;
        }

        const auto a = toNormalized (spec, controlSnapshot[i]);
        const auto b = toNormalized (spec, target[i]);
        controlSnapshot[i] = fromNormalized (spec, static_cast<float> (a + (b - a) * coeff));
    }
}

int DrumEngine::pickVoiceToSteal() noexcept
{
    for (int i = 0; i < kNumVoices; ++i)
        if (! voices[static_cast<size_t> (i)].isActive())
            return i;

    int oldest = 0;
    for (int i = 1; i < kNumVoices; ++i)
        if (voices[static_cast<size_t> (i)].getSerial() < voices[static_cast<size_t> (oldest)].getSerial())
            oldest = i;

    return oldest;
}

void DrumEngine::startVoice (const VoiceParams& p, bool exclusive)
{
    if (exclusive)
    {
        for (auto& voice : voices)
            voice.fadeOut (0.005f);
    }

    const auto index = pickVoiceToSteal();
    auto& voice = voices[static_cast<size_t> (index)];
    voice.start (p, ++serialCounter);
    voice.setParams (p);
}

void DrumEngine::handleCommands (const VoiceParams& triggerParams)
{
    const auto polyNow = polyTriggerRequests.load (std::memory_order_acquire);
    auto pendingPoly = static_cast<uint32_t> (polyNow - seenPolyRequests);
    seenPolyRequests = polyNow;

    if (pendingPoly > 0)
        auditionGainCurrent = auditionGainTarget.load (std::memory_order_acquire);

    // New one-shots start with the exact target values. Smoothing remains for voices
    // that are already ringing, so a freshly randomized transient level/decay is not
    // missed while the smoothed control snapshot catches up.
    for (uint32_t i = 0; i < juce::jmin (pendingPoly, 8u); ++i)
        startVoice (triggerParams, false);

    const auto allOffNow = allNotesOffRequests.load (std::memory_order_acquire);
    if (allOffNow != seenAllNotesOffRequests)
    {
        seenAllNotesOffRequests = allOffNow;
        for (auto& voice : voices)
            voice.fadeOut (0.01f);
    }

    const auto previewNow = previewTriggerRequests.load (std::memory_order_acquire);
    if (previewNow != seenPreviewRequests)
    {
        seenPreviewRequests = previewNow;
        auditionGainCurrent = auditionGainTarget.load (std::memory_order_acquire);
        startVoice (triggerParams, true);
    }
}

void DrumEngine::renderBlock (juce::AudioBuffer<float>& buffer, int startSample, int numSamples,
                              const ParamSnapshot& target)
{
    const auto numChannels = buffer.getNumChannels();
    if (numChannels <= 0 || numSamples <= 0)
        return;

    juce::ScopedNoDenormals noDenormals;

    buffer.clear (startSample, numSamples);

    // Block-rate smoothing keeps knob moves musical without per-sample coefficient updates.
    smoothControls (target, numSamples);
    const auto voiceParams = makeVoiceParams (controlSnapshot);
    const auto triggerParams = makeVoiceParams (target);

    for (auto& voice : voices)
        voice.setParams (voiceParams);

    const auto gainTarget = auditionGainTarget.load (std::memory_order_acquire);
    const auto gainCoeff = 1.0 - std::exp (-static_cast<double> (numSamples) / (0.012 * sampleRate));
    auditionGainCurrent += static_cast<float> ((gainTarget - auditionGainCurrent) * gainCoeff);

    // Transport state is owned by the audio thread.
    const auto wantPlay = transportPlayingRequested.load (std::memory_order_acquire);
    if (wantPlay != seqRunning)
    {
        if (wantPlay)
        {
            seqRunning = true;
            seqStep = 0;
            samplesToNextStep = 0.0;
            auditionGainCurrent = gainTarget;
        }
        else
        {
            seqRunning = false;
            currentStep.store (-1, std::memory_order_release);
            for (auto& voice : voices)
                voice.fadeOut (0.01f);
        }
    }

    handleCommands (triggerParams);

    const auto mask = patternMask.load (std::memory_order_acquire);
    int pos = 0;

    while (pos < numSamples)
    {
        if (seqRunning && samplesToNextStep <= 0.0)
        {
            if (((mask >> seqStep) & 0x1u) != 0u)
                startVoice (voiceParams, false);

            currentStep.store (seqStep, std::memory_order_release);
            seqStep = (seqStep + 1) % 16;

            const auto bpm = juce::jlimit (40.0f, 220.0f, tempoBpm.load (std::memory_order_acquire));
            const auto stepSamples = (60.0 / static_cast<double> (bpm) / 4.0) * sampleRate;
            samplesToNextStep += stepSamples;
        }

        auto segmentLength = numSamples - pos;
        if (seqRunning)
        {
            const auto untilBoundary = static_cast<int> (std::floor (samplesToNextStep));
            segmentLength = juce::jmin (segmentLength, juce::jmax (1, untilBoundary));
        }

        for (int i = 0; i < segmentLength; ++i)
        {
            float l = 0.0f;
            float r = 0.0f;

            for (auto& voice : voices)
            {
                if (! voice.isActive())
                    continue;

                float vl = 0.0f;
                float vr = 0.0f;
                voice.renderSample (vl, vr);
                l += vl;
                r += vr;
            }

            // Audition trim is matched to patch loudness. The limiter is transparent below
            // about -0.9 dBFS, so a single trimmed voice is not coloured; it only catches
            // overlapping voices and unusual extremes.
            l = softLimit (l * auditionGainCurrent);
            r = softLimit (r * auditionGainCurrent);

            const auto sampleIndex = startSample + pos + i;
            if (numChannels >= 2)
            {
                buffer.addSample (0, sampleIndex, l);
                buffer.addSample (1, sampleIndex, r);
            }
            else
            {
                buffer.addSample (0, sampleIndex, 0.5f * (l + r));
            }
        }

        pos += segmentLength;
        if (seqRunning)
            samplesToNextStep -= static_cast<double> (segmentLength);
    }
}

juce::AudioBuffer<float> renderOneShot (const ParamSnapshot& parameters, double sampleRate, double maxSeconds)
{
    preloadTransientBank();

    const auto sr = juce::jlimit (8000.0, 192000.0, sampleRate);
    const auto seconds = juce::jlimit (0.05, 30.0, maxSeconds);
    const auto numSamples = static_cast<int> (std::ceil (seconds * sr));

    juce::AudioBuffer<float> output (2, juce::jmax (1, numSamples));
    output.clear();

    DrumVoice voice;
    voice.prepare (sr);
    voice.start (makeVoiceParams (parameters), 1);
    voice.setParams (makeVoiceParams (parameters));

    for (int i = 0; i < output.getNumSamples(); ++i)
    {
        float l = 0.0f;
        float r = 0.0f;
        voice.renderSample (l, r);
        output.setSample (0, i, l);
        output.setSample (1, i, r);
    }

    return output;
}
} // namespace drumz
