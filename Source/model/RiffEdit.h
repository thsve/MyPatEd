#pragma once

#include <vector>

#include "model/Riff.h"

// Editing operations on a riff with a selection (no GUI, unit-tested). The editor keeps one
// EditableRiff, changes it with these functions and hands the riff to the processor.
namespace rgpe
{
    struct EditableRiff
    {
        Riff riff;
        std::vector<char> selected;   // one flag per stroke, same order

        // Sorts strokes (and their flags) by time, keeps them inside the pattern, drops empty ones
        void normalise();

        int numSelected() const noexcept;
        bool anySelected() const noexcept { return numSelected() > 0; }
        std::vector<int> selectedIndices() const;
        void selectAll (bool shouldSelect);
        void selectOnly (int index);
        void setRiffKeepSelectionIfSameSize (const Riff& r);
    };

    namespace edit
    {
        // ---- Grid helpers
        int snapTick (int tick, int grid) noexcept;   // nearest grid line; grid <= 1 = no snap
        int noteForRow (int row, bool showRareRows) noexcept;   // -1 if out of range

        // ---- Strokes
        // Adds a stroke and selects only it; returns its index
        int addStroke (EditableRiff&, Stroke);
        void deleteSelected (EditableRiff&);
        void deleteStroke (EditableRiff&, int index);

        // Moves the selected strokes of `start` by deltaTicks and deltaRows. The time delta is
        // snapped so the anchor stroke lands on the grid, and clamped so nothing leaves the
        // pattern. Rows wrap neither way; strokes on rows that aren't shown keep their stroke.
        EditableRiff moved (const EditableRiff& start, int anchor, int deltaTicks, int deltaRows,
                            int grid, bool showRareRows);

        // Changes the length of the selected strokes by the anchor's change, so its end lands on the
        // grid. Lengths never go below minLength.
        EditableRiff resized (const EditableRiff& start, int anchor, int deltaTicks, int grid, int minLength);

        // Copies the selected strokes (the copies become the selection)
        void duplicateSelectionInPlace (EditableRiff&);
        // Copies the selection right after itself (span rounded up to the grid), like Riffer's Ctrl+D
        void duplicateSelection (EditableRiff&, int grid);

        // Selected strokes relative to the first one's start (for copy / paste)
        std::vector<Stroke> copySelection (const EditableRiff&);
        void paste (EditableRiff&, const std::vector<Stroke>& clip, int atTick);

        void quantizeStarts (EditableRiff&, int grid);   // Q: start on the nearest grid line, length kept
        void quantizeEnds (EditableRiff&, int grid);     // Alt+Q: end on the nearest grid line
        void changeVelocity (EditableRiff&, int delta);
        void setVelocity (EditableRiff&, int velocity);
        void setLength (EditableRiff&, int length);
        void setStart (EditableRiff&, int tick);         // single selection only
        void setNote (EditableRiff&, int note);
        void moveRows (EditableRiff&, int deltaRows, bool showRareRows);   // Up/Down arrows

        // Left/Right arrows: the previous/next stroke on the same row as the selected one
        int neighbourOnRow (const EditableRiff&, int index, int direction);

        // ---- Tools (phase 3b)
        // Split: two strokes at atTick (both parts at least 1 tick); false if it can't split there
        bool split (EditableRiff&, int index, int atTick);
        // Glue: joins the stroke with the next one on its row; false if there's none
        bool glueWithNext (EditableRiff&, int index);
        void setMuted (EditableRiff&, const std::vector<int>& indices, bool muted);

        // Right-click menu
        void deoverlap (EditableRiff&);                    // trims strokes that overlap the next on their row
        void roundVelocities (EditableRiff&, int step);    // selected strokes, to the nearest step (5, 10)

        // Strums to strings: each selected Full, Slow or Top strum (all of them when nothing is
        // selected) becomes one stroke per string it plays with the chord lane's chord there, as the
        // Tab view shows it: strings 1-4 on String 1-4, the bass string on Bass I, the string between
        // on Bass II when the chord's Bass II is that string. Down strums go low to high, up strums
        // high to low, each string a little later (strumSpread, slowStrumSpread ticks); all end with
        // the strum. Muted and slide strums, and strums without a chord, stay as they are.
        inline constexpr int strumSpread = 20, slowStrumSpread = 80;   // ticks per string (1920 per quarter)
        struct StringsResult { int converted = 0, withoutChord = 0; };
        StringsResult strumsToStrings (EditableRiff&);

        // ---- Pattern
        void setBars (EditableRiff&, int bars);                         // drops strokes past the end
        void setTimeSignature (EditableRiff&, int numerator, int denominator);   // keeps the number of bars

        // ---- Chord lane
        // Adds a chord (a chord starting at the same tick is replaced); returns its index
        int setChord (EditableRiff&, int tick, int length, const Chord&);
        void deleteChord (EditableRiff&, int index);
        void moveChord (EditableRiff&, int index, int newTick);
        void resizeChord (EditableRiff&, int index, int newLength);
        // Transposes every chord (and the key, if the pattern has one) by semitones
        void transposeChords (EditableRiff&, int semitones);
        // Sets the key and scale (keyIndex = scale * 12 + tonic, see Chords.h); the chords move with
        // the tonic when the pattern had a key (a scale change alone moves nothing)
        void setKey (EditableRiff&, int keyIndex);

        // Loop area for the own Play (0, 0 = whole pattern)
        void setLoopArea (EditableRiff&, int start, int end);
        // P: from the first selected start to the last selected end, widened to the grid
        void loopAreaFromSelection (EditableRiff&, int grid);
    }
}
