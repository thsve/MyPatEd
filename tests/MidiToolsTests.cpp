#include <juce_audio_basics/juce_audio_basics.h>

#include "model/MidiTools.h"
#include "model/PatternFile.h"

using namespace rgpe;

namespace
{
    constexpr int q = ticksPerQuarter;

    EditableRiff bar8ths()
    {
        EditableRiff e;
        e.riff.lengthTicks = 4 * q;
        for (int i = 0; i < 8; ++i)
            e.riff.strokes.push_back ({ i * q / 2, q / 2, i % 2 == 0 ? 17 : 18, 100, 1 });
        e.selectAll (false);
        return e;
    }
}

class MidiToolsTests final : public juce::UnitTest
{
public:
    MidiToolsTests() : juce::UnitTest ("MIDI tools", "MyPatEd") {}

    void runTest() override
    {
        beginTest ("Humanize: inside the limits, selection only when there is one");
        {
            juce::Random r (1);
            auto e = bar8ths();
            const auto before = e.riff;
            tools::humanize (e, r, 60, 10);
            expectEquals ((int) e.riff.strokes.size(), 8);
            bool changed = false;
            for (size_t i = 0; i < 8; ++i)
            {
                expect (std::abs (e.riff.strokes[i].tick - before.strokes[i].tick) <= 60);
                expect (std::abs (e.riff.strokes[i].velocity - 100) <= 10);
                changed = changed || ! (e.riff.strokes[i] == before.strokes[i]);
            }
            expect (changed);

            auto f = bar8ths();
            f.selected[3] = 1;
            tools::humanize (f, r, 0, 20);
            for (size_t i = 0; i < 8; ++i)
                if (i != 3)
                    expectEquals (f.riff.strokes[i].velocity, 100);
        }

        beginTest ("Swing: off-beats move later, 0 = straight, 100 = triplet feel");
        {
            expectEquals (tools::swungPosition (1, q / 2, 0), q / 2);
            expectEquals (tools::swungPosition (1, q / 2, 100), q / 2 + q / 6);   // the triplet's third 8th
            expectEquals (tools::swungPosition (2, q / 2, 100), q);

            auto e = bar8ths();
            tools::quantizeSwing (e, q / 2, 100);
            expectEquals (e.riff.strokes[0].tick, 0);
            expectEquals (e.riff.strokes[1].tick, q / 2 + q / 6);
            expectEquals (e.riff.strokes[2].tick, q);

            tools::quantizeSwing (e, q / 2, 0);   // and back to straight
            expectEquals (e.riff.strokes[1].tick, q / 2);
        }

        beginTest ("Time stretch x2 and x0.5: strokes, chords, loop area, whole bars");
        {
            auto e = bar8ths();
            e.riff.chords = { { 0, 4 * q, *parseChord ("C") } };
            e.riff.loopStart = q;
            e.riff.loopEnd = 2 * q;

            tools::timeStretch (e, 2.0);
            expectEquals (e.riff.lengthTicks, 8 * q);
            expectEquals (e.riff.strokes[1].tick, q);
            expectEquals (e.riff.strokes[1].length, q);
            expectEquals (e.riff.chords[0].length, 8 * q);
            expectEquals (e.riff.loopStart, 2 * q);

            tools::timeStretch (e, 0.5);
            expect (e.riff.strokes == bar8ths().riff.strokes);

            tools::timeStretch (e, 0.5);   // half a bar of 4/4 becomes one whole bar
            expectEquals (e.riff.lengthTicks, 4 * q);
            expectEquals (e.riff.strokes[1].tick, q / 4);
        }

        beginTest ("Dice: replaces one bar, keeps the others, follows the style");
        {
            for (auto style : { tools::DiceSettings::Style::strum, tools::DiceSettings::Style::pick,
                                tools::DiceSettings::Style::bassAndChord, tools::DiceSettings::Style::funk })
            {
                for (int seed = 1; seed <= 20; ++seed)
                {
                    juce::Random r (seed);
                    EditableRiff e;
                    e.riff.lengthTicks = 8 * q;
                    e.riff.strokes = { { 5 * q, q, 21, 90, 1 } };   // in bar 2: must stay
                    e.selectAll (false);

                    tools::DiceSettings d;
                    d.style = style;
                    d.density = 6;
                    d.bar = 0;
                    tools::dice (e, r, d);

                    int inBar1 = 0;
                    bool keptBar2 = false;
                    for (size_t i = 0; i < e.riff.strokes.size(); ++i)
                    {
                        const auto& s = e.riff.strokes[i];
                        if (s.tick < 4 * q)
                        {
                            ++inBar1;
                            expect (e.selected[i] != 0);   // the new strokes are selected
                            expect (s.velocity >= 1 && s.velocity <= 127);
                            expect (s.end() <= 8 * q);
                            if (style == tools::DiceSettings::Style::pick)
                                expect (s.note >= 8 && s.note <= 13, "pick: strings and basses");
                            if (style == tools::DiceSettings::Style::strum || style == tools::DiceSettings::Style::funk)
                                expect (s.note >= 17 && s.note <= 20, "strums");
                        }
                        else if (s.note == 21 && s.tick == 5 * q)
                        {
                            keptBar2 = true;
                        }
                    }

                    expectEquals (inBar1, 6);
                    expect (keptBar2);
                    expect (e.riff.strokes.front().tick == 0, "the downbeat is always played");
                }
            }
        }

        beginTest ("Export with chords: the chord notes come before the strokes");
        {
            Riff r;
            r.lengthTicks = 4 * q;
            r.strokes = { { 0, q, 17, 100, 1 } };
            r.chords = { { 0, 4 * q, *parseChord ("C") } };

            juce::MemoryOutputStream out;
            expect (writePattern (r, out, 480, true));
            juce::MemoryInputStream in (out.getData(), out.getDataSize(), false);
            juce::MidiFile mf;
            mf.readFrom (in);

            std::vector<int> ons;
            for (const auto* e : *mf.getTrack (1))
                if (e->message.isNoteOn())
                    ons.push_back (e->message.getNoteNumber());

            expect (ons == std::vector<int> { 60, 64, 67, 17 });

            // A normal save has no chord notes
            juce::MemoryOutputStream plain;
            writePattern (r, plain);
            juce::MemoryInputStream in2 (plain.getData(), plain.getDataSize(), false);
            const auto back = readPattern (in2);
            expectEquals (back.skippedNotes, 0);
        }
    }
};

static MidiToolsTests midiToolsTests;
