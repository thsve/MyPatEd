#pragma once

#include "model/StrokeMap.h"
#include "ui/PatLookAndFeel.h"

// Colour of a stroke group in the grid (close to RealGuitar's own pattern view)
inline juce::Colour colourForStroke (rgpe::StrokeGroup group)
{
    using G = rgpe::StrokeGroup;

    switch (group)
    {
        case G::full:     return palette::strokeFull;
        case G::slide:    return palette::strokeFull.darker (0.25f);
        case G::muted:    return palette::strokeMuted;
        case G::mutedTop: return palette::strokeMuted.darker (0.25f);
        case G::slow:     return palette::strokeSlow;
        case G::top:      return palette::strokeTop;
        case G::topSlide: return palette::strokeTop.darker (0.25f);
        case G::string:   return palette::strokeString;
        case G::bass:     return palette::strokeBass;
    }

    return palette::text;
}
