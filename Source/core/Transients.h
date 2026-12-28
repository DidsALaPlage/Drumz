#pragma once

#include <vector>

namespace drumz
{
/** One short attack sample, stored as mono float PCM at its source rate. */
struct TransientSample
{
    double sampleRate = 44100.0;
    std::vector<float> samples;
};

/** The embedded CC0 transient bank. Built once and immutable afterwards. */
const std::vector<TransientSample>& transientBank();

/** Forces the bank to be decoded. Call before starting the audio device. */
void preloadTransientBank();

int transientBankSize() noexcept;
} // namespace drumz
