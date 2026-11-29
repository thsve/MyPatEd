#include <juce_core/juce_core.h>

#include "model/TabLayout.h"

using namespace rgpe;

namespace
{
    std::vector<std::pair<int, int>> marks (int note, const char* chord)
    {
        GuitarVoicing v;
        const GuitarVoicing* vp = nullptr;
        if (chord != nullptr)
        {
            v = guitarVoicing (*parseChord (chord));
            vp = &v;
        }

        std::vector<std::pair<int, int>> r;
        for (const auto& m : tabFor ({ 0, 480, note, 100, 1 }, vp).marks)
            r.emplace_back (m.string, m.fret);
        return r;
    }

    using Marks = std::vector<std::pair<int, int>>;
}

class TabLayoutTests final : public juce::UnitTest
{
public:
    TabLayoutTests() : juce::UnitTest ("Tab view layout", "MyPatEd") {}

    void runTest() override
    {
        beginTest ("String and bass strokes: one string, the voicing's fret (C = x32010)");
        {
            expect (marks (13, "C") == Marks { { 1, 0 } });   // String 1: open e
            expect (marks (12, "C") == Marks { { 2, 1 } });   // String 2: C
            expect (marks (10, "C") == Marks { { 4, 2 } });   // String 4: E
            expect (marks (9, "C") == Marks { { 5, 3 } });    // Bass I: C on string 5
            expect (marks (8, "C") == Marks { { 6, 3 } });    // Bass II: G on string 6
            expect (marks (9, "G") == Marks { { 6, 3 } });    // Bass I of G is on string 6
        }

        beginTest ("Strums: the whole chord; top strums only the top strings");
        {
            expect (marks (17, "C") == Marks { { 1, 0 }, { 2, 1 }, { 3, 0 }, { 4, 2 }, { 5, 3 } });
            expect (marks (17, "D") == Marks { { 1, 2 }, { 2, 3 }, { 3, 2 }, { 4, 0 } });   // xx0232
            expect (marks (4, "C") == Marks { { 1, 0 }, { 2, 1 }, { 3, 0 }, { 4, 2 } });
            expect (marks (4, "D") == Marks { { 1, 2 }, { 2, 3 }, { 3, 2 } });              // bass on 4: top = 3 strings

            const auto t = tabFor ({ 0, 480, 18, 100, 1 }, nullptr);
            expect (t.strum && t.direction == StrokeDirection::up);
        }

        beginTest ("Muted, slow and the 'semitones lower' slides");
        {
            const auto v = guitarVoicing (*parseChord ("E"));
            const auto muted = tabFor ({ 0, 480, 19, 100, 1 }, &v);
            expect (muted.strum && ! muted.marks.empty());
            for (const auto& m : muted.marks)
                expect (m.muted);

            expect (tabFor ({ 0, 480, 21, 100, 1 }, &v).slow);

            // Full downstrum 2 semitones lower on F (133211): every fret 2 lower, not below 0
            const auto f = guitarVoicing (*parseChord ("F"));
            const auto slide = tabFor ({ 0, 480, 15, 100, 1 }, &f);
            expectEquals (slide.semitonesLower, 2);
            for (const auto& m : slide.marks)
                expect (m.fret == juce::jmax (0, f.fret[(size_t) m.string - 1] - 2));
        }

        beginTest ("Without a chord: the strokes' strings, no frets");
        {
            expect (marks (11, nullptr) == Marks { { 3, -1 } });
            expect (marks (9, nullptr) == Marks { { 6, -1 } });
            expect (marks (8, nullptr) == Marks { { 5, -1 } });
            expectEquals ((int) marks (17, nullptr).size(), 6);
            expectEquals ((int) marks (5, nullptr).size(), 4);
            expect (! tabFor ({ 0, 480, 17, 100, 1 }, nullptr).hasChord);
        }
    }
};

static TabLayoutTests tabLayoutTests;
