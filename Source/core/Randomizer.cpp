#include "Randomizer.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace drumz
{
namespace
{
inline size_t idx (ParamId id) noexcept
{
    return static_cast<size_t> (id);
}

float between (juce::Random& rng, float low, float high)
{
    return low + (high - low) * rng.nextFloat();
}

float logBetween (juce::Random& rng, float low, float high)
{
    return std::exp (between (rng, std::log (low), std::log (high)));
}

bool chance (juce::Random& rng, float probability)
{
    return rng.nextFloat() < probability;
}

void setActual (ParamSnapshot& s, ParamId id, float value)
{
    s[idx (id)] = clampParam (specFor (id), value);
}

void setChoice (ParamSnapshot& s, ParamId id, int value)
{
    s[idx (id)] = static_cast<float> (juce::jlimit (0, static_cast<int> (specFor (id).choices.size()) - 1, value));
}

int differentChoice (juce::Random& rng, int current, int count)
{
    if (count <= 1)
        return 0;

    auto replacement = rng.nextInt (count - 1);
    if (replacement >= current)
        ++replacement;
    return replacement;
}

void randomiseSourceInPlace (ParamSnapshot& s, juce::Random& rng)
{
    setChoice (s, ParamId::wave, rng.nextInt (5));

    auto pitch = logBetween (rng, 35.0f, 1500.0f);
    if (chance (rng, 0.16f))
        pitch = logBetween (rng, 800.0f, 3200.0f);
    setActual (s, ParamId::pitch, pitch);

    if (chance (rng, 0.65f))
    {
        setActual (s, ParamId::pitchEnv, between (rng, -24.0f, 36.0f));
        setActual (s, ParamId::pitchTime, logBetween (rng, 0.004f, 0.45f));
    }
    else
    {
        setActual (s, ParamId::pitchEnv, 0.0f);
        setActual (s, ParamId::pitchTime, logBetween (rng, 0.01f, 0.25f));
    }

    setActual (s, ParamId::pulseWidth, between (rng, 10.0f, 90.0f));
    setActual (s, ParamId::partialRatio, logBetween (rng, 0.5f, 6.0f));
    setActual (s, ParamId::partialMix, chance (rng, 0.45f) ? 0.0f : between (rng, 10.0f, 80.0f));
    setActual (s, ParamId::fmRatio, logBetween (rng, 0.5f, 12.0f));
    setActual (s, ParamId::fmAmount, chance (rng, 0.50f) ? 0.0f : between (rng, 10.0f, 85.0f));
    setActual (s, ParamId::fmFeedback, chance (rng, 0.55f) ? 0.0f : between (rng, 10.0f, 80.0f));
    setActual (s, ParamId::fmDecay, logBetween (rng, 0.01f, 1.0f));
    setActual (s, ParamId::ringAmount, chance (rng, 0.55f) ? 0.0f : between (rng, 10.0f, 85.0f));
    setActual (s, ParamId::ringRatio, logBetween (rng, 0.4f, 8.0f));
    setActual (s, ParamId::noiseAmount, chance (rng, 0.40f) ? 0.0f : between (rng, 10.0f, 85.0f));
    setActual (s, ParamId::noiseTone, between (rng, 10.0f, 90.0f));
    setActual (s, ParamId::fold, chance (rng, 0.55f) ? 0.0f : between (rng, 15.0f, 90.0f));
}

void randomiseFilterInPlace (ParamSnapshot& s, juce::Random& rng)
{
    const auto modeRoll = rng.nextInt (100);
    const auto mode = modeRoll < 40 ? 0 : (modeRoll < 70 ? 1 : (modeRoll < 90 ? 2 : 3));
    setChoice (s, ParamId::filterMode, mode);

    float cutoffFactor = 1.0f;
    if (mode == 0)
        cutoffFactor = std::pow (2.0f, between (rng, -1.5f, 3.8f));
    else if (mode == 1)
        cutoffFactor = std::pow (2.0f, between (rng, 0.2f, 3.8f));
    else if (mode == 2)
        cutoffFactor = std::pow (2.0f, between (rng, -2.5f, 0.8f));
    else
        cutoffFactor = std::pow (2.0f, between (rng, -0.5f, 2.8f));

    const auto pitch = s[idx (ParamId::pitch)];
    setActual (s, ParamId::cutoff, juce::jlimit (60.0f, 14000.0f, pitch * cutoffFactor));
    setActual (s, ParamId::resonance, chance (rng, 0.70f) ? between (rng, 10.0f, 78.0f)
                                                          : between (rng, 45.0f, 92.0f));
    setActual (s, ParamId::filterEnv, chance (rng, 0.40f) ? 0.0f : between (rng, -85.0f, 85.0f));
    setActual (s, ParamId::filterDecay, logBetween (rng, 0.015f, 1.2f));
    setActual (s, ParamId::combTune, logBetween (rng, 60.0f, 1500.0f));
    setActual (s, ParamId::combFeedback, between (rng, 20.0f, 92.0f));
    setActual (s, ParamId::combMix, chance (rng, 0.55f) ? 0.0f : between (rng, 25.0f, 80.0f));
}

void randomiseAmpShapeInPlace (ParamSnapshot& s, juce::Random& rng)
{
    setActual (s, ParamId::ampAttack,
               chance (rng, 0.82f) ? logBetween (rng, 0.0008f, 0.03f) : logBetween (rng, 0.04f, 0.3f));
    setActual (s, ParamId::ampHold, chance (rng, 0.70f) ? 0.0f : between (rng, 0.02f, 0.4f));
    setActual (s, ParamId::ampDecay, logBetween (rng, 0.05f, 1.4f));
    setActual (s, ParamId::level, between (rng, -6.0f, -1.0f));
    setActual (s, ParamId::drive, chance (rng, 0.60f) ? 0.0f : between (rng, 15.0f, 70.0f));
    setActual (s, ParamId::crush, chance (rng, 0.65f) ? 0.0f : between (rng, 15.0f, 70.0f));
    setActual (s, ParamId::decimate, chance (rng, 0.65f) ? 0.0f : between (rng, 15.0f, 60.0f));
}

void randomiseMotionInPlace (ParamSnapshot& s, juce::Random& rng)
{
    if (chance (rng, 0.45f))
    {
        setChoice (s, ParamId::lfoTarget, 0);
        setActual (s, ParamId::lfoDepth, 0.0f);
        setActual (s, ParamId::lfoRate, logBetween (rng, 0.2f, 10.0f));
    }
    else
    {
        setChoice (s, ParamId::lfoTarget, 1 + rng.nextInt (5));
        setActual (s, ParamId::lfoRate, logBetween (rng, 0.15f, 18.0f));
        setActual (s, ParamId::lfoDepth, between (rng, 15.0f, 75.0f));
    }
}

void randomiseSpaceInPlace (ParamSnapshot& s, juce::Random& rng)
{
    setActual (s, ParamId::delayTime, logBetween (rng, 25.0f, 550.0f));
    setActual (s, ParamId::delayFeedback, between (rng, 10.0f, 75.0f));
    setActual (s, ParamId::delayMix, chance (rng, 0.50f) ? 0.0f : between (rng, 10.0f, 65.0f));
    setActual (s, ParamId::delayMod, between (rng, 0.0f, 90.0f));
    setActual (s, ParamId::reverbSize, between (rng, 25.0f, 85.0f));
    setActual (s, ParamId::reverbDamp, between (rng, 15.0f, 85.0f));
    setActual (s, ParamId::reverbPre, between (rng, 0.0f, 120.0f));
    setActual (s, ParamId::reverbMix, chance (rng, 0.50f) ? 0.0f : between (rng, 10.0f, 55.0f));
    setActual (s, ParamId::width, chance (rng, 0.70f) ? 100.0f : between (rng, 20.0f, 190.0f));
}

int randomEnabledTransientType (juce::Random& rng, int typeCount, int avoid)
{
    const auto enabledCount = juce::jmax (1, typeCount - 1);
    auto chosen = 1 + rng.nextInt (enabledCount);

    for (int attempt = 0; attempt < 8 && avoid > 0 && chosen == avoid; ++attempt)
        chosen = 1 + rng.nextInt (enabledCount);

    return chosen;
}

void randomiseTransientInPlace (ParamSnapshot& s, juce::Random& rng, bool allowOff)
{
    const auto typeCount = static_cast<int> (specFor (ParamId::transientType).choices.size());

    if (allowOff && chance (rng, 0.45f))
    {
        setChoice (s, ParamId::transientType, 0);
    }
    else
    {
        const auto current = static_cast<int> (std::round (s[idx (ParamId::transientType)]));
        setChoice (s, ParamId::transientType, randomEnabledTransientType (rng, typeCount, current));
    }

    setActual (s, ParamId::transientLevel, between (rng, 50.0f, 85.0f));
    setActual (s, ParamId::transientTune, between (rng, -12.0f, 12.0f));
    setActual (s, ParamId::transientDecay, logBetween (rng, 0.02f, 0.22f));
}

void nudgeParam (ParamSnapshot& s, ParamId id, juce::Random& rng, float strength)
{
    const auto& spec = specFor (id);
    const auto normalized = toNormalized (spec, s[idx (id)]);
    const auto delta = (rng.nextFloat() - rng.nextFloat()) * strength;
    s[idx (id)] = fromNormalized (spec, juce::jlimit (0.0f, 1.0f, normalized + delta));
}

void nudgeRandomParams (ParamSnapshot& s, juce::Random& rng, const std::vector<ParamId>& candidates, int count,
                        float strength)
{
    if (candidates.empty())
        return;

    for (int i = 0; i < count; ++i)
    {
        const auto id = candidates[static_cast<size_t> (rng.nextInt (static_cast<int> (candidates.size())))];
        nudgeParam (s, id, rng, strength);
    }
}
} // namespace

ParamSnapshot randomiseAll (juce::Random& rng)
{
    auto s = makeDefaultSnapshot();

    randomiseSourceInPlace (s, rng);
    randomiseFilterInPlace (s, rng);
    randomiseAmpShapeInPlace (s, rng);
    randomiseMotionInPlace (s, rng);
    randomiseSpaceInPlace (s, rng);
    randomiseTransientInPlace (s, rng, true);

    return sanitizeSnapshot (s);
}

ParamSnapshot randomiseSection (const ParamSnapshot& current, ParamSection section, juce::Random& rng)
{
    auto s = current;

    switch (section)
    {
        case ParamSection::source:
            randomiseSourceInPlace (s, rng);
            break;
        case ParamSection::filterComb:
            randomiseFilterInPlace (s, rng);
            break;
        case ParamSection::ampShape:
            randomiseAmpShapeInPlace (s, rng);
            break;
        case ParamSection::motion:
            randomiseMotionInPlace (s, rng);
            break;
        case ParamSection::space:
            randomiseSpaceInPlace (s, rng);
            break;
        case ParamSection::transient:
            randomiseTransientInPlace (s, rng, false);
            break;
        default:
            break;
    }

    return sanitizeSnapshot (s);
}

ParamSnapshot mutateSnapshot (const ParamSnapshot& current, juce::Random& rng, float strength)
{
    static const std::vector<ParamId> candidates = {
        ParamId::pitch, ParamId::pitchEnv, ParamId::pitchTime, ParamId::pulseWidth, ParamId::partialMix,
        ParamId::fmAmount, ParamId::fmFeedback, ParamId::fmDecay, ParamId::ringAmount, ParamId::fold,
        ParamId::cutoff, ParamId::resonance, ParamId::filterEnv, ParamId::filterDecay, ParamId::combFeedback,
        ParamId::combMix, ParamId::drive, ParamId::crush, ParamId::decimate, ParamId::ampAttack,
        ParamId::ampHold, ParamId::ampDecay, ParamId::level, ParamId::lfoRate, ParamId::lfoDepth,
        ParamId::delayTime, ParamId::delayFeedback, ParamId::delayMix, ParamId::delayMod, ParamId::reverbSize,
        ParamId::reverbDamp, ParamId::reverbPre, ParamId::reverbMix, ParamId::width,
        ParamId::transientLevel, ParamId::transientTune, ParamId::transientDecay
    };

    auto s = current;

    const auto count = 3 + rng.nextInt (4);
    nudgeRandomParams (s, rng, candidates, count, strength);

    if (chance (rng, 0.30f))
        setChoice (s, ParamId::wave, differentChoice (rng, static_cast<int> (std::round (s[idx (ParamId::wave)])), 5));

    if (chance (rng, 0.25f))
        setChoice (s, ParamId::filterMode,
                   differentChoice (rng, static_cast<int> (std::round (s[idx (ParamId::filterMode)])), 4));

    if (chance (rng, 0.20f))
    {
        const auto target = rng.nextInt (6);
        setChoice (s, ParamId::lfoTarget, target);
        if (target == 0)
            setActual (s, ParamId::lfoDepth, 0.0f);
        else if (s[idx (ParamId::lfoDepth)] < 8.0f)
            setActual (s, ParamId::lfoDepth, between (rng, 15.0f, 55.0f));
    }

    if (chance (rng, 0.22f))
    {
        const auto typeCount = static_cast<int> (specFor (ParamId::transientType).choices.size());
        const auto current = static_cast<int> (std::round (s[idx (ParamId::transientType)]));
        const auto replacement = differentChoice (rng, current, typeCount);
        setChoice (s, ParamId::transientType, replacement);
        if (replacement != 0 && s[idx (ParamId::transientLevel)] < 8.0f)
            setActual (s, ParamId::transientLevel, between (rng, 25.0f, 70.0f));
    }

    return sanitizeSnapshot (s);
}

ParamSnapshot mutateSection (const ParamSnapshot& current, ParamSection section, juce::Random& rng, float strength)
{
    static const std::vector<ParamId> sourceCandidates = {
        ParamId::pitch, ParamId::pitchEnv, ParamId::pitchTime, ParamId::pulseWidth, ParamId::partialRatio,
        ParamId::partialMix, ParamId::fmRatio, ParamId::fmAmount, ParamId::fmFeedback, ParamId::fmDecay,
        ParamId::ringAmount, ParamId::ringRatio, ParamId::noiseAmount, ParamId::noiseTone, ParamId::fold
    };
    static const std::vector<ParamId> filterCandidates = {
        ParamId::cutoff, ParamId::resonance, ParamId::filterEnv, ParamId::filterDecay,
        ParamId::combTune, ParamId::combFeedback, ParamId::combMix
    };
    static const std::vector<ParamId> ampCandidates = {
        ParamId::ampAttack, ParamId::ampHold, ParamId::ampDecay, ParamId::level,
        ParamId::drive, ParamId::crush, ParamId::decimate
    };
    static const std::vector<ParamId> motionCandidates = { ParamId::lfoRate, ParamId::lfoDepth };
    static const std::vector<ParamId> spaceCandidates = {
        ParamId::delayTime, ParamId::delayFeedback, ParamId::delayMix, ParamId::delayMod,
        ParamId::reverbSize, ParamId::reverbDamp, ParamId::reverbPre, ParamId::reverbMix, ParamId::width
    };
    static const std::vector<ParamId> transientCandidates = {
        ParamId::transientLevel, ParamId::transientTune, ParamId::transientDecay
    };

    auto s = current;

    switch (section)
    {
        case ParamSection::source:
            nudgeRandomParams (s, rng, sourceCandidates, 2 + rng.nextInt (3), strength);
            if (chance (rng, 0.30f))
                setChoice (s, ParamId::wave,
                           differentChoice (rng, static_cast<int> (std::round (s[idx (ParamId::wave)])), 5));
            break;

        case ParamSection::filterComb:
            nudgeRandomParams (s, rng, filterCandidates, 2 + rng.nextInt (3), strength);
            if (chance (rng, 0.25f))
                setChoice (s, ParamId::filterMode,
                           differentChoice (rng, static_cast<int> (std::round (s[idx (ParamId::filterMode)])), 4));
            break;

        case ParamSection::ampShape:
            nudgeRandomParams (s, rng, ampCandidates, 2 + rng.nextInt (3), strength);
            break;

        case ParamSection::motion:
        {
            auto target = static_cast<int> (std::round (s[idx (ParamId::lfoTarget)]));

            if (target == 0)
            {
                target = 1 + rng.nextInt (5);
                setChoice (s, ParamId::lfoTarget, target);
            }
            else if (chance (rng, 0.35f))
            {
                // Stay on an active target, but move to a different one.
                auto replacement = 1 + rng.nextInt (4);
                if (replacement >= target)
                    ++replacement;
                setChoice (s, ParamId::lfoTarget, replacement);
                target = replacement;
            }

            if (target != 0 && s[idx (ParamId::lfoDepth)] < 8.0f)
                setActual (s, ParamId::lfoDepth, between (rng, 15.0f, 45.0f));

            nudgeRandomParams (s, rng, motionCandidates, 1 + rng.nextInt (2), strength);
            break;
        }

        case ParamSection::space:
            nudgeRandomParams (s, rng, spaceCandidates, 2 + rng.nextInt (3), strength);
            break;

        case ParamSection::transient:
        {
            nudgeRandomParams (s, rng, transientCandidates, 2 + rng.nextInt (2), strength);

            const auto typeCount = static_cast<int> (specFor (ParamId::transientType).choices.size());
            const auto current = static_cast<int> (std::round (s[idx (ParamId::transientType)]));
            if (current == 0 || chance (rng, 0.35f))
            {
                // Section-mutate keeps the transient active: it either switches on a
                // transient or moves to a different one, never back to OFF.
                const auto replacement = randomEnabledTransientType (rng, typeCount, current);
                setChoice (s, ParamId::transientType, replacement);
            }

            if (s[idx (ParamId::transientLevel)] < 8.0f)
                setActual (s, ParamId::transientLevel, between (rng, 45.0f, 80.0f));
            break;
        }

        default:
            break;
    }

    return sanitizeSnapshot (s);
}
} // namespace drumz
