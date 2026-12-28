#include "Transients.h"

#include "BinaryData.h"

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_core/juce_core.h>

#include <algorithm>
#include <memory>

namespace drumz
{
namespace
{
struct EmbeddedTransient
{
    const char* data;
    int size;
};

const EmbeddedTransient embeddedTransients[] = {
    { BinaryData::transient_clap_wav, BinaryData::transient_clap_wavSize },
    { BinaryData::transient_clave_wav, BinaryData::transient_clave_wavSize },
    { BinaryData::transient_wood_wav, BinaryData::transient_wood_wavSize },
    { BinaryData::transient_slap_wav, BinaryData::transient_slap_wavSize },
    { BinaryData::transient_anvil_wav, BinaryData::transient_anvil_wavSize },
    { BinaryData::transient_brake_wav, BinaryData::transient_brake_wavSize },
    { BinaryData::transient_shaker_wav, BinaryData::transient_shaker_wavSize },
    { BinaryData::transient_tamb_wav, BinaryData::transient_tamb_wavSize },
    { BinaryData::transient_bongo_wav, BinaryData::transient_bongo_wavSize },
    { BinaryData::transient_darbuka_wav, BinaryData::transient_darbuka_wavSize },
    { BinaryData::transient_guiro_wav, BinaryData::transient_guiro_wavSize },
};

std::vector<TransientSample> decodeBank()
{
    std::vector<TransientSample> bank;
    bank.reserve (static_cast<size_t> (juce::numElementsInArray (embeddedTransients)));

    juce::WavAudioFormat wavFormat;

    for (const auto& embedded : embeddedTransients)
    {
        TransientSample sample;
        auto* stream = new juce::MemoryInputStream (embedded.data, static_cast<size_t> (embedded.size), false);
        std::unique_ptr<juce::AudioFormatReader> reader (wavFormat.createReaderFor (stream, true));

        if (reader != nullptr && reader->lengthInSamples > 0)
        {
            sample.sampleRate = reader->sampleRate;
            sample.samples.resize (static_cast<size_t> (reader->lengthInSamples));

            juce::AudioBuffer<float> buffer (1, static_cast<int> (reader->lengthInSamples));
            buffer.clear();

            if (reader->read (&buffer, 0, buffer.getNumSamples(), 0, true, false))
            {
                const auto* source = buffer.getReadPointer (0);
                std::copy (source, source + buffer.getNumSamples(), sample.samples.begin());
            }
            else
            {
                sample.samples.clear();
            }
        }

        bank.push_back (std::move (sample));
    }

    return bank;
}
} // namespace

const std::vector<TransientSample>& transientBank()
{
    static const std::vector<TransientSample> bank = decodeBank();
    return bank;
}

void preloadTransientBank()
{
    (void) transientBank();
}

int transientBankSize() noexcept
{
    return static_cast<int> (transientBank().size());
}
} // namespace drumz
