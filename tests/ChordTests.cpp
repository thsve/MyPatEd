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

        beginTest ("Scale awareness: key chords, degrees, in key");
        {
            const int C = 0, Am = 12 + 9, Eb = 3, Fsm = 12 + 6, AmHarm = 24 + 9, AmMel = 36 + 9,
                      Ddor = 48 + 2, Ephr = 60 + 4, Flyd = 72 + 5, Gmix = 84 + 7, Bloc = 96 + 11;
            const auto names = [] (int key, bool flats)
            {
                juce::StringArray a;
                for (const auto& c : keyChords (key))
                    a.add (chordName (c, flats));
                return a.joinIntoString (" ");
            };
            expectEquals (names (C, false), juce::String ("C Dm Em F G Am Bm7(b5) G7"));
            expectEquals (names (Am, false), juce::String ("Am Bm7(b5) C Dm Em F G"));
            expectEquals (names (AmHarm, false), juce::String ("Am Bdim7 Caug Dm E F G#dim7 E7"));
            expectEquals (names (AmMel, false), juce::String ("Am Bm Caug D E F#m7(b5) G#m7(b5) E7"));
            expectEquals (names (Ddor, false), juce::String ("Dm Em F G Am Bm7(b5) C"));
            expectEquals (names (Ephr, false), juce::String ("Em F G Am Bm7(b5) C Dm"));
            expectEquals (names (Flyd, false), juce::String ("F G Am Bm7(b5) C Dm Em"));
            expectEquals (names (Gmix, false), juce::String ("G Am Bm7(b5) C Dm Em F"));
            expectEquals (names (Bloc, false), juce::String ("Bm7(b5) C Dm Em F G Am"));
            expectEquals (names (Eb, true), juce::String ("Eb Fm Gm Ab Bb Cm Dm7(b5) Bb7"));
            expectEquals (names (Fsm, false), juce::String ("F#m G#m7(b5) A Bm C#m D E"));

            expectEquals (chordDegree (chord ("C"), C), juce::String ("I"));
            expectEquals (chordDegree (chord ("Am"), C), juce::String ("vi"));
            expectEquals (chordDegree (chord ("G7"), C), juce::String ("V7"));
            expectEquals (chordDegree (chord ("Dm7"), C), juce::String ("ii7"));
            expectEquals (chordDegree (chord ("Bm7b5"), C), "vii" + juce::String::charToString ((juce::juce_wchar) 0x00f8));
            expectEquals (chordDegree (chord ("Bb"), C), juce::String ("bVII"));
            expectEquals (chordDegree (chord ("Fm"), C), juce::String ("iv"));
            expectEquals (chordDegree (chord ("C/E"), C), juce::String ("I/E"));
            expectEquals (chordDegree (chord ("Am"), Am), juce::String ("i"));
            expectEquals (chordDegree (chord ("C"), Am), juce::String ("bIII"));
            expectEquals (chordDegree (chord ("G"), Ddor), juce::String ("IV"));
            expectEquals (chordDegree (chord ("E7"), AmHarm), juce::String ("V7"));
            expectEquals (chordDegree (chord ("G#dim7"), AmHarm), "vii" + juce::String::charToString ((juce::juce_wchar) 0x00b0) + "7");
            expectEquals (chordDegree (chord ("Gsus4"), C), juce::String ("Vsus4"));

            for (int key = 0; key < numKeys; ++key)
                for (const auto& c : keyChords (key))
                    expect (chordInKey (c, key), chordName (c, false) + " in " + keyName (key));

            expect (chordInKey (chord ("Cmaj7"), C));
            expect (chordInKey (chord ("Dm7/C"), C));
            expect (! chordInKey (chord ("Bb"), C));
            expect (! chordInKey (chord ("D"), C));
            expect (! chordInKey (chord ("C/F#"), C));
            expect (! chordInKey (chord ("E7"), Am));
            expect (chordInKey (chord ("E7"), AmHarm));
            expect (! chordInKey (chord ("D"), Am));
            expect (chordInKey (chord ("D"), Ddor + 7));   // A Dorian has F#

            // Names and key signatures (modes take their parent major's)
            expectEquals (keyName (Am), juce::String ("Am"));
            expectEquals (keyName (AmHarm), juce::String ("Am harm"));
            expectEquals (keyName (Ddor), juce::String ("D dor"));
            expectEquals (keyFullName (Am), juce::String ("A natural minor"));
            expectEquals (keyFullName (Gmix), juce::String ("G Mixolydian"));
            int sf = 99;
            bool minor = false;
            keySignatureFromIndex (Ddor, sf, minor);
            expect (sf == 0 && minor);
            keySignatureFromIndex (12 * 7 + 5, sf, minor);   // F Mixolydian: Bb major's 2 flats
            expect (sf == -2 && ! minor);
            keySignatureFromIndex (AmHarm, sf, minor);
            expect (sf == 0 && minor);

            // Pattern files and the plugin state keep the scale; a scale change moves no chord
            EditableRiff e;
            e.riff.lengthTicks = 4 * ticksPerQuarter;
            edit::setChord (e, 0, 4 * ticksPerQuarter, chord ("Dm7"));
            edit::setKey (e, Ddor);
            expectEquals (e.riff.keyIndex(), Ddor);
            edit::setKey (e, Am);   // D -> A: down 5 (the shorter way)
            expect (e.riff.chords[0].chord == chord ("Am7"));
            edit::setKey (e, AmHarm);
            expect (e.riff.chords[0].chord == chord ("Am7"));
            edit::transposeChords (e, 2);
            expectEquals (e.riff.keyIndex(), 24 + 11);   // B harmonic minor
            expect (riffFromValueTree (riffToValueTree (e.riff)) == e.riff);
            juce::MemoryOutputStream out;
            expect (writePattern (e.riff, out));
            juce::MemoryInputStream in (out.getData(), out.getDataSize(), false);
            const auto back = readPattern (in);
            expectEquals (back.riff.keyIndex(), 24 + 11);
            expectEquals (back.riff.keySharpsOrFlats, 2);
        }

        beginTest ("Strums to strings: one stroke per string, as the Tab view shows it");
        {
            const auto make = [this] (const char* chordSymbol, std::vector<Stroke> strokes)
            {
                EditableRiff e;
                e.riff.lengthTicks = 4 * ticksPerQuarter;
                e.riff.strokes = std::move (strokes);
                e.selected.assign (e.riff.strokes.size(), 0);
                if (chordSymbol != nullptr)
                    edit::setChord (e, 0, 4 * ticksPerQuarter, chord (chordSymbol));
                return e;
            };
            const auto notesAndTicks = [] (const EditableRiff& e)
            {
                juce::StringArray a;
                for (const auto& s : e.riff.strokes)
                    a.add (juce::String (s.note) + "@" + juce::String (s.tick));
                return a.joinIntoString (" ");
            };

            // C (x32010) full down: Bass I (string 5), String 4, 3, 2, 1; no Bass II (string 6 isn't played)
            auto e = make ("C", { { 0, 960, 17, 90, 1 } });
            auto r = edit::strumsToStrings (e);
            expectEquals (r.converted, 1);
            expectEquals (notesAndTicks (e), juce::String ("9@0 10@20 11@40 12@60 13@80"));
            for (const auto& s : e.riff.strokes)
                expect (s.end() == 960 && s.velocity == 90 && s.channel == 1);
            expectEquals (e.numSelected(), 5);

            // Up: high string first
            e = make ("C", { { 0, 960, 18, 90, 1 } });
            edit::strumsToStrings (e);
            expectEquals (notesAndTicks (e), juce::String ("13@0 12@20 11@40 10@60 9@80"));

            // E (022100): Bass I on 6, Bass II = B on string 5, then String 4..1
            e = make ("E", { { 0, 960, 17, 100, 1 } });
            edit::strumsToStrings (e);
            expectEquals (notesAndTicks (e), juce::String ("9@0 8@20 10@40 11@60 12@80 13@100"));

            // G (320003): Bass II is on string 4, so string 5 can't be shown: Bass I + String 4..1
            e = make ("G", { { 0, 960, 17, 100, 1 } });
            edit::strumsToStrings (e);
            expectEquals (notesAndTicks (e), juce::String ("9@0 10@20 11@40 12@60 13@80"));

            // Top down: String 4..1 only; slow: wider spread
            e = make ("C", { { 0, 960, 4, 100, 1 } });
            edit::strumsToStrings (e);
            expectEquals (notesAndTicks (e), juce::String ("10@0 11@20 12@40 13@60"));
            e = make ("C", { { 0, 960, 21, 100, 1 } });
            edit::strumsToStrings (e);
            expectEquals (notesAndTicks (e), juce::String ("9@0 10@80 11@160 12@240 13@320"));

            // A short strum: the spread shrinks so every string still starts before the end
            e = make ("C", { { 0, 50, 17, 100, 1 } });
            edit::strumsToStrings (e);
            for (const auto& s : e.riff.strokes)
                expect (s.length >= 1 && s.end() == 50);

            // Left alone: muted, slide and string strokes; strums without a chord are counted
            e = make ("C", { { 0, 480, 19, 100, 1 }, { 480, 480, 16, 100, 1 }, { 960, 480, 13, 100, 1 } });
            r = edit::strumsToStrings (e);
            expectEquals (r.converted, 0);
            expectEquals ((int) e.riff.strokes.size(), 3);
            e = make (nullptr, { { 0, 480, 17, 100, 1 } });
            r = edit::strumsToStrings (e);
            expect (r.converted == 0 && r.withoutChord == 1 && e.riff.strokes.size() == 1);

            // Only the selection when there is one; chord position followed (E pos III: x76457, bass on 5)
            e = make ("C", { { 0, 480, 17, 100, 1 }, { 960, 480, 17, 100, 1 } });
            e.selected = { 0, 1 };
            r = edit::strumsToStrings (e);
            expectEquals (r.converted, 1);
            expectEquals (notesAndTicks (e), juce::String ("17@0 9@960 10@980 11@1000 12@1020 13@1040"));
            e = make ("E", { { 0, 960, 17, 100, 1 } });
            e.riff.chordPosition = 3;
            edit::strumsToStrings (e);
            expectEquals (notesAndTicks (e), juce::String ("9@0 10@20 11@40 12@60 13@80"));
        }
    }
};

static ChordTests chordTests;
