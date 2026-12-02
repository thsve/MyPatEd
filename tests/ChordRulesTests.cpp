#include <juce_core/juce_core.h>

#include "model/ChordRules.h"

using namespace rgpe;

class ChordRulesTests final : public juce::UnitTest
{
public:
    ChordRulesTests() : juce::UnitTest ("Chord rules", "MyPatEd") {}

    Chord chord (const char* s) { return *parseChord (s); }
    std::array<int, 6> shape (const char* s) { return *parseShape (s); }

    void runTest() override
    {
        beginTest ("Shapes: compact, spaced, two-digit frets; string 6 first in, string 1 first out");
        {
            expect (shape ("x32010") == std::array<int, 6> { 0, 1, 0, 2, 3, -1 });
            expect (shape ("x 12 11 9 10 x") == std::array<int, 6> { -1, 10, 9, 11, 12, -1 });
            expect (shape ("x(10)9787") == std::array<int, 6> { 7, 8, 7, 9, 10, -1 });
            expect (shape ("5-7-7-6-5-5") == std::array<int, 6> { 5, 5, 6, 7, 7, 5 });
            expect (shape ("X32010") == shape ("x32010"));
            expect (! parseShape ("x3201").has_value());
            expect (! parseShape ("x 3 2 0 1").has_value());
            expect (! parseShape ("x32a10").has_value());
            expect (! parseShape ("x 30 2 0 1 0").has_value());   // past fret 24
            expectEquals (shapeText (shape ("x(10)9787")), juce::String ("x 10 9 7 8 7"));
        }

        beginTest ("Fingering checks: valid voicings, the Chord Map's omissions, wrong notes");
        {
            auto c = checkFingering (chord ("C"), 1, shape ("x32010"));
            expect (c.ok && c.problems.isEmpty() && c.remarks.isEmpty());
            expectEquals (c.soundsLike, juce::String ("C"));

            c = checkFingering (chord ("C"), 1, shape ("x355xx"));          // C5: no 3rd, allowed for major
            expect (c.ok);
            expect (c.remarks[0].contains ("3rd"));

            c = checkFingering (chord ("D"), 2, shape ("xx5558"));          // the "D" fingered as C
            expect (! c.ok);
            expect (c.problems.joinIntoString (" ").contains ("C isn't in D"));
            expectEquals (c.soundsLike, juce::String ("C/G"));             // G is its lowest note

            c = checkFingering (chord ("Cmaj7"), 1, shape ("x3x4xx"));     // only C and B: allowed (V+III)
            expect (c.ok);
            c = checkFingering (chord ("C7"), 1, shape ("x3x3xx"));        // C and Bb only: 7 may lose III+V
            expect (c.ok);
            c = checkFingering (chord ("C7"), 1, shape ("x3233x"));        // C E Bb D: the D makes it C9
            expect (! c.ok);
            expectEquals (c.soundsLike, juce::String ("C9"));
            c = checkFingering (chord ("Cm7"), 1, shape ("x3x343"));       // C Bb Eb G: fine
            expect (c.ok);
            c = checkFingering (chord ("C7"), 1, shape ("x32310"));        // the usual C7 has no 5th: allowed
            expect (c.ok && c.remarks.joinIntoString (" ").contains ("5th"));
            c = checkFingering (chord ("Cm"), 1, shape ("x355xx"));        // C G C: the minor 3rd is required
            expect (! c.ok && c.problems[0].contains ("3rd"));

            c = checkFingering (chord ("Cdim7"), 1, shape ("x3424x"));     // C Gb A Eb: complete
            expect (c.ok);

            c = checkFingering (chord ("D/F#"), 1, shape ("2x0232"));
            expect (c.ok);
            c = checkFingering (chord ("D/F#"), 1, shape ("xx0232"));
            expect (! c.ok && c.problems[0].contains ("bass F#"));

            c = checkFingering (chord ("G"), 1, shape ("xx0003"));         // lowest note D: an inversion
            expect (c.ok && c.remarks.joinIntoString (" ").contains ("inversion"));

            c = checkFingering (chord ("D"), 2, shape ("xx777(10)"));      // top note D4 is above position II
            expect (c.ok && c.remarks.joinIntoString (" ").contains ("Top note"));
            c = checkFingering (chord ("E"), 2, shape ("779997"));         // top B3: inside position II
            expect (c.ok && ! c.remarks.joinIntoString (" ").contains ("Top note"));

            c = checkFingering (chord ("C"), 1, shape ("xxxxxx"));
            expect (! c.ok);

            c = checkFingering (chord ("A"), 1, shape ("5x7x9x"));         // stretch
            expect (c.remarks.joinIntoString (" ").contains ("stretch"));
        }

        beginTest ("Degree labels and the notes still needed");
        {
            expectEquals (degreeLabel (chord ("C"), 0), juce::String ("R"));
            expectEquals (degreeLabel (chord ("C"), 4), juce::String ("3"));
            expectEquals (degreeLabel (chord ("Cm7"), 3), juce::String ("b3"));
            expectEquals (degreeLabel (chord ("Cm7"), 10), juce::String ("b7"));
            expectEquals (degreeLabel (chord ("C7(#9)"), 3), juce::String ("#9"));
            expectEquals (degreeLabel (chord ("Cdim7"), 9), juce::String ("bb7"));
            expectEquals (degreeLabel (chord ("C6"), 9), juce::String ("6"));
            expectEquals (degreeLabel (chord ("D/F#"), 6), juce::String ("3"));
            expectEquals (degreeLabel (chord ("C/D"), 2), juce::String ("B"));
            expect (degreeLabel (chord ("C"), 1).isEmpty());

            auto c = checkFingering (chord ("Cm"), 1, shape ("x355xx"));   // no 3rd: Eb needed
            expect (c.missingRequired == std::vector<int> { 3 });
            c = checkFingering (chord ("C"), 1, shape ("x355xx"));         // C5 as C: allowed, nothing needed
            expect (c.missingRequired.empty());
            c = checkFingering (chord ("C/D"), 1, shape ("x32010"));       // the slash bass is missing
            expect (c.missingRequired == std::vector<int> { 2 });
        }

        beginTest ("What the notes form");
        {
            expectEquals (chordName (*recogniseChord (shape ("x02210")), false), juce::String ("Am"));
            expectEquals (chordName (*recogniseChord (shape ("320001")), false), juce::String ("G7"));
            expectEquals (chordName (*recogniseChord (shape ("2x0232")), false), juce::String ("D/F#"));
            expectEquals (chordName (*recogniseChord (shape ("x355xx")), false), juce::String ("C"));   // a power chord as C
            expect (! recogniseChord (shape ("xxxx1x")).has_value());
        }

        beginTest ("Import from text: the A major I vi IV V chart, positions, errors");
        {
            const auto r = parseChordList ("# A major - I vi IV V\n"
                                           "A pos1 5 7 7 6 5 5\n"
                                           "F#m pos1 xx4675\n"
                                           "D pos 2 x x 7 7 7 10\n"
                                           "E 3 x x 9 9 9 12\n"
                                           "\n"
                                           "F#m posIII 9 9 11 11 10 9\n"
                                           "Q pos1 x32010\n"
                                           "C pos7 x32010\n"
                                           "C x3201\n");
            logMessage (r.errors.joinIntoString (" | "));
            expectEquals ((int) r.chords.size(), 5, r.errors.joinIntoString (" | "));
            expectEquals (r.errors.size(), 3);
            if (r.chords.size() != 5)
                return;
            expect (r.errors[0].startsWith ("line 8"));
            expect (r.chords[0].chord == chord ("A") && r.chords[0].position == 1 && r.chords[0].fret[0] == 5);
            expect (r.chords[2].position == 2 && r.chords[2].fret[0] == 10);
            expect (r.chords[3].position == 3 && r.chords[3].fret[0] == 12);
            expect (r.chords[4].position == 3 && r.chords[4].realGuitarType == 36);
            for (const auto& u : r.chords)
                expect (checkFingering (u.chord, u.position, u.fret).ok, chordName (u.chord, false));
        }
    }
};

static ChordRulesTests chordRulesTests;
