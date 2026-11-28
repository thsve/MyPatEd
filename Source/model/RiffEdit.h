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

        // ---- Pattern
        void setBars (EditableRiff&, int bars);                         // drops strokes past the end
        void setTimeSignature (EditableRiff&, int numerator, int denominator);   // keeps the number of bars
    }
}
