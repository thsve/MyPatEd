#include "model/RiffEdit.h"
#include "model/TabLayout.h"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <tuple>

#include "model/StrokeMap.h"

namespace rgpe
{
    //==========================================================================
    void EditableRiff::normalise()
    {
        selected.resize (riff.strokes.size(), 0);
        const int L = juce::jmax (1, riff.lengthTicks);

        std::vector<std::pair<Stroke, char>> items;
        items.reserve (riff.strokes.size());

        for (size_t i = 0; i < riff.strokes.size(); ++i)
        {
            auto s = riff.strokes[i];
            s.tick = juce::jmax (0, s.tick);

            if (s.tick >= L || ! isStrokeNote (s.note))
                continue;   // outside the pattern

            s.length = juce::jlimit (1, L - s.tick, s.length);
            s.velocity = juce::jlimit (1, 127, s.velocity);
            s.channel = juce::jlimit (1, 16, s.channel);
            items.emplace_back (s, selected[i]);
        }

        std::stable_sort (items.begin(), items.end(), [] (const auto& a, const auto& b)
        {
            return std::tie (a.first.tick, a.first.note, a.first.channel) < std::tie (b.first.tick, b.first.note, b.first.channel);
        });

        riff.strokes.clear();
        selected.clear();

        for (const auto& [s, sel] : items)
        {
            riff.strokes.push_back (s);
            selected.push_back (sel);
        }

        // Chords inside the pattern and not overlapping (a later chord cuts the one before)
        std::stable_sort (riff.chords.begin(), riff.chords.end(), [] (const ChordEvent& a, const ChordEvent& b) { return a.tick < b.tick; });
        std::vector<ChordEvent> chords;
        for (auto c : riff.chords)
        {
            c.tick = juce::jmax (0, c.tick);
            if (c.tick >= L)
                continue;
            if (! chords.empty() && chords.back().tick == c.tick)
                chords.pop_back();   // same start: the later one wins
            if (! chords.empty() && chords.back().end() > c.tick)
                chords.back().length = c.tick - chords.back().tick;
            c.length = juce::jlimit (1, L - c.tick, c.length);
            chords.push_back (c);
        }
        riff.chords = chords;

        // Loop area inside the pattern; an empty or whole-pattern one is stored as "none"
        riff.loopStart = juce::jlimit (0, L, riff.loopStart);
        riff.loopEnd = juce::jlimit (0, L, riff.loopEnd);
        if (! riff.hasLoopArea())
            riff.loopStart = riff.loopEnd = 0;
    }

    int EditableRiff::numSelected() const noexcept
    {
        return (int) std::count_if (selected.begin(), selected.end(), [] (char c) { return c != 0; });
    }

    std::vector<int> EditableRiff::selectedIndices() const
    {
        std::vector<int> v;
        for (size_t i = 0; i < selected.size(); ++i)
            if (selected[i])
                v.push_back ((int) i);
        return v;
    }

    void EditableRiff::selectAll (bool shouldSelect)
    {
        selected.assign (riff.strokes.size(), shouldSelect ? 1 : 0);
    }

    void EditableRiff::selectOnly (int index)
    {
        selectAll (false);
        if (index >= 0 && index < (int) selected.size())
            selected[(size_t) index] = 1;
    }

    void EditableRiff::setRiffKeepSelectionIfSameSize (const Riff& r)
    {
        const bool same = r.strokes.size() == riff.strokes.size();
        riff = r;

        if (! same)
            selectAll (false);
        else
            selected.resize (riff.strokes.size(), 0);
    }

    //==========================================================================
    namespace edit
    {
        int snapTick (int tick, int grid) noexcept
        {
            if (grid <= 1)
                return tick;

            return (int) std::floor ((double) tick / grid + 0.5) * grid;
        }

        int noteForRow (int row, bool showRareRows) noexcept
        {
            int r = 0;
            for (const auto& s : strokesInRowOrder())
            {
                if (s.rareRow && ! showRareRows)
                    continue;

                if (r++ == row)
                    return s.note;
            }

            return -1;
        }

        int addStroke (EditableRiff& e, Stroke s)
        {
            e.selectAll (false);
            e.riff.strokes.push_back (s);
            e.selected.push_back (1);
            e.normalise();

            const auto sel = e.selectedIndices();
            return sel.empty() ? -1 : sel.front();
        }

        void deleteSelected (EditableRiff& e)
        {
            for (size_t i = e.riff.strokes.size(); i-- > 0;)
            {
                if (e.selected[i])
                {
                    e.riff.strokes.erase (e.riff.strokes.begin() + (long) i);
                    e.selected.erase (e.selected.begin() + (long) i);
                }
            }
        }

        void deleteStroke (EditableRiff& e, int index)
        {
            if (index < 0 || index >= (int) e.riff.strokes.size())
                return;

            e.riff.strokes.erase (e.riff.strokes.begin() + index);
            e.selected.erase (e.selected.begin() + index);
        }

        EditableRiff moved (const EditableRiff& start, int anchor, int deltaTicks, int deltaRows, int grid, bool showRareRows)
        {
            auto result = start;
            const auto sel = start.selectedIndices();

            if (sel.empty())
                return result;

            if (anchor < 0 || anchor >= (int) start.riff.strokes.size() || ! start.selected[(size_t) anchor])
                anchor = sel.front();

            const int L = start.riff.lengthTicks;
            const auto& a = start.riff.strokes[(size_t) anchor];

            // Time: the anchor snaps to the grid; the group stays inside the pattern
            int dt = deltaTicks == 0 ? 0 : snapTick (a.tick + deltaTicks, grid) - a.tick;
            int minStart = L, maxStart = 0;

            for (auto i : sel)
            {
                minStart = juce::jmin (minStart, start.riff.strokes[(size_t) i].tick);
                maxStart = juce::jmax (maxStart, start.riff.strokes[(size_t) i].tick);
            }

            dt = juce::jlimit (-minStart, L - 1 - maxStart, dt);

            // Rows: the group keeps its shape, so the delta is limited by the outermost strokes
            const int rows = numRows (showRareRows);
            int dr = deltaRows;

            for (auto i : sel)
            {
                const int row = rowForNote (start.riff.strokes[(size_t) i].note, showRareRows);
                if (row >= 0)
                    dr = juce::jlimit (-row, rows - 1 - row, dr);
            }

            for (auto i : sel)
            {
                auto& s = result.riff.strokes[(size_t) i];
                s.tick += dt;

                if (dr != 0)
                    if (const int row = rowForNote (s.note, showRareRows); row >= 0)
                        s.note = noteForRow (row + dr, showRareRows);
            }

            result.normalise();
            return result;
        }

        EditableRiff resized (const EditableRiff& start, int anchor, int deltaTicks, int grid, int minLength)
        {
            auto result = start;
            const auto sel = start.selectedIndices();

            if (sel.empty())
                return result;

            if (anchor < 0 || anchor >= (int) start.riff.strokes.size() || ! start.selected[(size_t) anchor])
                anchor = sel.front();

            const auto& a = start.riff.strokes[(size_t) anchor];
            const int newEnd = juce::jmax (a.tick + juce::jmax (1, minLength), snapTick (a.end() + deltaTicks, grid));
            const int dl = newEnd - a.end();

            for (auto i : sel)
            {
                auto& s = result.riff.strokes[(size_t) i];
                s.length = juce::jmax (juce::jmax (1, minLength), s.length + dl);
            }

            result.normalise();
            return result;
        }

        void duplicateSelectionInPlace (EditableRiff& e)
        {
            const auto sel = e.selectedIndices();
            e.selectAll (false);

            for (auto i : sel)
            {
                e.riff.strokes.push_back (e.riff.strokes[(size_t) i]);
                e.selected.push_back (1);
            }

            e.normalise();
        }

        void duplicateSelection (EditableRiff& e, int grid)
        {
            const auto sel = e.selectedIndices();
            if (sel.empty())
                return;

            int minStart = e.riff.lengthTicks, maxEnd = 0;
            for (auto i : sel)
            {
                minStart = juce::jmin (minStart, e.riff.strokes[(size_t) i].tick);
                maxEnd = juce::jmax (maxEnd, e.riff.strokes[(size_t) i].end());
            }

            int span = maxEnd - minStart;
            if (grid > 1)
                span = (span + grid - 1) / grid * grid;

            e.selectAll (false);

            for (auto i : sel)
            {
                auto s = e.riff.strokes[(size_t) i];
                s.tick += span;
                e.riff.strokes.push_back (s);
                e.selected.push_back (1);
            }

            e.normalise();   // copies past the end are dropped
        }

        std::vector<Stroke> copySelection (const EditableRiff& e)
        {
            std::vector<Stroke> clip;
            const auto sel = e.selectedIndices();

            if (sel.empty())
                return clip;

            const int base = e.riff.strokes[(size_t) sel.front()].tick;   // sorted: the first is the earliest
            for (auto i : sel)
            {
                auto s = e.riff.strokes[(size_t) i];
                s.tick -= base;
                clip.push_back (s);
            }

            return clip;
        }

        void paste (EditableRiff& e, const std::vector<Stroke>& clip, int atTick)
        {
            if (clip.empty())
                return;

            e.selectAll (false);

            for (auto s : clip)
            {
                s.tick += juce::jmax (0, atTick);
                e.riff.strokes.push_back (s);
                e.selected.push_back (1);
            }

            e.normalise();
        }

        void quantizeStarts (EditableRiff& e, int grid)
        {
            for (auto i : e.selectedIndices())
            {
                auto& s = e.riff.strokes[(size_t) i];
                s.tick = juce::jlimit (0, juce::jmax (0, e.riff.lengthTicks - 1), snapTick (s.tick, grid));
            }

            e.normalise();
        }

        void quantizeEnds (EditableRiff& e, int grid)
        {
            for (auto i : e.selectedIndices())
            {
                auto& s = e.riff.strokes[(size_t) i];
                int end = snapTick (s.end(), grid);

                if (end <= s.tick)
                    end = s.tick + juce::jmax (1, grid);

                s.length = end - s.tick;
            }

            e.normalise();
        }

        void changeVelocity (EditableRiff& e, int delta)
        {
            for (auto i : e.selectedIndices())
            {
                auto& s = e.riff.strokes[(size_t) i];
                s.velocity = juce::jlimit (1, 127, s.velocity + delta);
            }
        }

        void setVelocity (EditableRiff& e, int velocity)
        {
            for (auto i : e.selectedIndices())
                e.riff.strokes[(size_t) i].velocity = juce::jlimit (1, 127, velocity);
        }

        void setLength (EditableRiff& e, int length)
        {
            for (auto i : e.selectedIndices())
                e.riff.strokes[(size_t) i].length = juce::jmax (1, length);

            e.normalise();
        }

        void setStart (EditableRiff& e, int tick)
        {
            const auto sel = e.selectedIndices();
            if (sel.size() != 1)
                return;

            e.riff.strokes[(size_t) sel.front()].tick = juce::jlimit (0, juce::jmax (0, e.riff.lengthTicks - 1), tick);
            e.normalise();
        }

        void setNote (EditableRiff& e, int note)
        {
            if (! isStrokeNote (note))
                return;

            for (auto i : e.selectedIndices())
                e.riff.strokes[(size_t) i].note = note;

            e.normalise();
        }

        void moveRows (EditableRiff& e, int deltaRows, bool showRareRows)
        {
            e = moved (e, -1, 0, deltaRows, 1, showRareRows);
        }

        int neighbourOnRow (const EditableRiff& e, int index, int direction)
        {
            if (index < 0 || index >= (int) e.riff.strokes.size())
                return e.riff.strokes.empty() ? -1 : 0;

            const int note = e.riff.strokes[(size_t) index].note;

            for (int i = index + direction; i >= 0 && i < (int) e.riff.strokes.size(); i += direction)
                if (e.riff.strokes[(size_t) i].note == note)
                    return i;

            return -1;
        }

        bool split (EditableRiff& e, int index, int atTick)
        {
            if (index < 0 || index >= (int) e.riff.strokes.size())
                return false;

            auto s = e.riff.strokes[(size_t) index];
            if (atTick <= s.tick || atTick >= s.end())
                return false;

            auto second = s;
            second.tick = atTick;
            second.length = s.end() - atTick;
            e.riff.strokes[(size_t) index].length = atTick - s.tick;
            e.riff.strokes.push_back (second);
            e.selected.push_back (e.selected[(size_t) index]);
            e.normalise();
            return true;
        }

        bool glueWithNext (EditableRiff& e, int index)
        {
            const int next = neighbourOnRow (e, index, 1);
            if (index < 0 || next < 0)
                return false;

            auto& s = e.riff.strokes[(size_t) index];
            s.length = juce::jmax (s.length, e.riff.strokes[(size_t) next].end() - s.tick);
            deleteStroke (e, next);
            e.normalise();
            return true;
        }

        void setMuted (EditableRiff& e, const std::vector<int>& indices, bool muted)
        {
            for (auto i : indices)
                if (i >= 0 && i < (int) e.riff.strokes.size())
                    e.riff.strokes[(size_t) i].muted = muted;
        }

        void deoverlap (EditableRiff& e)
        {
            for (size_t i = 0; i < e.riff.strokes.size(); ++i)
            {
                const int next = neighbourOnRow (e, (int) i, 1);
                if (next < 0)
                    continue;

                auto& s = e.riff.strokes[i];
                const int nextTick = e.riff.strokes[(size_t) next].tick;

                if (s.end() > nextTick && nextTick > s.tick)   // doubled strokes (same start) are left alone
                    s.length = nextTick - s.tick;
            }

            e.normalise();
        }

        void roundVelocities (EditableRiff& e, int step)
        {
            if (step <= 1)
                return;

            for (auto i : e.selectedIndices())
            {
                auto& v = e.riff.strokes[(size_t) i].velocity;
                v = juce::jlimit (1, 127, (int) std::floor ((double) v / step + 0.5) * step);
            }
        }

        int setChord (EditableRiff& e, int tick, int length, const Chord& chord)
        {
            auto& chords = e.riff.chords;
            chords.erase (std::remove_if (chords.begin(), chords.end(), [tick] (const ChordEvent& c) { return c.tick == tick; }),
                          chords.end());
            chords.push_back ({ tick, juce::jmax (1, length), chord });
            e.normalise();

            for (size_t i = 0; i < chords.size(); ++i)
                if (chords[i].tick == juce::jmax (0, tick))
                    return (int) i;
            return -1;
        }

        void deleteChord (EditableRiff& e, int index)
        {
            if (index >= 0 && index < (int) e.riff.chords.size())
                e.riff.chords.erase (e.riff.chords.begin() + index);
        }

        void moveChord (EditableRiff& e, int index, int newTick)
        {
            if (index < 0 || index >= (int) e.riff.chords.size())
                return;

            auto c = e.riff.chords[(size_t) index];
            deleteChord (e, index);
            c.tick = juce::jlimit (0, juce::jmax (0, e.riff.lengthTicks - 1), newTick);
            setChord (e, c.tick, c.length, c.chord);
        }

        void resizeChord (EditableRiff& e, int index, int newLength)
        {
            if (index < 0 || index >= (int) e.riff.chords.size())
                return;

            e.riff.chords[(size_t) index].length = juce::jmax (1, newLength);
            // Growing over the next chord shortens that one instead of hiding it
            auto& chords = e.riff.chords;
            const int end = chords[(size_t) index].end();
            for (size_t i = (size_t) index + 1; i < chords.size(); ++i)
                if (chords[i].tick < end)
                {
                    const int oldEnd = chords[i].end();
                    chords[i].tick = end;
                    chords[i].length = oldEnd - end;
                }
            chords.erase (std::remove_if (chords.begin(), chords.end(), [] (const ChordEvent& c) { return c.length <= 0; }), chords.end());
            e.normalise();
        }

        void transposeChords (EditableRiff& e, int semitones)
        {
            auto shift = [semitones] (int pc) { return ((pc + semitones) % 12 + 12) % 12; };

            for (auto& c : e.riff.chords)
            {
                c.chord.root = shift (c.chord.root);
                if (c.chord.bass >= 0)
                    c.chord.bass = shift (c.chord.bass);
            }

            if (e.riff.hasKey)
                e.riff.setKeyIndex (e.riff.keyScale * 12 + shift (e.riff.keyTonic));
        }

        void setKey (EditableRiff& e, int keyIndex)
        {
            keyIndex = juce::jlimit (0, numKeys - 1, keyIndex);

            if (e.riff.hasKey)
            {
                int interval = ((keyIndex % 12 - e.riff.keyTonic) % 12 + 12) % 12;
                if (interval > 6)
                    interval -= 12;   // the shorter way
                transposeChords (e, interval);
            }

            e.riff.setKeyIndex (keyIndex);
        }

        StringsResult strumsToStrings (EditableRiff& e)
        {
            StringsResult result;
            const bool all = ! e.anySelected();
            std::vector<Stroke> strokes, added;
            std::vector<char> selected;

            for (size_t i = 0; i < e.riff.strokes.size(); ++i)
            {
                const auto& s = e.riff.strokes[i];
                const bool chosen = all || e.selected[i] != 0;
                const auto* info = findStroke (s.note);
                const bool strum = info != nullptr && (info->group == StrokeGroup::full || info->group == StrokeGroup::slow
                                                       || info->group == StrokeGroup::top);

                std::vector<std::pair<int, int>> strings;   // (string, stroke note)
                const auto* chord = chosen && strum ? e.riff.chordAt (s.tick) : nullptr;

                if (chosen && strum && chord == nullptr)
                    ++result.withoutChord;

                if (chord != nullptr)
                {
                    const auto v = guitarVoicing (chord->chord, namingPosition (e.riff.positionOf (*chord)));
                    for (const auto& m : tabFor (s, &v).marks)
                    {
                        if (m.string <= 4)                    strings.push_back ({ m.string, 14 - m.string });   // String 1..4 = 13..10
                        else if (m.string == v.bass1String)   strings.push_back ({ m.string, 9 });               // Bass I
                        else if (m.string == v.bass2String)   strings.push_back ({ m.string, 8 });               // Bass II
                    }
                }

                if (strings.empty())
                {
                    strokes.push_back (s);
                    selected.push_back (all ? 0 : e.selected[i]);
                    continue;
                }

                // Down: low string first; up: high string first
                const bool down = info->direction != StrokeDirection::up;
                std::sort (strings.begin(), strings.end(), [down] (auto a, auto b) { return down ? a.first > b.first : a.first < b.first; });

                const int count = (int) strings.size();
                const int step = juce::jmin (info->group == StrokeGroup::slow ? slowStrumSpread : strumSpread,
                                             juce::jmax (0, (s.length - 1) / count));
                for (int k = 0; k < count; ++k)
                {
                    auto n = s;
                    n.note = strings[(size_t) k].second;
                    n.tick = s.tick + k * step;
                    n.length = s.end() - n.tick;
                    added.push_back (n);
                }
                ++result.converted;
            }

            if (result.converted == 0)
                return result;

            for (const auto& n : added)
            {
                strokes.push_back (n);
                selected.push_back (1);   // the new strokes become the selection
            }

            e.riff.strokes = std::move (strokes);
            e.selected = std::move (selected);
            e.normalise();
            return result;
        }

        void setLoopArea (EditableRiff& e, int start, int end)
        {
            e.riff.loopStart = juce::jmin (start, end);
            e.riff.loopEnd = juce::jmax (start, end);
            e.normalise();
        }

        void loopAreaFromSelection (EditableRiff& e, int grid)
        {
            const auto sel = e.selectedIndices();
            if (sel.empty())
                return;

            int start = e.riff.lengthTicks, end = 0;
            for (auto i : sel)
            {
                start = juce::jmin (start, e.riff.strokes[(size_t) i].tick);
                end = juce::jmax (end, e.riff.strokes[(size_t) i].end());
            }

            if (grid > 1)
            {
                start = start / grid * grid;
                end = (end + grid - 1) / grid * grid;
            }

            setLoopArea (e, start, end);
        }

        void setBars (EditableRiff& e, int bars)
        {
            e.riff.lengthTicks = juce::jlimit (1, 64, bars) * e.riff.barLengthTicks();
            e.normalise();
        }

        void setTimeSignature (EditableRiff& e, int numerator, int denominator)
        {
            const int bars = e.riff.numBars();
            e.riff.timeSigNumerator = juce::jlimit (1, 32, numerator);
            e.riff.timeSigDenominator = juce::jlimit (1, 32, denominator);
            e.riff.lengthTicks = bars * e.riff.barLengthTicks();
            e.normalise();
        }
    }
}
