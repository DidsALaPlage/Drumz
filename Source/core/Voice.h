#pragma once

#include "Params.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <cmath>
#include <cstdint>
#include <vector>

namespace drumz
{
/** Plain, block-rate snapshot of every voice parameter. */
struct VoiceParams
{
    int wave = 0;

    float pitch = 160.0f;
    float pitchEnv = 0.0f;
    float pitchTime = 0.05f;
    float pulseWidth = 25.0f;
    float partialRatio = 2.0f;
    float partialMix = 0.0f;
    float fmRatio = 2.0f;
    float fmAmount = 0.0f;
    float fmFeedback = 0.0f;
    float fmDecay = 0.12f;
    float ringAmount = 0.0f;
    float ringRatio = 1.4142f;
    float noiseAmount = 0.0f;
    float noiseTone = 50.0f;
    float fold = 0.0f;

    int filterMode = 0;
    float cutoff = 6000.0f;
    float resonance = 20.0f;
    float filterEnv = 0.0f;
    float filterDecay = 0.15f;
    float combTune = 180.0f;
    float combFeedback = 40.0f;
    float combMix = 0.0f;

    float drive = 0.0f;
    float crush = 0.0f;
    float decimate = 0.0f;

    float ampAttack = 0.002f;
    float ampHold = 0.0f;
    float ampDecay = 0.35f;
    float level = -3.0f;

    int lfoTarget = 0;
    float lfoRate = 4.0f;
    float lfoDepth = 0.0f;

    float delayTime = 180.0f;
    float delayFeedback = 25.0f;
    float delayMix = 0.0f;
    float delayMod = 0.0f;

    float reverbSize = 40.0f;
    float reverbDamp = 50.0f;
    float reverbPre = 0.0f;
    float reverbMix = 0.0f;
    float width = 100.0f;

    int transientType = 0;
    float transientLevel = 50.0f;
    float transientTune = 0.0f;
    float transientDecay = 0.08f;
};

VoiceParams makeVoiceParams (const ParamSnapshot& snapshot) noexcept;

/**
    One complete percussive voice: source, waveshaper, filter, comb, envelope,
    drive, crusher, decimator, stereo modulated delay, pre-delayed reverb and width.
    It renders one sample at a time and has no audio-thread allocations.
*/
class DrumVoice
{
public:
    DrumVoice();

    void prepare (double newSampleRate);
    void reset() noexcept;

    void start (const VoiceParams& newParams, uint64_t newSerial) noexcept;
    void setParams (const VoiceParams& newParams) noexcept;
    void renderSample (float& outL, float& outR) noexcept;

    void fadeOut (float fadeSeconds = 0.006f) noexcept;

    bool isActive() const noexcept { return active; }
    uint64_t getSerial() const noexcept { return serial; }

private:
    void clearDspState() noexcept;
    void updateReverbParameters() noexcept;

    float renderSource (float lfo) noexcept;
    float renderTransient() noexcept;
    float applyFilter (float input, float lfo) noexcept;
    float applyComb (float input) noexcept;
    float applyShape (float input) noexcept;
    void applyDelayAndSpace (float input, float& left, float& right, float lfo) noexcept;

    double sampleRate = 48000.0;
    VoiceParams params;

    bool active = false;
    bool fadingOut = false;
    bool ampFinished = false;
    uint64_t serial = 0;

    double t = 0.0;                  // seconds since trigger
    float fadeRemaining = 0.0f;
    float fadeTotal = 1.0f;
    int tailSilenceSamples = 0;

    // Source state
    double phase = 0.0;
    double partialPhase = 0.0;
    double modPhase = 0.0;
    double ringPhase = 0.0;
    float fmFeedbackState = 0.0f;
    float noiseLow = 0.0f;
    float noiseLowCoeff = 0.04f;
    uint32_t rngState = 0x9e3779b9u;
    double transientPosition = 0.0;

    // Filter state
    float ic1eq = 0.0f;
    float ic2eq = 0.0f;
    float svfA1 = 0.0f;
    float svfA2 = 0.0f;
    float svfA3 = 0.0f;
    float svfK = 1.0f;
    int filterCounter = 0;

    // Comb
    std::vector<float> combBuffer;
    int combWrite = 0;

    // Shaper state
    float heldSample = 0.0f;
    double decimateCounter = 0.0;

    // Delay
    std::vector<float> delayL;
    std::vector<float> delayR;
    int delayWrite = 0;
    float delayFeedbackL = 0.0f;
    float delayFeedbackR = 0.0f;

    // Reverb and pre-delay
    juce::Reverb reverb;
    std::vector<float> preDelayL;
    std::vector<float> preDelayR;
    int preDelayWrite = 0;
};

} // namespace drumz
