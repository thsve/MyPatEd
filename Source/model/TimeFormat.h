#pragma once

#include <optional>

#include "model/Riff.h"

// Positions as bar.beat.16th (+ticks), lengths as note values (1/8, 1/8., 1/8T, 3/16, or ticks).
// A beat follows the riff's time signature (an eighth in 6/8). No GUI; unit-tested.
namespace rgpe::timefmt
{
    juce::String position (int tick, const Riff&);                       // "1.2.1", "2.1.3+120"
    std::optional<int> parsePosition (const juce::String&, const Riff&);  // "2", "2.3", "2.3.4", "2.3.4+60"

    juce::String length (int ticks);                                      // "1/8", "1/4.", "1/8T", "3/16", "100 t"
    std::optional<int> parseLength (const juce::String&);                 // the same forms, or plain ticks
}
