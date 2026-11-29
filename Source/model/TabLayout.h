#pragma once

#include <vector>

#include "model/Chords.h"
#include "model/Riff.h"
#include "model/StrokeMap.h"

// The Tab view shows the strokes as tablature: which strings (and frets) each stroke plays with
// the chord lane's chord at that point, using the same guitar voicing as the note names
// (phase 5, checked against RealGuitar). No GUI; unit-tested.
namespace rgpe
{
    struct TabMark
    {
        int string = 1;        // 1 (high E) .. 6 (low E)
        int fret = -1;         // -1: unknown (no chord at that point)
        bool muted = false;    // muted strums: drawn as x
    };

    struct StrokeTab
    {
        std::vector<TabMark> marks;   // string 1 first
        bool strum = false;           // several strings (full, muted, slow, top, slide strums)
        StrokeDirection direction = StrokeDirection::none;
        bool slow = false;
        int semitonesLower = 0;       // the slide strums: frets 1..3 lower
        bool hasChord = false;
    };

    // voicing = nullptr when the chord lane has no chord at the stroke
    StrokeTab tabFor (const Stroke&, const GuitarVoicing* voicing);
}
