#include "model/ChordRules.h"
#include "model/StrokeMap.h"

#include <set>

namespace rgpe
{
    namespace
    {
        enum Degree { root, second, third, fourth, fifth, sixth, seventh, ninth, eleventh, thirteenth };

        Degree degreeOf (int interval, bool dim7)
        {
            switch (interval)
            {
                case 0:  return root;
                case 2:  return second;
                case 3:
                case 4:  return third;
                case 5:  return fourth;
                case 6:
                case 7:
                case 8:  return fifth;
                case 9:  return dim7 ? seventh : sixth;   // dim7's bb7
                case 10:
                case 11: return seventh;
                case 17: return eleventh;
                case 21: return thirteenth;
                default: return ninth;                    // 13, 14, 15: b9, 9, #9
            }
        }

        const char* degreeName (Degree d)
        {
            static const char* const names[] = { "root", "2nd", "3rd", "4th", "5th", "6th", "7th", "9th", "11th", "13th" };
            return names[d];
        }

        // The Chord Map's "can be omitted" column: the degree sets RealGuitar lets a chord do without
        std::vector<std::set<Degree>> omittable (const juce::String& suffix)
        {
            if (suffix == "")         return { { fifth }, { third } };
            if (suffix == "6/9")      return { { fifth } };
            if (suffix == "maj7")     return { { fifth }, { fifth, third } };
            if (suffix == "maj9")     return { { fifth } };
            if (suffix == "m")        return { { fifth } };
            if (suffix == "m7")       return { { fifth } };
            if (suffix == "m(maj7)")  return { { fifth } };
            if (suffix == "m7(b5)")   return { { third } };
            if (suffix == "m9")       return { { fifth } };
            if (suffix == "m7(11)")   return { { seventh }, { fifth } };
            if (suffix == "7")        return { { fifth }, { third, fifth } };
            if (suffix == "9")        return { { fifth } };
            if (suffix == "9sus4")    return { { fifth } };
            if (suffix == "7(b9)")    return { { fifth } };
            if (suffix == "7(#9)")    return { { fifth } };
            if (suffix == "7(add13)") return { { fifth } };
            if (suffix == "dim7")     return { { third }, { seventh }, { third, seventh } };
            return {};
        }

        struct Played
        {
            std::array<bool, 12> pc {};
            int count = 0;
            int lowest = -1, highest = -1;   // MIDI pitch
        };

        Played playedNotes (const std::array<int, 6>& fret)
        {
            Played p;
            for (int s = 1; s <= 6; ++s)
            {
                const int f = fret[(size_t) s - 1];
                if (f < 0)
                    continue;
                const int pitch = GuitarVoicing::openStringPitch (s) + f;
                if (! p.pc[(size_t) (pitch % 12)])
                    ++p.count;
                p.pc[(size_t) (pitch % 12)] = true;
                p.lowest = p.lowest < 0 ? pitch : juce::jmin (p.lowest, pitch);
                p.highest = juce::jmax (p.highest, pitch);
            }
            return p;
        }

        // Missing degrees of a type on a root, or nullopt when a played note isn't in it
        std::optional<std::set<Degree>> missingDegrees (const Played& p, int rootPc, const ChordType& type, bool dim7)
        {
            std::array<bool, 12> in {};
            for (int iv : type.intervals)
                in[(size_t) ((rootPc + iv) % 12)] = true;
            for (int pc = 0; pc < 12; ++pc)
                if (p.pc[(size_t) pc] && ! in[(size_t) pc])
                    return std::nullopt;

            std::set<Degree> missing;
            for (int iv : type.intervals)
                if (! p.pc[(size_t) ((rootPc + iv) % 12)])
                    missing.insert (degreeOf (iv, dim7));
            return missing;
        }

        bool allowedOmission (const std::set<Degree>& missing, const juce::String& suffix)
        {
            if (missing.empty())
                return true;
            for (const auto& set : omittable (suffix))
                if (set == missing)
                    return true;
            return false;
        }

        const int topNoteRange[5][2] = { { 0, 0 }, { 64, 68 }, { 67, 71 }, { 70, 74 }, { 73, 77 } };
    }

    //==========================================================================
    std::optional<Chord> recogniseChord (const std::array<int, 6>& fret)
    {
        const auto p = playedNotes (fret);
        if (p.count < 2)
            return std::nullopt;

        const int bassPc = p.lowest % 12;
        const auto& types = chordTypes();

        // Exact notes first, then with omitted degrees; a root on the bass first
        for (int pass = 0; pass < 2; ++pass)
            for (int bassFirst = 1; bassFirst >= 0; --bassFirst)
                for (int r = 0; r < 12; ++r)
                {
                    if (! p.pc[(size_t) r] || (bassFirst == 1) != (r == bassPc))
                        continue;
                    for (int t = 0; t < (int) types.size(); ++t)
                    {
                        const juce::String suffix (types[(size_t) t].suffix);
                        const auto missing = missingDegrees (p, r, types[(size_t) t], suffix == "dim7");
                        if (! missing.has_value() || missing->count (root) > 0)
                            continue;
                        if (pass == 0 ? ! missing->empty() : ! allowedOmission (*missing, suffix))
                            continue;
                        return Chord { r, t, r == bassPc ? -1 : bassPc };
                    }
                }
        return std::nullopt;
    }

    FingeringCheck checkFingering (const Chord& chord, int position, const std::array<int, 6>& fret)
    {
        FingeringCheck check;
        const auto p = playedNotes (fret);

        if (p.count == 0)
        {
            check.problems.add ("No string is played.");
            return check;
        }

        const auto& types = chordTypes();
        const auto& type = types[(size_t) juce::jlimit (0, (int) types.size() - 1, chord.type)];
        const juce::String suffix (type.suffix);
        const bool dim7 = suffix == "dim7";
        const auto name = chordName (chord, false);

        // Notes that don't belong (a slash bass belongs)
        std::array<bool, 12> in {};
        for (int iv : type.intervals)
            in[(size_t) ((chord.root + iv) % 12)] = true;
        if (chord.bass >= 0)
            in[(size_t) chord.bass] = true;
        for (int pc = 0; pc < 12; ++pc)
            if (p.pc[(size_t) pc] && ! in[(size_t) pc])
                check.problems.add (pitchClassName (pc, false) + " isn't in " + name + ".");

        // Degrees that are missing: allowed only as the Chord Map lists them
        std::set<Degree> missing;
        juce::StringArray missingNames;
        for (int iv : type.intervals)
            if (! p.pc[(size_t) ((chord.root + iv) % 12)])
            {
                missing.insert (degreeOf (iv, dim7));
                missingNames.add (juce::String (degreeName (degreeOf (iv, dim7))) + " (" + pitchClassName ((chord.root + iv) % 12, false) + ")");
            }

        if (missing.count (root) > 0)
        {
            check.problems.add ("The root " + pitchClassName (chord.root, false) + " isn't played.");
            check.missingRequired.push_back (chord.root);
        }
        else if (! missing.empty())
        {
            if (allowedOmission (missing, suffix))
                check.remarks.add ("Without the " + missingNames.joinIntoString (" and ") + ": the Chord Map allows that for " + name + ".");
            else
            {
                check.problems.add ("Missing the " + missingNames.joinIntoString (" and ") + ".");
                for (int iv : type.intervals)
                    if (! p.pc[(size_t) ((chord.root + iv) % 12)])
                        check.missingRequired.push_back ((chord.root + iv) % 12);
            }
        }
        if (chord.bass >= 0 && ! p.pc[(size_t) chord.bass])
            check.missingRequired.push_back (chord.bass);

        // The lowest note: a slash chord's bass, else RealGuitar takes it as Bass I anyway
        const int lowestPc = p.lowest % 12;
        if (chord.bass >= 0 && lowestPc != chord.bass)
            check.problems.add ("The lowest note should be the bass " + pitchClassName (chord.bass, false) + ".");
        else if (chord.bass < 0 && lowestPc != chord.root)
            check.remarks.add ("Lowest note " + pitchClassName (lowestPc, false) + ": an inversion (RealGuitar plays it as Bass I).");

        // Where the position usually is, and the stretch
        position = juce::jlimit (1, 4, position);
        const auto [lo, hi] = topNoteRange[position];
        if (p.highest < lo || p.highest > hi)
            check.remarks.add ("Top note " + juce::String (noteName (p.highest)) + ": position " + chordPositionName (position)
                               + " is usually " + juce::String (noteName (lo)) + "-" + juce::String (noteName (hi)) + ".");

        int minFret = 99, maxFret = -1;
        for (int f : fret)
            if (f > 0)
            {
                minFret = juce::jmin (minFret, f);
                maxFret = juce::jmax (maxFret, f);
            }
        if (maxFret > 0 && maxFret - minFret >= 4)
            check.remarks.add ("A stretch over " + juce::String (maxFret - minFret + 1) + " frets.");

        if (const auto heard = recogniseChord (fret))
            check.soundsLike = chordName (*heard, false);

        check.ok = check.problems.isEmpty();
        return check;
    }

    juce::String degreeLabel (const Chord& chord, int pitchClass)
    {
        const auto& types = chordTypes();
        if (chord.type < 0 || chord.type >= (int) types.size())
            return {};

        const juce::String suffix (types[(size_t) chord.type].suffix);
        const int pc = ((pitchClass % 12) + 12) % 12;
        for (int iv : types[(size_t) chord.type].intervals)
        {
            if ((chord.root + iv) % 12 != pc)
                continue;
            switch (iv)
            {
                case 0:  return "R";
                case 2:  return "2";
                case 3:  return "b3";
                case 4:  return "3";
                case 5:  return "4";
                case 6:  return "b5";
                case 7:  return "5";
                case 8:  return "#5";
                case 9:  return suffix == "dim7" ? "bb7" : "6";
                case 10: return "b7";
                case 11: return "7";
                case 13: return "b9";
                case 14: return "9";
                case 15: return "#9";
                case 17: return "11";
                case 21: return "13";
                default: return juce::String (iv);
            }
        }
        return chord.bass == pc ? juce::String ("B") : juce::String();
    }

    //==========================================================================
    std::optional<std::array<int, 6>> parseShape (const juce::String& textIn)
    {
        const auto text = textIn.trim();
        std::vector<int> frets;   // string 6 first

        auto token = [] (const juce::String& t) -> std::optional<int>
        {
            if (t.equalsIgnoreCase ("x"))
                return -1;
            if (t.isNotEmpty() && t.containsOnly ("0123456789") && t.getIntValue() <= 24)
                return t.getIntValue();
            return std::nullopt;
        };

        juce::StringArray parts;
        parts.addTokens (text, " -,\t", {});
        parts.removeEmptyStrings();

        if (parts.size() == 6)
        {
            for (const auto& t : parts)
                if (const auto f = token (t))
                    frets.push_back (*f);
                else
                    return std::nullopt;
        }
        else if (parts.size() == 1)
        {
            // Compact: one character per string, (10) for two digits
            const auto s = parts[0];
            for (int i = 0; i < s.length(); ++i)
            {
                const auto c = s[i];
                if (c == 'x' || c == 'X')
                    frets.push_back (-1);
                else if (c >= '0' && c <= '9')
                    frets.push_back (c - '0');
                else if (c == '(')
                {
                    const int close = s.indexOfChar (i, ')');
                    const auto f = close > i ? token (s.substring (i + 1, close)) : std::nullopt;
                    if (! f.has_value() || *f < 0)
                        return std::nullopt;
                    frets.push_back (*f);
                    i = close;
                }
                else
                    return std::nullopt;
            }
        }
        else
            return std::nullopt;

        if (frets.size() != 6)
            return std::nullopt;

        std::array<int, 6> result {};
        for (int s = 0; s < 6; ++s)
            result[(size_t) s] = frets[(size_t) (5 - s)];   // string 1 first
        return result;
    }

    juce::String shapeText (const std::array<int, 6>& fret)
    {
        juce::StringArray parts;
        for (int s = 6; s >= 1; --s)
            parts.add (fret[(size_t) s - 1] < 0 ? juce::String ("x") : juce::String (fret[(size_t) s - 1]));
        return parts.joinIntoString (" ");
    }

    ChordListImport parseChordList (const juce::String& text)
    {
        ChordListImport result;
        juce::StringArray lines;
        lines.addLines (text);

        auto positionFrom = [] (juce::String t) -> int
        {
            t = t.trim().toUpperCase();
            if (t == "1" || t == "I")   return 1;
            if (t == "2" || t == "II")  return 2;
            if (t == "3" || t == "III") return 3;
            if (t == "4" || t == "IV")  return 4;
            return 0;
        };

        for (int n = 0; n < lines.size(); ++n)
        {
            // A comment starts with # at the line start or after a space (F# is a note)
            auto line = lines[n].trim();
            if (line.startsWithChar ('#'))
                continue;
            for (const auto* mark : { " #", "	#" })
                if (line.contains (mark))
                    line = line.upToFirstOccurrenceOf (mark, false, false).trim();
            if (line.isEmpty())
                continue;

            const auto where = "line " + juce::String (n + 1) + ": ";
            juce::StringArray t;
            t.addTokens (line, " \t", {});
            t.removeEmptyStrings();

            const auto chord = parseChord (t[0]);
            if (! chord.has_value())
            {
                result.errors.add (where + "\"" + t[0] + "\" isn't a chord.");
                continue;
            }

            int index = 1, position = 1;
            if (index < t.size() && t[index].startsWithIgnoreCase ("pos"))
            {
                auto rest = t[index].substring (3);
                if (rest.isEmpty() && index + 1 < t.size())
                    rest = t[++index];
                position = positionFrom (rest);
                ++index;
                if (position == 0)
                {
                    result.errors.add (where + "the position must be 1-4 (or I-IV).");
                    continue;
                }
            }
            else if (t.size() - index == 7 && positionFrom (t[index]) > 0)
            {
                position = positionFrom (t[index++]);
            }

            juce::StringArray shapeParts;
            for (int i = index; i < t.size(); ++i)
                shapeParts.add (t[i]);
            const auto shape = parseShape (shapeParts.joinIntoString (" "));
            if (! shape.has_value())
            {
                result.errors.add (where + "\"" + shapeParts.joinIntoString (" ") + "\" isn't a shape of 6 strings (e.g. x32010 or x 12 11 9 10 x).");
                continue;
            }

            UserChord u;
            u.chord = *chord;
            u.position = position;
            u.fret = *shape;
            u.realGuitarType = realGuitarTypeNumber (chord->type);
            result.chords.push_back (u);
        }
        return result;
    }
}
