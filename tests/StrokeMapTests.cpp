#include <juce_core/juce_core.h>

#include <set>

#include "model/StrokeMap.h"

using namespace rgpe;

class StrokeMapTests final : public juce::UnitTest
{
public:
    StrokeMapTests() : juce::UnitTest ("Stroke Map", "MyPatEd") {}

    void runTest() override
    {
        beginTest ("All 22 stroke notes, each once");
        {
            std::set<int> notes;
            for (const auto& s : strokesInRowOrder())
                notes.insert (s.note);

            expectEquals ((int) notes.size(), numStrokes);
            expectEquals (*notes.begin(), 1);
            expectEquals (*notes.rbegin(), 22);

            for (int n = 0; n <= 127; ++n)
                expect ((findStroke (n) != nullptr) == isStrokeNote (n), "note " + juce::String (n));
        }

        beginTest ("Manual names for key notes");
        {
            expectEquals (juce::String (findStroke (17)->name), juce::String ("Full Downstrum"));
            expectEquals (juce::String (findStroke (18)->name), juce::String ("Full Upstrum"));
            expectEquals (juce::String (findStroke (9)->name),  juce::String ("Bass I"));
            expectEquals (juce::String (findStroke (8)->name),  juce::String ("Bass II"));
            expectEquals (findStroke (13)->stringNumber, 1);
            expectEquals (findStroke (10)->stringNumber, 4);
            expectEquals (findStroke (14)->semitonesLower, 3);
            expectEquals (findStroke (3)->semitonesLower, 1);
            expect (findStroke (21)->group == StrokeGroup::slow && findStroke (21)->direction == StrokeDirection::down);
            expect (findStroke (7)->group == StrokeGroup::mutedTop && findStroke (7)->direction == StrokeDirection::up);
        }

        beginTest ("Rows: 14 normal, 22 with more rows; Bass I at the bottom");
        {
            expectEquals (numRows (false), 14);
            expectEquals (numRows (true), 22);
            expectEquals (rowForNote (9, false), 13);
            expectEquals (rowForNote (9, true), 21);
            expectEquals (rowForNote (22, false), 0);
            expectEquals (rowForNote (16, false), -1);   // rare row hidden
            expectEquals (rowForNote (16, true), 6);
            expectEquals (rowForNote (60, true), -1);    // not a stroke

            // Hidden rows leave no gaps
            std::set<int> rows;
            for (const auto& s : strokesInRowOrder())
                if (! s.rareRow)
                    rows.insert (rowForNote (s.note, false));

            expectEquals ((int) rows.size(), 14);
            expectEquals (*rows.rbegin(), 13);
        }

        beginTest ("Note names (middle C = C3 like RealGuitar, or C4)");
        {
            expectEquals (juce::String (noteName (1)),  juce::String ("C#-2"));
            expectEquals (juce::String (noteName (22)), juce::String ("A#-1"));
            expectEquals (juce::String (noteName (40)), juce::String ("E1"));    // low E string, Main zone start
            expectEquals (juce::String (noteName (mainZoneLowest)), juce::String ("E1"));
            expectEquals (juce::String (noteName (mainZoneHighest)), juce::String ("B4"));   // Main zone end
            expectEquals (juce::String (noteName (60)), juce::String ("C3"));
            expectEquals (juce::String (noteName (60, 4)), juce::String ("C4"));
            expectEquals (juce::String (noteName (0)), juce::String ("C-2"));
            expect (noteName (-1).empty() && noteName (128).empty());
        }
    }
};

static StrokeMapTests strokeMapTests;
