#pragma once

#include <array>
#include <string>

// RealGuitar's Stroke Map (RealGuitar 6 manual, p. 100): MIDI notes 1..22 trigger guitar strokes
// for the chord held in RealGuitar's Main zone (E1..B4). No JUCE dependency.
namespace rgpe
{
    enum class StrokeGroup
    {
        full,       // full strum
        muted,      // muted strum
        slow,       // slow strum
        slide,      // full downstrum 1..3 semitones lower (chord slides)
        top,        // top strum: 3..4 highest strings only
        mutedTop,   // muted top strum
        topSlide,   // top downstrum 1..3 semitones lower
        string,     // single string 1..4
        bass        // Bass I (root) / Bass II (alternate bass)
    };

    enum class StrokeDirection { none, down, up };

    struct StrokeInfo
    {
        int note;                   // MIDI note number, 1..22
        const char* name;           // full name, as in the manual
        const char* rowLabel;       // short label for the grid row
        StrokeGroup group;
        StrokeDirection direction;
        int semitonesLower;         // 1..3 for slide strokes, else 0
        int stringNumber;           // 1..4 for string strokes, else 0
        bool rareRow;               // shown only when "more rows" is on
    };

    inline constexpr int numStrokes = 22;
    inline constexpr int lowestStrokeNote = 1;
    inline constexpr int highestStrokeNote = 22;

    // RealGuitar's chord input range (Main zone): E1..B4, middle C = C3 naming
    inline constexpr int mainZoneLowest = 40;
    inline constexpr int mainZoneHighest = 83;

    // All strokes in grid row order, top to bottom
    const std::array<StrokeInfo, numStrokes>& strokesInRowOrder() noexcept;

    // The stroke for a MIDI note, or nullptr if the note isn't in the Stroke Map
    const StrokeInfo* findStroke (int midiNote) noexcept;

    inline constexpr bool isStrokeNote (int midiNote) noexcept
    {
        return midiNote >= lowestStrokeNote && midiNote <= highestStrokeNote;
    }

    // Row index (0 = top) of a note in the grid; rare rows are skipped unless showRareRows is true.
    // Returns -1 for non-stroke notes, or for a rare stroke when rare rows are hidden.
    int rowForNote (int midiNote, bool showRareRows) noexcept;
    int numRows (bool showRareRows) noexcept;

    // Note name. middleCOctave = 3 gives RealGuitar/Cubase names (60 = C3, 1 = C#-2);
    // 4 gives the other convention (60 = C4).
    std::string noteName (int midiNote, int middleCOctave = 3);
}
