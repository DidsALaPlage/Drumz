#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

namespace drumz
{
/** Writes a mono or stereo WAV file. Supports 16/24/32-bit integer PCM and 32-bit float. */
bool writeWavFile (const juce::File& file,
                   const juce::AudioBuffer<float>& buffer,
                   double sampleRate,
                   int bitDepth,
                   bool floatingPoint,
                   juce::String* errorMessage = nullptr);
} // namespace drumz
