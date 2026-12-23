#include "WavWriter.h"

#include <cmath>
#include <cstdint>
#include <cstring>

namespace drumz
{
namespace
{
void putU16 (juce::OutputStream& out, uint32_t value)
{
    out.writeByte (static_cast<char> (value & 0xff));
    out.writeByte (static_cast<char> ((value >> 8) & 0xff));
}

void putU32 (juce::OutputStream& out, uint32_t value)
{
    out.writeByte (static_cast<char> (value & 0xff));
    out.writeByte (static_cast<char> ((value >> 8) & 0xff));
    out.writeByte (static_cast<char> ((value >> 16) & 0xff));
    out.writeByte (static_cast<char> ((value >> 24) & 0xff));
}

void putTag (juce::OutputStream& out, const char* tag)
{
    out.write (tag, 4);
}

void putFloat (juce::OutputStream& out, float value)
{
    uint32_t bits = 0;
    static_assert (sizeof (float) == sizeof (uint32_t), "unexpected float size");
    std::memcpy (&bits, &value, sizeof (bits));
    putU32 (out, bits);
}
} // namespace

bool writeWavFile (const juce::File& file, const juce::AudioBuffer<float>& buffer, double sampleRate, int bitDepth,
                   bool floatingPoint, juce::String* errorMessage)
{
    const int numChannels = buffer.getNumChannels();
    const int numFrames = buffer.getNumSamples();

    if (numChannels < 1 || numChannels > 2)
    {
        if (errorMessage != nullptr)
            *errorMessage = "WAV export supports mono or stereo only.";
        return false;
    }

    if (bitDepth != 16 && bitDepth != 24 && bitDepth != 32)
    {
        if (errorMessage != nullptr)
            *errorMessage = "Unsupported WAV bit depth.";
        return false;
    }

    if (floatingPoint && bitDepth != 32)
    {
        if (errorMessage != nullptr)
            *errorMessage = "Floating point WAV export requires 32 bits.";
        return false;
    }

    const int bytesPerSample = bitDepth / 8;
    const uint32_t dataSize = static_cast<uint32_t> (numFrames) * static_cast<uint32_t> (numChannels)
                              * static_cast<uint32_t> (bytesPerSample);
    const bool needsPad = (dataSize & 1u) != 0u;
    const uint32_t factSize = floatingPoint ? 12u : 0u;
    const uint32_t riffSize = 4u + 24u + factSize + 8u + dataSize + (needsPad ? 1u : 0u);

    file.getParentDirectory().createDirectory();

    // FileOutputStream opens existing files at their end and appends, so write to a
    // temporary sibling and atomically replace the target when everything succeeded.
    juce::TemporaryFile temporaryFile (file);
    std::unique_ptr<juce::FileOutputStream> out (temporaryFile.getFile().createOutputStream());
    if (out == nullptr)
    {
        if (errorMessage != nullptr)
            *errorMessage = "Could not create " + file.getFullPathName();
        return false;
    }

    putTag (*out, "RIFF");
    putU32 (*out, riffSize);
    putTag (*out, "WAVE");

    putTag (*out, "fmt ");
    putU32 (*out, 16);
    putU16 (*out, floatingPoint ? 3 : 1);
    putU16 (*out, static_cast<uint32_t> (numChannels));
    putU32 (*out, static_cast<uint32_t> (std::llround (sampleRate)));
    putU32 (*out, static_cast<uint32_t> (std::llround (sampleRate)) * numChannels * bytesPerSample);
    putU16 (*out, static_cast<uint32_t> (numChannels * bytesPerSample));
    putU16 (*out, static_cast<uint32_t> (bitDepth));

    if (floatingPoint)
    {
        putTag (*out, "fact");
        putU32 (*out, 4);
        putU32 (*out, static_cast<uint32_t> (numFrames));
    }

    putTag (*out, "data");
    putU32 (*out, dataSize);

    for (int frame = 0; frame < numFrames; ++frame)
    {
        for (int channel = 0; channel < numChannels; ++channel)
        {
            const auto x = buffer.getSample (channel, frame);

            if (floatingPoint)
            {
                putFloat (*out, x);
            }
            else
            {
                const auto clamped = juce::jlimit (-1.0, 1.0, static_cast<double> (x));

                if (bitDepth == 16)
                {
                    const auto q = static_cast<int16_t> (std::lround (clamped * 32767.0));
                    putU16 (*out, static_cast<uint16_t> (q));
                }
                else if (bitDepth == 24)
                {
                    const auto q = static_cast<int32_t> (std::lround (clamped * 8388607.0));
                    out->writeByte (static_cast<char> (q & 0xff));
                    out->writeByte (static_cast<char> ((q >> 8) & 0xff));
                    out->writeByte (static_cast<char> ((q >> 16) & 0xff));
                }
                else
                {
                    const auto q = static_cast<int32_t> (std::llround (clamped * 2147483647.0));
                    putU32 (*out, static_cast<uint32_t> (q));
                }
            }
        }
    }

    if (needsPad)
        out->writeByte (0);

    out->flush();
    const bool ok = out->getStatus().wasOk();
    out.reset();

    if (! ok || ! temporaryFile.overwriteTargetFileWithTemporary())
    {
        if (errorMessage != nullptr)
            *errorMessage = "Failed while writing " + file.getFullPathName();
        return false;
    }

    return true;
}
} // namespace drumz
