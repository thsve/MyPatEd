#include <juce_core/juce_core.h>

#include "model/PatternFile.h"
#include "model/RiffEdit.h"
#include "model/StrokeMap.h"

using namespace rgpe;

namespace
{
    constexpr int q = ticksPerQuarter;
    constexpr int s16 = q / 4;

    EditableRiff make()
    {
        EditableRiff e;
        e.riff.lengthTicks = 4 * q;   // 1 bar 4/4
        e.riff.strokes = { { 0, q / 2, 9, 100, 1 },       // Bass I
                           { q, s16, 17, 90, 1 },         // Full down
                           { 2 * q, s16, 18, 80, 1 } };   // Full up
        e.selectAll (false);
        return e;
    }
}

class RiffEditTests final : public juce::UnitTest
{
public:
    RiffEditTests() : juce::UnitTest ("Riff editing", "MyPatEd") {}

    void runTest() override
    {
        beginTest ("Snap and rows");
        {
            expectEquals (edit::snapTick (250, s16), 480);
            expectEquals (edit::snapTick (239, s16), 0);
            expectEquals (edit::snapTick (-250, s16), -480);
            expectEquals (edit::snapTick (123, 1), 123);
            expectEquals (edit::noteForRow (0, false), 22);
            expectEquals (edit::noteForRow (13, false), 9);
            expectEquals (edit::noteForRow (14, false), -1);
            for (int row = 0; row < numRows (true); ++row)
                expectEquals (rowForNote (edit::noteForRow (row, true), true), row);
        }

        beginTest ("Add keeps order and selects only the new stroke");
        {
            auto e = make();
            e.selectAll (true);
            const int i = edit::addStroke (e, { q / 2, s16, 19, 70, 1 });
            expectEquals (i, 1);
            expectEquals (e.numSelected(), 1);
            expectEquals (e.riff.strokes[1].note, 19);
        }

        beginTest ("Move: snapped, clamped to the pattern, rows keep the group's shape");
        {
            auto e = make();
            e.selected = { 0, 1, 1 };
            auto m = edit::moved (e, 1, 300, 0, s16, false);   // anchor at q + 300 -> snaps to q + 480
            expectEquals (m.riff.strokes[1].tick, q + s16);
            expectEquals (m.riff.strokes[2].tick, 2 * q + s16);
            expectEquals (m.numSelected(), 2);

            auto far = edit::moved (e, 1, 100 * q, 0, s16, false);   // can't leave the pattern
            expect (far.riff.strokes.back().tick < far.riff.lengthTicks);
            expectEquals ((int) far.riff.strokes.size(), 3);

            // Full down (row 5) and Full up (row 4) moved far up: the group stops when Full up reaches row 0
            auto up = edit::moved (e, 1, 0, -100, s16, false);
            expectEquals (rowForNote (up.riff.strokes[1].note, false), 1);   // Full down -> Slow down
            expectEquals (rowForNote (up.riff.strokes[2].note, false), 0);   // Full up -> Slow up
        }

        beginTest ("Resize: anchor end on the grid, never below the minimum, trimmed at the end");
        {
            auto e = make();
            e.selected = { 1, 0, 0 };
            auto r = edit::resized (e, 0, 300, s16, s16);   // end 960 + 300 snaps to 1440
            expectEquals (r.riff.strokes[0].length, q / 2 + s16);
            auto same = edit::resized (e, 0, 200, s16, s16); // less than half a step: snaps back
            expectEquals (same.riff.strokes[0].length, q / 2);
            auto tiny = edit::resized (e, 0, -10 * q, s16, s16);
            expectEquals (tiny.riff.strokes[0].length, s16);
            auto huge = edit::resized (e, 0, 100 * q, s16, s16);
            expectEquals (huge.riff.strokes[0].end(), huge.riff.lengthTicks);
        }

        beginTest ("Delete, duplicate after the selection, copy and paste");
        {
            auto e = make();
            e.selected = { 0, 1, 0 };
            edit::duplicateSelection (e, s16);
            expectEquals ((int) e.riff.strokes.size(), 4);
            expectEquals (e.numSelected(), 1);
            expectEquals (e.riff.strokes[e.selectedIndices().front()].tick, q + s16);

            edit::deleteSelected (e);
            expectEquals ((int) e.riff.strokes.size(), 3);

            e.selected = { 1, 1, 0 };
            const auto clip = edit::copySelection (e);
            expectEquals ((int) clip.size(), 2);
            expectEquals (clip[0].tick, 0);
            expectEquals (clip[1].tick, q);

            edit::paste (e, clip, 3 * q);   // the second copy (at 4q) falls outside and is dropped
            expectEquals ((int) e.riff.strokes.size(), 4);
            expectEquals (e.numSelected(), 1);
            expectEquals (e.riff.strokes.back().tick, 3 * q);
        }

        beginTest ("Duplicate in place (Alt+drag) then move");
        {
            auto e = make();
            e.selected = { 0, 1, 0 };
            edit::duplicateSelectionInPlace (e);
            expectEquals ((int) e.riff.strokes.size(), 4);
            auto m = edit::moved (e, e.selectedIndices().front(), q, 0, s16, false);
            expectEquals (m.riff.strokes[1].tick, q);       // original stays
            expectEquals (m.riff.strokes[3].tick, 2 * q);   // copy moved (sorted after Full up at 2q by note)
        }

        beginTest ("Quantize starts and ends, velocity, length, start, stroke");
        {
            auto e = make();
            e.riff.strokes[1].tick = q + 100;
            e.riff.strokes[1].length = 300;
            e.selected = { 0, 1, 0 };
            edit::quantizeStarts (e, s16);
            expectEquals (e.riff.strokes[1].tick, q);
            edit::quantizeEnds (e, s16);
            expectEquals (e.riff.strokes[1].end(), q + s16);

            edit::changeVelocity (e, 50);
            expectEquals (e.riff.strokes[1].velocity, 127);
            edit::setVelocity (e, 0);
            expectEquals (e.riff.strokes[1].velocity, 1);

            edit::setLength (e, 2 * s16);
            expectEquals (e.riff.strokes[1].length, 2 * s16);

            edit::setStart (e, 3 * q);
            expectEquals (e.riff.strokes.back().tick, 3 * q);
            expect (e.selected.back() != 0);

            edit::setNote (e, 13);
            expectEquals (e.riff.strokes.back().note, 13);
            edit::setNote (e, 60);   // not a stroke: ignored
            expectEquals (e.riff.strokes.back().note, 13);
        }

        beginTest ("Up/Down change the row; Left/Right find the neighbour on the same row");
        {
            auto e = make();
            e.riff.strokes.push_back ({ 3 * q, s16, 17, 90, 1 });
            e.normalise();
            e.selected = { 0, 1, 0, 0 };
            edit::moveRows (e, 1, false);   // Full down -> Top up (the next row down)
            expectEquals (e.riff.strokes[1].note, 5);

            auto f = make();
            f.riff.strokes.push_back ({ 3 * q, s16, 17, 90, 1 });
            f.normalise();
            expectEquals (edit::neighbourOnRow (f, 1, 1), 3);
            expectEquals (edit::neighbourOnRow (f, 3, -1), 1);
            expectEquals (edit::neighbourOnRow (f, 0, 1), -1);
        }

        beginTest ("Bars and time signature");
        {
            auto e = make();
            edit::setBars (e, 2);
            expectEquals (e.riff.lengthTicks, 8 * q);
            e.riff.strokes.push_back ({ 7 * q, s16, 17, 90, 1 });
            e.normalise();
            edit::setBars (e, 1);
            expectEquals ((int) e.riff.strokes.size(), 3);   // the stroke in bar 2 is gone

            edit::setTimeSignature (e, 3, 4);
            expectEquals (e.riff.lengthTicks, 3 * q);
            expectEquals ((int) e.riff.strokes.size(), 3);   // all three start before beat 3 ends

            edit::setTimeSignature (e, 6, 8);
            expectEquals (e.riff.lengthTicks, 3 * q);         // 6/8 = 3 quarters
        }

        beginTest ("Normalise trims at the end and keeps flags with their strokes");
        {
            EditableRiff e;
            e.riff.lengthTicks = q;
            e.riff.strokes = { { q / 2, q, 17, 90, 1 }, { 0, s16, 18, 80, 1 }, { q, s16, 19, 70, 1 } };
            e.selected = { 1, 0, 1 };
            e.normalise();
            expectEquals ((int) e.riff.strokes.size(), 2);
            expectEquals (e.riff.strokes[0].note, 18);
            expect (e.selected[0] == 0 && e.selected[1] != 0);
            expectEquals (e.riff.strokes[1].end(), q);
        }
    }
};

static RiffEditTests riffEditTests;

class RiffEditTools3bTests final : public juce::UnitTest
{
public:
    RiffEditTools3bTests() : juce::UnitTest ("Riff editing: tools", "MyPatEd") {}

    void runTest() override
    {
        beginTest ("Split");
        {
            auto e = make();
            e.selected = { 1, 0, 0 };
            expect (edit::split (e, 0, s16));
            expectEquals ((int) e.riff.strokes.size(), 4);
            expectEquals (e.riff.strokes[0].length, s16);
            expectEquals (e.riff.strokes[1].tick, s16);
            expectEquals (e.riff.strokes[1].end(), q / 2);
            expect (e.selected[0] != 0 && e.selected[1] != 0);   // both halves stay selected
            expect (! edit::split (e, 0, 0));                      // not inside the stroke
            expect (! edit::split (e, 0, s16));
        }

        beginTest ("Glue with the next stroke on the row");
        {
            auto e = make();
            e.riff.strokes.push_back ({ 3 * q, s16, 17, 70, 1 });
            e.normalise();
            expect (edit::glueWithNext (e, 1));
            expectEquals ((int) e.riff.strokes.size(), 3);
            expectEquals (e.riff.strokes[1].tick, q);
            expectEquals (e.riff.strokes[1].end(), 3 * q + s16);
            expect (! edit::glueWithNext (e, 0));   // no other Bass I
        }

        beginTest ("Mute: kept, but not saved to files");
        {
            auto e = make();
            edit::setMuted (e, { 1 }, true);
            expect (e.riff.strokes[1].muted);

            juce::MemoryOutputStream out;
            writePattern (e.riff, out);
            juce::MemoryInputStream in (out.getData(), out.getDataSize(), false);
            const auto back = readPattern (in);
            expectEquals ((int) back.riff.strokes.size(), 2);

            expect (riffFromValueTree (riffToValueTree (e.riff)) == e.riff);   // kept in the plugin state
        }

        beginTest ("Deoverlap and velocity rounding");
        {
            auto e = make();
            e.riff.strokes = { { 0, q, 17, 93, 1 }, { q / 2, q, 17, 87, 1 }, { 2 * q, q, 17, 90, 1 }, { 2 * q, q, 17, 90, 2 } };
            e.normalise();
            edit::deoverlap (e);
            expectEquals (e.riff.strokes[0].length, q / 2);
            expectEquals (e.riff.strokes[1].length, q);       // ends at 1.5q, before the next at 2q
            expectEquals (e.riff.strokes[2].length, q);       // doubled: left alone

            e.selectAll (true);
            edit::roundVelocities (e, 10);
            expectEquals (e.riff.strokes[0].velocity, 90);
            expectEquals (e.riff.strokes[1].velocity, 90);
            edit::roundVelocities (e, 5);
            expectEquals (e.riff.strokes[0].velocity, 90);
        }

        beginTest ("Loop area: set, from the selection, cleared when it covers everything");
        {
            auto e = make();
            edit::setLoopArea (e, 2 * q, q);   // either order
            expectEquals (e.riff.loopStart, q);
            expectEquals (e.riff.loopEnd, 2 * q);
            expect (e.riff.hasLoopArea());

            e.selected = { 0, 1, 0 };
            edit::loopAreaFromSelection (e, q);   // only Full down (at q) is selected
            expectEquals (e.riff.loopStart, q);
            expectEquals (e.riff.loopEnd, 2 * q);   // Full down ends at q + 1/16: widened to 2q

            edit::setLoopArea (e, 0, e.riff.lengthTicks);
            expect (! e.riff.hasLoopArea());
            expectEquals (e.riff.loopEnd, 0);

            edit::setLoopArea (e, q, 3 * q);
            edit::setBars (e, 1);
            expectEquals (e.riff.loopEnd, 3 * q);
            expect (riffFromValueTree (riffToValueTree (e.riff)) == e.riff);
        }
    }
};

static RiffEditTools3bTests riffEditTools3bTests;

#include "model/TimeFormat.h"

class TimeFormatTests final : public juce::UnitTest
{
public:
    TimeFormatTests() : juce::UnitTest ("Time format", "MyPatEd") {}

    void runTest() override
    {
        Riff r44;
        Riff r68;
        r68.timeSigNumerator = 6;
        r68.timeSigDenominator = 8;

        beginTest ("Positions as bar.beat.16th");
        {
            expectEquals (timefmt::position (0, r44), juce::String ("1.1.1"));
            expectEquals (timefmt::position (q + s16, r44), juce::String ("1.2.2"));
            expectEquals (timefmt::position (4 * q + 3 * q, r44), juce::String ("2.4.1"));
            expectEquals (timefmt::position (q + 100, r44), juce::String ("1.2.1+100"));
            expectEquals (timefmt::position (q / 2 + s16, r68), juce::String ("1.2.2"));   // 6/8: beats are eighths
            expectEquals (timefmt::position (3 * q, r68), juce::String ("2.1.1"));

            for (int t : { 0, 480, 1900, 7680, 9999 })
                expectEquals (*timefmt::parsePosition (timefmt::position (t, r44), r44), t);

            expectEquals (*timefmt::parsePosition ("2", r44), 4 * q);
            expectEquals (*timefmt::parsePosition ("1.3", r44), 2 * q);
            expect (! timefmt::parsePosition ("abc", r44).has_value());
            expect (! timefmt::parsePosition ("", r44).has_value());
        }

        beginTest ("Lengths as note values");
        {
            expectEquals (timefmt::length (960), juce::String ("1/8"));
            expectEquals (timefmt::length (1440), juce::String ("1/8."));
            expectEquals (timefmt::length (640), juce::String ("1/16T"));
            expectEquals (timefmt::length (1500), juce::String ("1500 t"));
            expectEquals (timefmt::length (3 * s16), juce::String ("1/8."));   // three 16ths = dotted 8th
            expectEquals (timefmt::length (3 * s16 / 2), juce::String ("1/16."));
            expectEquals (timefmt::length (5 * s16), juce::String ("5/16"));

            expectEquals (*timefmt::parseLength ("1/8"), 960);
            expectEquals (*timefmt::parseLength ("1/4."), 2880);
            expectEquals (*timefmt::parseLength ("1/8t"), 1280);
            expectEquals (*timefmt::parseLength ("3/16"), 1440);
            expectEquals (*timefmt::parseLength ("100"), 100);
            expectEquals (*timefmt::parseLength ("100 t"), 100);
            expect (! timefmt::parseLength ("x/y").has_value());
            expect (! timefmt::parseLength ("1/7").has_value());
        }
    }
};

static TimeFormatTests timeFormatTests;
