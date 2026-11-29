#pragma once

#include <juce_core/juce_core.h>

#include "model/RiffEdit.h"

// Riffer's MIDI features (right sidebar): Dice, humanize, quantize swing and time stretch.
// They work on the selected strokes, or on all strokes when none are selected (Dice: one bar).
// No GUI; unit-tested.
namespace rgpe::tools
{
    // Humanize: random start offsets up to +-timingTicks and velocity changes up to +-velocityRange
    void humanize (EditableRiff&, juce::Random&, int timingTicks, int velocityRange);

    // Quantize swing: starts to the nearest swung grid line. amount 0 = straight, 100 = triplet feel
    // (every second grid line moves a third of a grid step later). Lengths are kept.
    void quantizeSwing (EditableRiff&, int gridTicks, int amount);
    int swungPosition (int index, int gridTicks, int amount) noexcept;

    // Time stretch: x2 or x0.5 for everything (strokes, chords, loop area); the pattern length is
    // rounded up to whole bars
    void timeStretch (EditableRiff&, double factor);

    // Dice (motif composer): new strokes for one bar, replacing the strokes in it
    struct DiceSettings
    {
        enum class Style { strum, pick, bassAndChord, funk };

        Style style = Style::strum;
        int density = 8;          // strokes per bar of 4/4 (other meters keep the same density per beat)
        int velocity = 100;       // centre
        int velocityRange = 12;   // +-
        int bar = 0;              // 0-based
    };

    void dice (EditableRiff&, juce::Random&, const DiceSettings&);
    juce::StringArray diceStyleNames();   // in Style order
}
