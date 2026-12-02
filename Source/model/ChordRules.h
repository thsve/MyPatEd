#pragma once

#include <array>
#include <optional>
#include <vector>

#include <juce_core/juce_core.h>

#include "model/UserChords.h"

// Checks for a guitar fingering of a chord, from RealGuitar's Chord Map (manual p. 54: the 30 types
// and the degrees that can be omitted), and the text format for importing user chords. No GUI;
// unit-tested.
namespace rgpe
{
    struct FingeringCheck
    {
        bool ok = false;                // a valid voicing of the chord (problems is empty)
        juce::StringArray problems;     // missing or foreign notes, wrong bass, nothing played
        juce::StringArray remarks;      // not wrong, worth knowing: omitted degrees, top note, stretch
        juce::String soundsLike;        // the chord the notes form, e.g. "C", "Am7/G" (empty: none of the 30)
        std::vector<int> missingRequired;   // pitch classes the fingering still needs (root, degrees, slash bass)
    };

    // A pitch class's role in a chord: "R", "b3", "3", "5", "b7", "9", "#9", "13" ... ("B" for a slash
    // bass that isn't in the chord); empty when the note isn't in the chord
    juce::String degreeLabel (const Chord&, int pitchClass);

    // fret: string 1 (high E) first, -1 = not played. position: 1..4 (for the top note remark)
    FingeringCheck checkFingering (const Chord&, int position, const std::array<int, 6>& fret);

    // The chord a set of played notes forms (exact notes of one of the 30 types; else with the
    // degrees the Chord Map lets RealGuitar omit), lowest note as slash bass when it isn't the root
    std::optional<Chord> recogniseChord (const std::array<int, 6>& fret);

    // A shape, string 6 first: "x32010", "x 12 11 9 10 x", "x(10)9787", "5-7-7-6-5-5"
    std::optional<std::array<int, 6>> parseShape (const juce::String&);
    juce::String shapeText (const std::array<int, 6>& fret);   // "x 3 2 0 1 0" (string 6 first)

    // Import from text, one chord per line: <chord> [pos<N> | <N>] <shape>, e.g.
    //   A pos1 5 7 7 6 5 5      F#m 2 x9767x      D/F# pos1 2x0232      # a comment (# at the line
    //   start or after a space)
    // Position I when none is given.
    struct ChordListImport
    {
        std::vector<UserChord> chords;
        juce::StringArray errors;       // "line 3: ..."
    };
    ChordListImport parseChordList (const juce::String& text);
}
