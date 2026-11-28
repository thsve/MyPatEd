#include "model/TimeFormat.h"

namespace rgpe::timefmt
{
    namespace
    {
        constexpr int sixteenth = ticksPerQuarter / 4;

        int beatTicks (const Riff& r)
        {
            return ticksPerQuarter * 4 / juce::jmax (1, r.timeSigDenominator);
        }

        struct NamedLength { int ticks; const char* name; };

        // Whole to 1/32, each plain, dotted and triplet
        const NamedLength namedLengths[] = {
            { 7680, "1/1" },  { 11520, "1/1." }, { 5120, "1/2T" },
            { 3840, "1/2" },  { 5760, "1/2." },  { 2560, "1/4T" },
            { 1920, "1/4" },  { 2880, "1/4." },  { 1280, "1/8T" },
            { 960,  "1/8" },  { 1440, "1/8." },  { 640,  "1/16T" },
            { 480,  "1/16" }, { 720,  "1/16." }, { 320,  "1/32T" },
            { 240,  "1/32" }, { 360,  "1/32." },
        };
    }

    juce::String position (int tick, const Riff& r)
    {
        tick = juce::jmax (0, tick);
        const int bar = r.barLengthTicks(), beat = beatTicks (r);
        const int inBar = tick % bar, inBeat = inBar % beat;
        const int rest = inBeat % sixteenth;

        juce::String s;
        s << (tick / bar + 1) << "." << (inBar / beat + 1) << "." << (inBeat / sixteenth + 1);
        if (rest != 0)
            s << "+" << rest;
        return s;
    }

    std::optional<int> parsePosition (const juce::String& text, const Riff& r)
    {
        auto t = text.trim();
        if (t.isEmpty())
            return std::nullopt;

        int rest = 0;
        if (t.containsChar ('+'))
        {
            rest = t.fromFirstOccurrenceOf ("+", false, false).trim().getIntValue();
            t = t.upToFirstOccurrenceOf ("+", false, false);
        }

        juce::StringArray parts;
        parts.addTokens (t, ".:", {});
        parts.removeEmptyStrings();

        if (parts.isEmpty() || parts.size() > 3)
            return std::nullopt;

        for (const auto& p : parts)
            if (! p.trim().containsOnly ("0123456789"))
                return std::nullopt;

        const int bar = juce::jmax (1, parts[0].getIntValue());
        const int beat = parts.size() > 1 ? juce::jmax (1, parts[1].getIntValue()) : 1;
        const int six = parts.size() > 2 ? juce::jmax (1, parts[2].getIntValue()) : 1;

        return (bar - 1) * r.barLengthTicks() + (beat - 1) * beatTicks (r) + (six - 1) * sixteenth + juce::jmax (0, rest);
    }

    juce::String length (int ticks)
    {
        for (const auto& n : namedLengths)
            if (n.ticks == ticks)
                return n.name;

        if (ticks > 0 && ticks % sixteenth == 0)
            return juce::String (ticks / sixteenth) + "/16";

        return juce::String (ticks) + " t";
    }

    std::optional<int> parseLength (const juce::String& text)
    {
        const auto t = text.trim().removeCharacters (" ").toUpperCase();
        if (t.isEmpty())
            return std::nullopt;

        for (const auto& n : namedLengths)
            if (t == juce::String (n.name).toUpperCase())
                return n.ticks;

        if (t.containsChar ('/'))
        {
            const int num = t.upToFirstOccurrenceOf ("/", false, false).getIntValue();
            const int den = t.fromFirstOccurrenceOf ("/", false, false).getIntValue();

            if (num > 0 && den > 0 && (ticksPerQuarter * 4) % den == 0)
                return num * ticksPerQuarter * 4 / den;

            return std::nullopt;
        }

        const auto digits = t.endsWith ("T") ? t.dropLastCharacters (1) : t;
        if (digits.containsOnly ("0123456789") && digits.getIntValue() > 0)
            return digits.getIntValue();

        return std::nullopt;
    }
}
