#pragma once

#include "Params.h"
#include "Voice.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <array>
#include <atomic>
#include <cstdint>

namespace drumz
{
/**
    Real-time polyphonic performance engine.

    The audio thread owns all sequencer and voice state. The message thread only
    writes to atomics and pushes trigger counters, so there are no locks or
    allocations on the audio thread.
*/
class DrumEngine
{
public:
    static constexpr int kNumVoices = 4;

    DrumEngine();

    void prepare (double newSampleRate);
    void reset();

    /** Renders stereo output for a block. `target` is a snapshot of ParameterStore. */
    void renderBlock (juce::AudioBuffer<float>& buffer, int startSample, int numSamples,
                      const ParamSnapshot& target);

    // --- message-thread controls -------------------------------------------------
    void triggerPolyphonic() noexcept;   // pattern hits and manual T hits
    void triggerPreview() noexcept;      // exclusive auto-preview: fades current voices, starts fresh
    void requestAllNotesOff() noexcept;

    void setTransportPlaying (bool shouldPlay) noexcept;
    bool isTransportPlayRequested() const noexcept;
    void setTempo (float newBpm) noexcept;
    float getTempo() const noexcept;
    void setPatternMask (uint16_t mask) noexcept;
    uint16_t getPatternMask() const noexcept;
    int getCurrentStep() const noexcept;

    /** Linear monitoring trim used to loudness-match live auditioning. Never affects export. */
    void setAuditionGain (float linearGain) noexcept;

    double getSampleRate() const noexcept { return sampleRate; }

private:
    void handleCommands (const VoiceParams& triggerParams);
    void startVoice (const VoiceParams& p, bool exclusive);
    int pickVoiceToSteal() noexcept;
    void smoothControls (const ParamSnapshot& target, int numSamples);

    double sampleRate = 48000.0;
    std::array<DrumVoice, kNumVoices> voices;

    ParamSnapshot controlSnapshot {};
    bool controlsNeedSnap = true;

    // Sequencer (audio-thread owned)
    bool seqRunning = false;
    int seqStep = 0;
    double samplesToNextStep = 0.0;
    uint64_t serialCounter = 0;

    // Message-thread -> audio-thread commands
    std::atomic<uint32_t> polyTriggerRequests { 0 };
    std::atomic<uint32_t> previewTriggerRequests { 0 };
    std::atomic<uint32_t> allNotesOffRequests { 0 };

    uint32_t seenPolyRequests = 0;
    uint32_t seenPreviewRequests = 0;
    uint32_t seenAllNotesOffRequests = 0;

    std::atomic<bool> transportPlayingRequested { false };
    std::atomic<float> tempoBpm { 110.0f };
    std::atomic<uint16_t> patternMask { 0 };
    std::atomic<int> currentStep { -1 };

    std::atomic<float> auditionGainTarget { 1.0f };
    float auditionGainCurrent = 1.0f;

    JUCE_DECLARE_NON_COPYABLE (DrumEngine)
};

/** Renders exactly one voice with current parameters; used for export and previews. */
juce::AudioBuffer<float> renderOneShot (const ParamSnapshot& parameters, double sampleRate,
                                        double maxSeconds);
} // namespace drumz
