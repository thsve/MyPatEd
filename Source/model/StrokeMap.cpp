#include "model/StrokeMap.h"

namespace rgpe
{
    namespace
    {
        using G = StrokeGroup;
        using D = StrokeDirection;

        // Grid order: slow, muted and full strums (with the slide strums under Full down), then top
        // strums, then strings 1..4 and the two basses at the bottom, like a tab with low strings low.
        constexpr std::array<StrokeInfo, numStrokes> table {{
            { 22, "Slow Upstrum",                        "Slow \xe2\x86\x91",     G::slow,     D::up,   0, 0, false },
            { 21, "Slow Downstrum",                      "Slow \xe2\x86\x93",     G::slow,     D::down, 0, 0, false },
            { 20, "Muted Upstrum",                       "Muted \xe2\x86\x91",    G::muted,    D::up,   0, 0, false },
            { 19, "Muted Downstrum",                     "Muted \xe2\x86\x93",    G::muted,    D::down, 0, 0, false },
            { 18, "Full Upstrum",                        "Full \xe2\x86\x91",     G::full,     D::up,   0, 0, false },
            { 17, "Full Downstrum",                      "Full \xe2\x86\x93",     G::full,     D::down, 0, 0, false },
            { 16, "Full Downstrum 1 semi-tone lower",    "Full \xe2\x86\x93 -1",  G::slide,    D::down, 1, 0, true  },
            { 15, "Full Downstrum 2 semi-tones lower",   "Full \xe2\x86\x93 -2",  G::slide,    D::down, 2, 0, true  },
            { 14, "Full Downstrum 3 semi-tones lower",   "Full \xe2\x86\x93 -3",  G::slide,    D::down, 3, 0, true  },
            {  7, "Muted Top Upstrum",                   "M.Top \xe2\x86\x91",    G::mutedTop, D::up,   0, 0, true  },
            {  6, "Muted Top Downstrum",                 "M.Top \xe2\x86\x93",    G::mutedTop, D::down, 0, 0, true  },
            {  5, "Top Upstrum",                         "Top \xe2\x86\x91",      G::top,      D::up,   0, 0, false },
            {  4, "Top Downstrum",                       "Top \xe2\x86\x93",      G::top,      D::down, 0, 0, false },
            {  3, "Top Downstrum 1 semi-tone lower",     "Top \xe2\x86\x93 -1",   G::topSlide, D::down, 1, 0, true  },
            {  2, "Top Downstrum 2 semi-tones lower",    "Top \xe2\x86\x93 -2",   G::topSlide, D::down, 2, 0, true  },
            {  1, "Top Downstrum 3 semi-tones lower",    "Top \xe2\x86\x93 -3",   G::topSlide, D::down, 3, 0, true  },
            { 13, "1st string",                          "String 1",              G::string,   D::none, 0, 1, false },
            { 12, "2nd string",                          "String 2",              G::string,   D::none, 0, 2, false },
            { 11, "3rd string",                          "String 3",              G::string,   D::none, 0, 3, false },
            { 10, "4th string",                          "String 4",              G::string,   D::none, 0, 4, false },
            {  8, "Bass II",                             "Bass II",               G::bass,     D::none, 0, 0, false },
            {  9, "Bass I",                              "Bass I",                G::bass,     D::none, 0, 0, false },
        }};
    }

    const std::array<StrokeInfo, numStrokes>& strokesInRowOrder() noexcept
    {
        return table;
    }

    const StrokeInfo* findStroke (int midiNote) noexcept
    {
        for (const auto& s : table)
            if (s.note == midiNote)
                return &s;

        return nullptr;
    }

    int rowForNote (int midiNote, bool showRareRows) noexcept
    {
        int row = 0;

        for (const auto& s : table)
        {
            if (s.rareRow && ! showRareRows)
            {
                if (s.note == midiNote)
                    return -1;

                continue;
            }

            if (s.note == midiNote)
                return row;

            ++row;
        }

        return -1;
    }

    int numRows (bool showRareRows) noexcept
    {
        int n = 0;

        for (const auto& s : table)
            if (showRareRows || ! s.rareRow)
                ++n;

        return n;
    }

    std::string noteName (int midiNote, int middleCOctave)
    {
        static const char* const names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

        if (midiNote < 0 || midiNote > 127)
            return {};

        const int octave = midiNote / 12 - (5 - middleCOctave);
        return std::string (names[midiNote % 12]) + std::to_string (octave);
    }
}
