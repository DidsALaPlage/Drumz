#pragma once

#include "Params.h"

#include <juce_core/juce_core.h>

namespace drumz
{
/** Builds a complete, playable random patch biased toward unusual timbres. */
ParamSnapshot randomiseAll (juce::Random& rng);

/** Moves a handful of parameters a small distance away from the current patch. */
ParamSnapshot mutateSnapshot (const ParamSnapshot& current, juce::Random& rng, float strength = 0.14f);

/** Randomises one section only; every other parameter is left untouched. */
ParamSnapshot randomiseSection (const ParamSnapshot& current, ParamSection section, juce::Random& rng);

/** Mutates a small number of parameters inside one section only. */
ParamSnapshot mutateSection (const ParamSnapshot& current, ParamSection section, juce::Random& rng,
                             float strength = 0.14f);
} // namespace drumz
