#include "model/MidiTools.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace rgpe::tools
{
    namespace
    {
        // The strokes a tool works on: the selection, or everything
        std::vector<int> targets (const EditableRiff& e)
        {
            auto sel = e.selectedIndices();
            if (! sel.empty())
                return sel;

            std::vector<int> all ((size_t) e.riff.strokes.size());
            for (size_t i = 0; i < all.size(); ++i)
                all[i] = (int) i;
            return all;
        }

        int randomBetween (juce::Random& r, int lo, int hi)
        {
            return hi <= lo ? lo : lo + r.nextInt (hi - lo + 1);
        }
    }

    //==========================================================================
    void humanize (EditableRiff& e, juce::Random& r, int timingTicks, int velocityRange)
    {
        const int L = e.riff.lengthTicks;

        for (auto i : targets (e))
        {
            auto& s = e.riff.strokes[(size_t) i];
            if (timingTicks > 0)
                s.tick = juce::jlimit (0, juce::jmax (0, L - 1), s.tick + randomBetween (r, -timingTicks, timingTicks));
            if (velocityRange > 0)
                s.velocity = juce::jlimit (1, 127, s.velocity + randomBetween (r, -velocityRange, velocityRange));
        }

        e.normalise();
    }

    //==========================================================================
    int swungPosition (int index, int gridTicks, int amount) noexcept
    {
        const int offset = (index % 2 != 0) ? (int) std::llround (juce::jlimit (0, 100, amount) / 100.0 * gridTicks / 3.0) : 0;
        return index * gridTicks + offset;
    }

    void quantizeSwing (EditableRiff& e, int gridTicks, int amount)
    {
        if (gridTicks <= 1)
            return;

        const int L = e.riff.lengthTicks;

        for (auto i : targets (e))
        {
            auto& s = e.riff.strokes[(size_t) i];
            const int k0 = s.tick / gridTicks;
            int best = s.tick, bestDistance = std::numeric_limits<int>::max();

            for (int k = juce::jmax (0, k0 - 1); k <= k0 + 1; ++k)
            {
                const int p = swungPosition (k, gridTicks, amount);
                if (std::abs (p - s.tick) < bestDistance)
                {
                    bestDistance = std::abs (p - s.tick);
                    best = p;
                }
            }

            s.tick = juce::jlimit (0, juce::jmax (0, L - 1), best);
        }

        e.normalise();
    }

    //==========================================================================
    void timeStretch (EditableRiff& e, double factor)
    {
        if (factor <= 0.0)
            return;

        auto scale = [factor] (int t) { return (int) std::llround (t * factor); };
        auto& r = e.riff;

        for (auto& s : r.strokes)
        {
            s.tick = scale (s.tick);
            s.length = juce::jmax (1, scale (s.length));
        }

        for (auto& c : r.chords)
        {
            c.tick = scale (c.tick);
            c.length = juce::jmax (1, scale (c.length));
        }

        for (auto& c : r.controls)
            c.tick = scale (c.tick);

        r.loopStart = scale (r.loopStart);
        r.loopEnd = scale (r.loopEnd);

        const int bar = r.barLengthTicks();
        r.lengthTicks = juce::jmax (1, (scale (r.lengthTicks) + bar - 1) / bar) * bar;
        e.normalise();
    }

    //==========================================================================
    juce::StringArray diceStyleNames()
    {
        return { "Strum", "Pick", "Bass & chord", "Funk" };
    }

    void dice (EditableRiff& e, juce::Random& r, const DiceSettings& d)
    {
        auto& riff = e.riff;
        const int barLength = riff.barLengthTicks();
        const int beat = ticksPerQuarter * 4 / juce::jmax (1, riff.timeSigDenominator);
        const int bar = juce::jlimit (0, juce::jmax (0, riff.numBars() - 1), d.bar);
        const int b0 = bar * barLength;

        // Grid: 8ths, or 16ths for dense bars and funk; density scaled to the meter (per beat)
        const int beatsPerBar = barLength / beat;
        const int density = juce::jlimit (1, 32, (int) std::llround (d.density * barLength / (4.0 * ticksPerQuarter)));
        const bool sixteenths = d.style == DiceSettings::Style::funk || density > beatsPerBar * (beat >= ticksPerQuarter ? 2 : 1);
        const int grid = sixteenths ? ticksPerQuarter / 4 : ticksPerQuarter / 2;
        const int slots = juce::jmax (1, barLength / grid);

        // Pick the slots: the downbeat always, then weighted (beats count three times)
        std::vector<int> chosen { 0 };
        std::vector<int> pool;
        for (int k = 1; k < slots; ++k)
            for (int w = 0; w < ((k * grid) % beat == 0 ? 3 : 1); ++w)
                pool.push_back (k);

        while ((int) chosen.size() < juce::jmin (density, slots) && ! pool.empty())
        {
            const int k = pool[(size_t) r.nextInt ((int) pool.size())];
            chosen.push_back (k);
            pool.erase (std::remove (pool.begin(), pool.end(), k), pool.end());
        }

        std::sort (chosen.begin(), chosen.end());

        // Remove what was in the bar
        for (size_t i = riff.strokes.size(); i-- > 0;)
            if (riff.strokes[i].tick >= b0 && riff.strokes[i].tick < b0 + barLength)
            {
                riff.strokes.erase (riff.strokes.begin() + (long) i);
                e.selected.erase (e.selected.begin() + (long) i);
            }

        e.selectAll (false);
        int lastString = -1;
        bool bassToggle = false;

        for (size_t n = 0; n < chosen.size(); ++n)
        {
            const int k = chosen[n];
            const int tick = b0 + k * grid;
            const bool onBeat = (k * grid) % beat == 0;
            const bool downStroke = k % 2 == 0;   // strummers go down on the grid's strong positions
            const int next = n + 1 < chosen.size() ? chosen[n + 1] : slots;
            int note = 17;

            switch (d.style)
            {
                case DiceSettings::Style::strum:
                    note = downStroke ? 17 : 18;
                    if (! onBeat && r.nextInt (5) == 0)
                        note = downStroke ? 19 : 20;   // now and then a muted stroke
                    break;

                case DiceSettings::Style::funk:
                    note = downStroke ? 19 : 20;       // mostly muted, accents full
                    if (onBeat && r.nextInt (2) == 0)
                        note = downStroke ? 17 : 18;
                    break;

                case DiceSettings::Style::pick:
                    if (k == 0)
                        note = 9;
                    else if (onBeat && (k * grid) % (2 * beat) == 0)
                        note = (bassToggle = ! bassToggle) ? 8 : 9;
                    else
                    {
                        do note = 10 + r.nextInt (4); while (note == lastString);
                        lastString = note;
                    }
                    break;

                case DiceSettings::Style::bassAndChord:
                    if (onBeat && (k * grid) % (2 * beat) == 0)
                        note = (k == 0 || ! (bassToggle = ! bassToggle)) ? 9 : 8;
                    else
                        note = downStroke ? 17 : 18;
                    break;
            }

            Stroke s;
            s.tick = tick;
            s.length = juce::jmax (grid / 2, (next - k) * grid);
            if (note >= 17)                      // strums: short, so they can ring into the next
                s.length = juce::jmin (s.length, grid * 2);
            s.note = note;
            s.velocity = juce::jlimit (1, 127, d.velocity + (onBeat ? 8 : 0)
                                               + randomBetween (r, -d.velocityRange, d.velocityRange));
            riff.strokes.push_back (s);
            e.selected.push_back (1);
        }

        e.normalise();
    }
}
