#include <juce_audio_basics/juce_audio_basics.h>

#include "model/Chords.h"
#include "model/PatternFile.h"
#include "model/RiffEdit.h"
#include "model/StrokeMap.h"

using namespace rgpe;

namespace
{
    Chord chord (const char* symbol)
    {
        const auto c = parseChord (symbol);
        jassert (c.has_value());
        return c.value_or (Chord {});
    }

    juce::String shapeOf (const char* symbol)
    {
        return guitarVoicing (chord (symbol)).shape();
    }
}

class ChordTests final : public juce::UnitTest
{
public:
    ChordTests() : juce::UnitTest ("Chords", "MyPatEd") {}

    void runTest() override
    {
        beginTest ("The 30 RealGuitar chord types: names round-trip for every root");
        {
            expectEquals ((int) chordTypes().size(), 30);

            for (int t = 0; t < 30; ++t)
                for (int root = 0; root < 12; ++root)
                    for (bool flats : { false, true })
                    {
                        const Chord c { root, t, -1 };
                        const auto text = chordName (c, flats);
                        const auto back = parseChord (text);
                        expect (back.has_value() && *back == c, text);
                    }
        }

        beginTest ("Chord symbols: spellings, slash chords, errors");
        {
            expect (chord ("Am7") == Chord { 9, findChordType ("m7"), -1 });
            expect (chord ("Bbmaj7") == Chord { 10, findChordType ("maj7"), -1 });
            expect (chord ("F#m7b5") == Chord { 6, findChordType ("m7(b5)"), -1 });
            expect (chord ("C-7") == chord ("Cm7"));
            expect (chord ("CM7") == chord ("Cmaj7"));
            expect (chord ("Cdim") == chord ("Cdim7"));
            expect (chord ("C+") == chord ("Caug"));
            expect (chord ("Csus") == chord ("Csus4"));
            expect (chord ("C69") == chord ("C6/9"));
            expect (chord ("C6/9").bass == -1);   // 6/9 is a type, not a slash chord
            expect (chord ("D/F#") == Chord { 2, 0, 6 });
            expect (chord ("G/B") == Chord { 7, 0, 11 });
            expect (chord ("C/C").bass == -1);
            expectEquals (chordName (chord ("D/F#"), false), juce::String ("D/F#"));
            expectEquals (chordName (chord ("Eb"), true), juce::String ("Eb"));
            expectEquals (chordName (chord ("Eb"), false), juce::String ("D#"));
            expect (! parseChord ("H7").has_value());
            expect (! parseChord ("Cxyz").has_value());
            expect (! parseChord ("").has_value());
        }

        beginTest ("Keyboard notes for RealGuitar: inside its chord zone, the right pitch classes");
        {
            for (int t = 0; t < 30; ++t)
                for (int root = 0; root < 12; ++root)
                    for (int bass : { -1, (root + 4) % 12 })
                    {
                        const Chord c { root, t, bass == root ? -1 : bass };
                        const auto notes = keyboardNotes (c);
                        std::set<int> got, want;
                        for (auto n : notes)
                        {
                            expect (n >= 40 && n <= 83, chordName (c, false));
                            got.insert (n % 12);
                        }
                        for (auto pc : c.pitchClasses())
                            want.insert (pc);
                        if (c.bass >= 0)
                        {
                            want.insert (c.bass);
                            expectEquals (notes.front() % 12, c.bass);   // the slash bass is the lowest
                        }
                        expect (got == want, chordName (c, false));
                    }

            expect (keyboardNotes (chord ("C")) == std::vector<int> { 60, 64, 67 });
            expect (keyboardNotes (chord ("E")) == std::vector<int> { 52, 56, 59 });
        }

        beginTest ("Guitar voicings in position I");
        {
            expectEquals (shapeOf ("C"),  juce::String ("x32010"));
            expectEquals (shapeOf ("G"),  juce::String ("320003"));
            expectEquals (shapeOf ("D"),  juce::String ("xx0232"));
            expectEquals (shapeOf ("A"),  juce::String ("x02220"));
            expectEquals (shapeOf ("E"),  juce::String ("022100"));
            expectEquals (shapeOf ("F"),  juce::String ("133211"));
            expectEquals (shapeOf ("Am"), juce::String ("x02210"));
            expectEquals (shapeOf ("Em"), juce::String ("022000"));
            expectEquals (shapeOf ("Dm"), juce::String ("xx0231"));
            expectEquals (shapeOf ("Bm"), juce::String ("x24432"));
            expectEquals (shapeOf ("Cm"), juce::String ("x35543"));
            expectEquals (shapeOf ("G7"), juce::String ("320001"));
            expectEquals (shapeOf ("C7"), juce::String ("x32310"));
            expectEquals (shapeOf ("D7"), juce::String ("xx0212"));
            expectEquals (shapeOf ("A7"), juce::String ("x02020"));
            expectEquals (shapeOf ("E7"), juce::String ("020100"));

            // Every type and root gives a voicing that contains the chord's essential tones
            for (int t = 0; t < 30; ++t)
                for (int root = 0; root < 12; ++root)
                {
                    const Chord c { root, t, -1 };
                    const auto v = guitarVoicing (c);
                    expect (v.bass1Pitch() % 12 == root, chordName (c, false));
                    for (int s = 1; s <= 6; ++s)
                        if (const int p = v.pitchOfString (s); p >= 0)
                        {
                            const auto pcs = c.pitchClasses();
                            expect (std::find (pcs.begin(), pcs.end(), p % 12) != pcs.end(), chordName (c, false) + " " + v.shape());
                        }
                }
        }

        beginTest ("Chord positions II-IV: only chord notes, the right bass, the highest note in range");
        {
            static const int topLow[]  = { 0, 64, 67, 70, 73 };
            static const int topHigh[] = { 0, 68, 71, 74, 77 };

            for (int position = 2; position <= 4; ++position)
                for (const char* type : { "", "m", "7", "m7", "maj7" })
                    for (int root = 0; root < 12; ++root)
                    {
                        const Chord c { root, findChordType (type), -1 };
                        const auto v = guitarVoicing (c, position);
                        const auto pcs = c.pitchClasses();
                        const auto label = chordName (c, false) + " pos " + juce::String (position) + " " + v.shape();

                        expectEquals (v.bass1Pitch() % 12, root, label);
                        int top = -1;
                        for (int string = 1; string <= 6; ++string)
                            if (const int p = v.pitchOfString (string); p >= 0)
                            {
                                expect (std::find (pcs.begin(), pcs.end(), p % 12) != pcs.end(), label);
                                top = juce::jmax (top, p);
                            }

                        expect (top >= topLow[position] && top <= topHigh[position], label + " top " + juce::String (top));
                    }

            // Position I is unchanged (the verified shapes)
            expectEquals (guitarVoicing (chord ("C"), 1).shape(), juce::String ("x32010"));
            expectEquals (guitarVoicing (chord ("C")).shape(), juce::String ("x32010"));
            expect (guitarVoicing (chord ("C"), 3).shape() != juce::String ("x32010"));
        }

        beginTest ("Bass I and Bass II");
        {
            auto bassNames = [] (const char* symbol)
            {
                const auto v = guitarVoicing (chord (symbol));
                return juce::String (noteName (v.bass1Pitch()) + " " + noteName (v.bass2Pitch()));
            };

            expectEquals (bassNames ("C"), juce::String ("C2 G1"));
            expectEquals (bassNames ("G"), juce::String ("G1 D2"));
            expectEquals (bassNames ("D"), juce::String ("D2 A1"));
            expectEquals (bassNames ("A"), juce::String ("A1 E1"));
            expectEquals (bassNames ("E"), juce::String ("E1 B1"));
            expectEquals (bassNames ("Am"), juce::String ("A1 E1"));
            expectEquals (bassNames ("F"), juce::String ("F1 C2"));
            expectEquals (bassNames ("G/B"), juce::String ("B1 G1"));   // slash: the bass, then the root
        }

        beginTest ("Stroke pitches (the names shown on String and Bass strokes)");
        {
            const auto v = guitarVoicing (chord ("C"));
            expectEquals (strokePitch (13, v)->pitch, 64);   // String 1: E3
            expectEquals (strokePitch (12, v)->pitch, 60);   // String 2: C3
            expectEquals (strokePitch (11, v)->pitch, 55);   // String 3: G2
            expectEquals (strokePitch (10, v)->pitch, 52);   // String 4: E2
            expectEquals (strokePitch (9, v)->pitch, 48);    // Bass I: C2
            expectEquals (strokePitch (8, v)->pitch, 43);    // Bass II: G1
            expectEquals (strokePitch (12, v)->fret, 1);
            expect (! strokePitch (17, v).has_value());

            const auto d = guitarVoicing (chord ("D"));
            expectEquals (strokePitch (10, d)->pitch, 50);   // String 4 is the open D, also Bass I
        }

        beginTest ("Keys");
        {
            expectEquals (keyIndexFromSignature (0, false), 0);    // C
            expectEquals (keyIndexFromSignature (0, true), 21);    // Am
            expectEquals (keyIndexFromSignature (-3, false), 3);   // Eb
            expectEquals (keyIndexFromSignature (2, true), 12 + 11);   // Bm
            for (int k = 0; k < 24; ++k)
            {
                int sf = 0; bool minor = false;
                keySignatureFromIndex (k, sf, minor);
                expectEquals (keyIndexFromSignature (sf, minor), k, keyName (k));
            }
            expectEquals (keyName (3), juce::String ("Eb"));
            expectEquals (keyName (21), juce::String ("Am"));
        }

        beginTest ("Chord lane: set, replace, move, resize, delete, normalise");
        {
            EditableRiff e;
            e.riff.lengthTicks = 8 * ticksPerQuarter;   // 2 bars
            const int bar = 4 * ticksPerQuarter;

            edit::setChord (e, 0, bar, chord ("C"));
            edit::setChord (e, bar, bar, chord ("Am"));
            expectEquals ((int) e.riff.chords.size(), 2);
            expect (e.riff.chordAt (100)->chord == chord ("C"));
            expect (e.riff.chordAt (bar + 5)->chord == chord ("Am"));

            edit::setChord (e, 0, bar, chord ("F"));   // same start: replaced
            expectEquals ((int) e.riff.chords.size(), 2);
            expect (e.riff.chords[0].chord == chord ("F"));

            edit::resizeChord (e, 0, bar + bar / 2);    // grows into Am, which gets shorter
            expectEquals (e.riff.chords[1].tick, bar + bar / 2);
            expectEquals (e.riff.chords[1].end(), 2 * bar);

            edit::moveChord (e, 1, 7 * ticksPerQuarter);
            expectEquals (e.riff.chords[1].tick, 7 * ticksPerQuarter);
            expectEquals (e.riff.chords[1].end(), 2 * bar);   // trimmed at the pattern end

            edit::setBars (e, 1);                        // the Am in bar 2 is gone, F is trimmed
            expectEquals ((int) e.riff.chords.size(), 1);
            expectEquals (e.riff.chords[0].end(), bar);

            edit::deleteChord (e, 0);
            expect (e.riff.chords.empty());
        }

        beginTest ("Transpose and key");
        {
            EditableRiff e;
            edit::setChord (e, 0, ticksPerQuarter * 4, chord ("D/F#"));
            edit::transposeChords (e, 2);
            expect (e.riff.chords[0].chord == chord ("E/G#"));

            e.riff.hasKey = false;
            edit::setKey (e, 21);   // Am: first key, nothing moves
            expect (e.riff.chords[0].chord == chord ("E/G#"));
            expect (e.riff.hasKey && e.riff.keyIsMinor && e.riff.keySharpsOrFlats == 0);

            edit::setKey (e, 12 + 11);   // Am -> Bm: up 2
            expect (e.riff.chords[0].chord == chord ("F#/A#"));
            expectEquals (keyName (keyIndexFromSignature (e.riff.keySharpsOrFlats, e.riff.keyIsMinor)), juce::String ("Bm"));

            edit::transposeChords (e, -2);
            expectEquals (keyName (keyIndexFromSignature (e.riff.keySharpsOrFlats, e.riff.keyIsMinor)), juce::String ("Am"));
        }

        beginTest ("Chords survive the plugin state and pattern files");
        {
            EditableRiff e;
            e.riff.lengthTicks = 8 * ticksPerQuarter;
            e.riff.strokes = { { 0, ticksPerQuarter, 17, 100, 1 } };
            edit::setChord (e, 0, 4 * ticksPerQuarter, chord ("Am7"));
            edit::setChord (e, 4 * ticksPerQuarter, 4 * ticksPerQuarter, chord ("D/F#"));

            e.riff.chordPosition = 3;
            e.riff.chords[1].position = 4;   // IV for the second chord
            expect (riffFromValueTree (riffToValueTree (e.riff)) == e.riff);

            juce::MemoryOutputStream out;
            expect (writePattern (e.riff, out));
            juce::MemoryInputStream in (out.getData(), out.getDataSize(), false);
            const auto back = readPattern (in);
            expect (back.ok);
            expect (back.riff.chords == e.riff.chords);
            expectEquals (back.riff.chordPosition, 3);
            expectEquals (chordPositionCCValue (1), 8);
            expectEquals (chordPositionCCValue (4), 96);
            expectEquals (chordPositionName (4), juce::String ("IV"));
            expectEquals ((int) back.riff.strokes.size(), 1);
        }
    }
};

static ChordTests chordTests;
