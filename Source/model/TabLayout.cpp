#include "model/TabLayout.h"

namespace rgpe
{
    StrokeTab tabFor (const Stroke& s, const GuitarVoicing* v)
    {
        StrokeTab t;
        t.hasChord = v != nullptr;

        const auto* info = findStroke (s.note);
        if (info == nullptr)
            return t;

        t.direction = info->direction;
        t.semitonesLower = info->semitonesLower;

        auto fretOn = [v] (int string) { return v != nullptr ? v->fret[(size_t) string - 1] : -1; };

        switch (info->group)
        {
            case StrokeGroup::string:
            {
                const int string = info->stringNumber;
                t.marks.push_back ({ string, fretOn (string), false });
                return t;
            }

            case StrokeGroup::bass:
            {
                const bool first = s.note == 9;
                if (v != nullptr)
                    t.marks.push_back ({ first ? v->bass1String : v->bass2String, first ? v->bass1Fret : v->bass2Fret, false });
                else
                    t.marks.push_back ({ first ? 6 : 5, -1, false });   // no chord: the usual bass strings
                return t;
            }

            default:
                break;
        }

        // Strums: the whole chord, or the top strings only (bass strings left out)
        t.strum = true;
        t.slow = info->group == StrokeGroup::slow;
        const bool top = info->group == StrokeGroup::top || info->group == StrokeGroup::mutedTop || info->group == StrokeGroup::topSlide;
        const bool muted = info->group == StrokeGroup::muted || info->group == StrokeGroup::mutedTop;

        const int lowest = v != nullptr ? v->bass1String : 6;
        const int last = top ? juce::jmin (4, lowest - 1) : lowest;

        for (int string = 1; string <= last; ++string)
        {
            int fret = fretOn (string);

            if (v != nullptr && fret < 0)
                continue;   // a string the chord doesn't use

            if (fret >= 0 && t.semitonesLower > 0)
                fret = juce::jmax (0, fret - t.semitonesLower);

            t.marks.push_back ({ string, fret, muted });
        }

        return t;
    }
}
