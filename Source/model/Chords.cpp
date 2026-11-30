#include "model/Chords.h"

#include <algorithm>
#include <functional>
#include <limits>
#include <map>
#include <set>
#include <string>

namespace rgpe
{
    //==========================================================================
    const std::vector<ChordType>& chordTypes()
    {
        // The 30 types of RealGuitar's chord map, in its order
        static const std::vector<ChordType> types {
            { "",         { 0, 4, 7 } },
            { "6",        { 0, 4, 7, 9 } },
            { "add9",     { 0, 4, 7, 14 } },
            { "sus4",     { 0, 5, 7 } },
            { "sus2",     { 0, 2, 7 } },
            { "6/9",      { 0, 4, 7, 9, 14 } },
            { "maj7",     { 0, 4, 7, 11 } },
            { "maj9",     { 0, 4, 7, 11, 14 } },
            { "maj7(b5)", { 0, 4, 6, 11 } },
            { "maj7(#5)", { 0, 4, 8, 11 } },
            { "m",        { 0, 3, 7 } },
            { "m6",       { 0, 3, 7, 9 } },
            { "m(add9)",  { 0, 3, 7, 14 } },
            { "m7",       { 0, 3, 7, 10 } },
            { "m(maj7)",  { 0, 3, 7, 11 } },
            { "m7(b5)",   { 0, 3, 6, 10 } },
            { "m9",       { 0, 3, 7, 10, 14 } },
            { "m7(11)",   { 0, 3, 7, 10, 17 } },
            { "7",        { 0, 4, 7, 10 } },
            { "7sus4",    { 0, 5, 7, 10 } },
            { "7(b5)",    { 0, 4, 6, 10 } },
            { "7(#5)",    { 0, 4, 8, 10 } },
            { "9",        { 0, 4, 7, 10, 14 } },
            { "9sus4",    { 0, 5, 7, 10, 14 } },
            { "7(b9)",    { 0, 4, 7, 10, 13 } },
            { "7(#9)",    { 0, 4, 7, 10, 15 } },
            { "9(b5)",    { 0, 4, 6, 10, 14 } },
            { "7(add13)", { 0, 4, 7, 10, 21 } },
            { "dim7",     { 0, 3, 6, 9 } },
            { "aug",      { 0, 4, 8 } },
        };
        return types;
    }

    int findChordType (const juce::String& suffixIn)
    {
        const auto& types = chordTypes();
        const auto suffix = suffixIn.trim();

        for (size_t i = 0; i < types.size(); ++i)
            if (suffix == types[i].suffix)
                return (int) i;

        // Without brackets: "7b9", "m7b5", "maj7#5"
        const auto plain = suffix.removeCharacters ("() ");
        for (size_t i = 0; i < types.size(); ++i)
            if (plain == juce::String (types[i].suffix).removeCharacters ("()"))
                return (int) i;

        static const std::map<std::string, std::string> aliases {
            { "maj", "" }, { "M", "" }, { "ma", "" }, { "major", "" },
            { "min", "m" }, { "mi", "m" }, { "-", "m" }, { "minor", "m" },
            { "min7", "m7" }, { "mi7", "m7" }, { "-7", "m7" },
            { "min6", "m6" }, { "-6", "m6" },
            { "M7", "maj7" }, { "ma7", "maj7" }, { "Maj7", "maj7" }, { "j7", "maj7" },
            { "M9", "maj9" }, { "ma9", "maj9" }, { "Maj9", "maj9" },
            { "dim", "dim7" }, { "o7", "dim7" }, { "o", "dim7" }, { "\xc2\xb0", "dim7" }, { "\xc2\xb0" "7", "dim7" },
            { "+", "aug" }, { "+5", "aug" }, { "#5", "aug" },
            { "sus", "sus4" }, { "2", "sus2" }, { "add2", "add9" },
            { "69", "6/9" }, { "6add9", "6/9" },
            { "madd9", "m(add9)" }, { "-add9", "m(add9)" },
            { "mM7", "m(maj7)" }, { "mmaj7", "m(maj7)" }, { "m/maj7", "m(maj7)" }, { "minmaj7", "m(maj7)" }, { "-maj7", "m(maj7)" },
            { "-7b5", "m7(b5)" }, { "\xc3\xb8", "m7(b5)" }, { "\xc3\xb8" "7", "m7(b5)" },
            { "-9", "m9" }, { "min9", "m9" },
            { "m11", "m7(11)" }, { "min11", "m7(11)" }, { "-11", "m7(11)" },
            { "7+5", "7(#5)" }, { "+7", "7(#5)" }, { "aug7", "7(#5)" }, { "7-5", "7(b5)" },
            { "9sus", "9sus4" }, { "7sus", "7sus4" },
            { "13", "7(add13)" }, { "7add6", "7(add13)" },
        };

        const auto key = suffix.toStdString();   // UTF-8
        for (const auto& [alias, canonical] : aliases)
            if (key == alias)
                for (size_t i = 0; i < types.size(); ++i)
                    if (canonical == types[i].suffix)
                        return (int) i;

        return -1;
    }

    std::vector<int> Chord::pitchClasses() const
    {
        std::vector<int> pcs;
        const auto& types = chordTypes();
        for (auto iv : types[(size_t) juce::jlimit (0, (int) types.size() - 1, type)].intervals)
        {
            const int pc = (root + iv) % 12;
            if (std::find (pcs.begin(), pcs.end(), pc) == pcs.end())
                pcs.push_back (pc);
        }
        return pcs;
    }

    //==========================================================================
    juce::String pitchClassName (int pc, bool flats)
    {
        static const char* const sharpNames[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        static const char* const flatNames[]  = { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" };
        pc = ((pc % 12) + 12) % 12;
        return flats ? flatNames[pc] : sharpNames[pc];
    }

    juce::String chordName (const Chord& c, bool flats)
    {
        const auto& types = chordTypes();
        auto s = pitchClassName (c.root, flats) + types[(size_t) juce::jlimit (0, (int) types.size() - 1, c.type)].suffix;
        if (c.bass >= 0 && c.bass != c.root)
            s << "/" << pitchClassName (c.bass, flats);
        return s;
    }

    namespace
    {
        // A note name at the start of text ("C", "F#", "Bb", "eb"); returns the pitch class and its length
        std::optional<std::pair<int, int>> parseNote (const juce::String& text)
        {
            if (text.isEmpty())
                return std::nullopt;

            static const int letterPc[] = { 9, 11, 0, 2, 4, 5, 7 };   // A..G
            const auto letter = juce::CharacterFunctions::toUpperCase (text[0]);
            if (letter < 'A' || letter > 'G')
                return std::nullopt;

            int pc = letterPc[letter - 'A'];
            int len = 1;

            if (text.length() > 1)
            {
                const auto acc = text.substring (1, 2);
                if (acc == "#" || acc == juce::String::fromUTF8 ("\xe2\x99\xaf")) { ++pc; ++len; }
                else if (acc == "b" || acc == juce::String::fromUTF8 ("\xe2\x99\xad")) { --pc; ++len; }
            }

            return std::pair<int, int> { (pc + 12) % 12, len };
        }
    }

    std::optional<Chord> parseChord (const juce::String& symbolIn)
    {
        const auto symbol = symbolIn.trim();
        const auto root = parseNote (symbol);
        if (! root)
            return std::nullopt;

        auto rest = symbol.substring (root->second);
        juce::String bassText;

        // "/" starts a bass note, but "6/9" is a chord type
        const int slash = rest.lastIndexOfChar ('/');
        if (slash >= 0 && parseNote (rest.substring (slash + 1)).has_value())
        {
            bassText = rest.substring (slash + 1);
            rest = rest.substring (0, slash);
        }

        Chord c;
        c.root = root->first;
        c.type = findChordType (rest);
        if (c.type < 0)
            return std::nullopt;

        if (bassText.isNotEmpty())
        {
            const auto b = parseNote (bassText);
            if (! b || b->second != bassText.length())
                return std::nullopt;
            c.bass = b->first == c.root ? -1 : b->first;
        }

        return c;
    }

    //==========================================================================
    std::vector<int> keyboardNotes (const Chord& c)
    {
        std::vector<int> notes;
        const int rootNote = 52 + ((c.root - 4 + 12) % 12);   // E2..D#3

        for (auto iv : chordTypes()[(size_t) juce::jlimit (0, 29, c.type)].intervals)
        {
            int n = rootNote + iv;
            while (n > 83)
                n -= 12;
            notes.push_back (n);
        }

        if (c.bass >= 0 && c.bass != c.root)
            notes.push_back (40 + ((c.bass - 4 + 12) % 12));   // E1..D#2, below the chord

        std::sort (notes.begin(), notes.end());
        notes.erase (std::unique (notes.begin(), notes.end()), notes.end());
        return notes;
    }

    //==========================================================================
    int GuitarVoicing::openStringPitch (int string) noexcept
    {
        static const int pitches[] = { 64, 59, 55, 50, 45, 40 };   // strings 1..6 (E1 = 40 in RealGuitar's names)
        return pitches[juce::jlimit (1, 6, string) - 1];
    }

    int GuitarVoicing::pitchOfString (int string) const noexcept
    {
        if (string < 1 || string > 6 || fret[(size_t) string - 1] < 0)
            return -1;
        return openStringPitch (string) + fret[(size_t) string - 1];
    }

    juce::String GuitarVoicing::shape() const
    {
        juce::String s;
        for (int string = 6; string >= 1; --string)
        {
            const int f = fret[(size_t) string - 1];
            s << (f < 0 ? juce::String ("x") : (f < 10 ? juce::String (f) : "(" + juce::String (f) + ")"));
        }
        return s;
    }

    namespace
    {
        // Positions II-IV: the best voicing whose highest note is in the position's range, searched over
        // every Bass I place (strings 6, 5, 4) and four-fret hand positions around it
        GuitarVoicing voicingHigherUp (const Chord& chord, int position)
        {
            static const int topLow[]  = { 0, 64, 67, 70, 73 };   // RealGuitar manual: I E3-G#3, II G3-B3,
            static const int topHigh[] = { 0, 68, 71, 74, 77 };   // III A#3-D4, IV C#4-F4
            const int tLo = topLow[position], tHi = topHigh[position];

            const auto pcs = chord.pitchClasses();
            const std::set<int> tones (pcs.begin(), pcs.end());
            const int bassPc = chord.bassClass();
            std::set<int> required (tones);
            if (tones.size() >= 4)
                required.erase ((chord.root + 7) % 12);

            GuitarVoicing best;
            int bestScore = std::numeric_limits<int>::min();
            int bestLo = 0, bestHi = 4;

            for (int bassString : { 6, 5, 4 })
            {
                for (int bassFret = 0; bassFret <= 14; ++bassFret)
                {
                    if ((GuitarVoicing::openStringPitch (bassString) + bassFret) % 12 != bassPc)
                        continue;

                    for (int lo = juce::jmax (1, bassFret - 3); lo <= juce::jmax (1, bassFret); ++lo)
                    {
                        const int hi = lo + 3;
                        const bool allowOpen = lo <= 2;
                        const int top = bassString - 1;

                        std::vector<std::vector<int>> cands ((size_t) top + 1);
                        for (int st = 1; st <= top; ++st)
                        {
                            if (allowOpen && tones.count (GuitarVoicing::openStringPitch (st) % 12))
                                cands[(size_t) st].push_back (0);
                            for (int f = lo; f <= hi; ++f)
                                if (tones.count ((GuitarVoicing::openStringPitch (st) + f) % 12))
                                    cands[(size_t) st].push_back (f);
                            if (cands[(size_t) st].empty())
                                cands[(size_t) st].push_back (-1);
                        }

                        std::array<int, 6> pick {};
                        pick.fill (-1);
                        pick[(size_t) bassString - 1] = bassFret;

                        std::function<void (int)> walk = [&] (int st)
                        {
                            if (st > top)
                            {
                                std::set<int> got { bassPc };
                                int muted = 0, fretSum = 0;
                                for (int t = 1; t <= top; ++t)
                                {
                                    const int f = pick[(size_t) t - 1];
                                    if (f < 0) { ++muted; continue; }
                                    got.insert ((GuitarVoicing::openStringPitch (t) + f) % 12);
                                    fretSum += f;
                                }

                                int covered = 0;
                                for (auto r : required)
                                    covered += got.count (r) ? 1 : 0;

                                const int topNote = pick[0] >= 0 ? GuitarVoicing::openStringPitch (1) + pick[0] : 0;
                                int score = covered * 100 - muted * 80 - fretSum / 4;
                                score += (topNote >= tLo && topNote <= tHi) ? 60 : -10 * juce::jmin (std::abs (topNote - tLo), std::abs (topNote - tHi));
                                score -= bassString == 4 ? 15 : 0;   // fuller chords from the low strings

                                if (score > bestScore)
                                {
                                    bestScore = score;
                                    best.fret = pick;
                                    best.bass1String = bassString;
                                    best.bass1Fret = bassFret;
                                    bestLo = allowOpen ? 0 : lo;
                                    bestHi = hi + 1;
                                }
                                return;
                            }

                            for (auto f : cands[(size_t) st])
                            {
                                pick[(size_t) st - 1] = f;
                                walk (st + 1);
                            }
                        };

                        walk (1);
                    }
                }
            }

            // Bass II: the fifth (or the root of a slash chord) on a neighbouring bass string, in the hand position
            int alt = (chord.root + 7) % 12;
            if (chord.bass >= 0 && chord.bass != chord.root)
                alt = chord.root;
            else if (! tones.count (alt))
                for (int iv : { 6, 8, 4, 3, 5, 2 })
                    if (tones.count ((chord.root + iv) % 12)) { alt = (chord.root + iv) % 12; break; }

            best.bass2String = best.bass1String;
            best.bass2Fret = best.bass1Fret;
            const std::vector<int> order = best.bass1String == 6 ? std::vector<int> { 5, 4 }
                                         : best.bass1String == 5 ? std::vector<int> { 6, 4 }
                                                                 : std::vector<int> { 5, 6 };
            for (int st : order)
            {
                bool found = false;
                for (int f = bestLo; f <= bestHi && ! found; ++f)
                    if ((GuitarVoicing::openStringPitch (st) + f) % 12 == alt)
                    {
                        best.bass2String = st;
                        best.bass2Fret = f;
                        found = true;
                    }
                if (found)
                    break;
            }

            return best;
        }
    }

    GuitarVoicing guitarVoicing (const Chord& chord, int position)
    {
        if (position >= 2 && position <= 4)
            return voicingHigherUp (chord, position);

        GuitarVoicing v;
        const auto pcs = chord.pitchClasses();
        const std::set<int> tones (pcs.begin(), pcs.end());
        const int bassPc = chord.bassClass();

        // Bass I: the lowest string that plays the bass note at fret 0..4
        const int bassStrings[] = { 6, 5, 4 };
        for (int s : bassStrings)
        {
            const int f = ((bassPc - GuitarVoicing::openStringPitch (s)) % 12 + 12) % 12;
            if (f <= 4)
            {
                v.bass1String = s;
                v.bass1Fret = f;
                break;
            }
        }

        // The tones a voicing should contain: all but the perfect fifth in chords of four or more tones
        std::set<int> required (tones);
        if (tones.size() >= 4)
            required.erase ((chord.root + 7) % 12);

        struct Result { std::array<int, 6> fret; int score; int openUpper; };

        auto bestIn = [&] (int lo, int hi, bool allowOpen) -> Result
        {
            Result best { {}, -1000000, 0 };
            const int top = v.bass1String - 1;   // highest-numbered string above the bass (5, 4 or 3)

            std::vector<std::vector<int>> cands ((size_t) top + 1);
            for (int s = 1; s <= top; ++s)
            {
                if (allowOpen && tones.count (GuitarVoicing::openStringPitch (s) % 12))
                    cands[(size_t) s].push_back (0);
                for (int f = juce::jmax (1, lo); f <= hi; ++f)
                    if (tones.count ((GuitarVoicing::openStringPitch (s) + f) % 12))
                        cands[(size_t) s].push_back (f);
                if (cands[(size_t) s].empty())
                    cands[(size_t) s].push_back (-1);
            }

            std::array<int, 6> pick {};
            pick.fill (-1);
            pick[(size_t) v.bass1String - 1] = v.bass1Fret;

            std::function<void (int)> walk = [&] (int s)
            {
                if (s > top)
                {
                    std::set<int> got { bassPc };
                    int fretSum = 0, muted = 0, openUpper = 0;
                    for (int t = 1; t <= top; ++t)
                    {
                        const int f = pick[(size_t) t - 1];
                        if (f < 0) { ++muted; continue; }
                        got.insert ((GuitarVoicing::openStringPitch (t) + f) % 12);
                        fretSum += f;
                        if (f == 0 && t <= 4) ++openUpper;
                    }

                    int covered = 0;
                    for (auto r : required)
                        covered += got.count (r) ? 1 : 0;

                    const int topNote = pick[0] >= 0 ? GuitarVoicing::openStringPitch (1) + pick[0] : 0;
                    int score = covered * 100 - muted * 60 - fretSum;
                    score += (topNote >= 64 && topNote <= 68) ? 30 : -std::abs (topNote - 66);

                    if (score > best.score)
                        best = { pick, score, openUpper };
                    return;
                }

                for (auto f : cands[(size_t) s])
                {
                    pick[(size_t) s - 1] = f;
                    walk (s + 1);
                }
            };

            walk (1);
            return best;
        };

        auto complete = [&] (const std::array<int, 6>& frets)
        {
            std::set<int> got { bassPc };
            for (int s = 1; s <= 6; ++s)
                if (frets[(size_t) s - 1] >= 0)
                    got.insert ((GuitarVoicing::openStringPitch (s) + frets[(size_t) s - 1]) % 12);
            return std::all_of (required.begin(), required.end(), [&] (int r) { return got.count (r) > 0; });
        };

        auto allUpperStringsPlay = [&] (const std::array<int, 6>& frets)
        {
            for (int s = 1; s < v.bass1String; ++s)
                if (frets[(size_t) s - 1] < 0)
                    return false;
            return true;
        };

        // Open position when the bass is an open string, or the chord uses two open strings (C, G, G7),
        // or one for chords of four or more notes (C7, B7); every string above the bass must sound.
        // Else a barre at the bass fret (F, Bm, Cm, ...)
        const auto open = bestIn (0, 3, true);
        const int opensNeeded = tones.size() >= 4 ? 1 : 2;
        const bool useOpen = complete (open.fret) && allUpperStringsPlay (open.fret)
                          && (v.bass1Fret == 0 || open.openUpper >= opensNeeded);
        const int barre = juce::jmax (1, v.bass1Fret);
        const auto chosen = useOpen ? open : bestIn (barre, barre + 3, false);
        v.fret = chosen.fret;

        // Bass II: the fifth (or the altered fifth, or the third), or the root for a slash chord,
        // on a neighbouring bass string, inside the chord's hand position
        int alt = (chord.root + 7) % 12;
        if (chord.bass >= 0 && chord.bass != chord.root)
            alt = chord.root;
        else if (! tones.count (alt))
            for (int iv : { 6, 8, 4, 3, 5, 2 })
                if (tones.count ((chord.root + iv) % 12)) { alt = (chord.root + iv) % 12; break; }

        const int lo = useOpen ? 0 : barre;
        const int hi = useOpen ? 4 : barre + 4;
        const std::vector<int> order = v.bass1String == 6 ? std::vector<int> { 5, 4 }
                                     : v.bass1String == 5 ? std::vector<int> { 6, 4 }
                                                          : std::vector<int> { 5, 6 };
        v.bass2String = v.bass1String;
        v.bass2Fret = v.bass1Fret;

        for (int s : order)
        {
            bool found = false;
            for (int f = lo; f <= hi && ! found; ++f)
                if ((GuitarVoicing::openStringPitch (s) + f) % 12 == alt && (f == 0 || f >= lo))
                {
                    v.bass2String = s;
                    v.bass2Fret = f;
                    found = true;
                }
            if (! found && lo > 0 && (GuitarVoicing::openStringPitch (s) % 12) == alt)
            {
                v.bass2String = s;
                v.bass2Fret = 0;
                found = true;
            }
            if (found)
                break;
        }

        return v;
    }

    int chordPositionCCValue (int position) noexcept
    {
        static const int values[] = { 8, 8, 32, 64, 96 };
        return values[juce::jlimit (0, 4, position)];
    }

    juce::String chordPositionName (int position)
    {
        static const char* const names[] = { "Pattern", "I", "II", "III", "IV" };
        return names[juce::jlimit (0, 4, position)];
    }

    std::optional<StrokePitch> strokePitch (int strokeNote, const GuitarVoicing& v)
    {
        if (strokeNote >= 10 && strokeNote <= 13)
        {
            const int string = 14 - strokeNote;   // 13 -> 1st string ... 10 -> 4th string
            const int pitch = v.pitchOfString (string);
            if (pitch < 0)
                return std::nullopt;
            return StrokePitch { pitch, string, v.fret[(size_t) string - 1] };
        }

        if (strokeNote == 9)
            return StrokePitch { v.bass1Pitch(), v.bass1String, v.bass1Fret };

        if (strokeNote == 8)
            return StrokePitch { v.bass2Pitch(), v.bass2String, v.bass2Fret };

        return std::nullopt;
    }

    //==========================================================================
    namespace
    {
        // Major key root (pitch class) -> sharps (+) or flats (-)
        const int majorSignature[] = { 0, -5, 2, -3, 4, -1, 6, 1, -4, 3, -2, 5 };
    }

    int keyIndexFromSignature (int sharpsOrFlats, bool minor)
    {
        const int majorRoot = ((sharpsOrFlats * 7) % 12 + 12) % 12;
        return minor ? 12 + (majorRoot + 9) % 12 : majorRoot;
    }

    //==========================================================================
    juce::String scaleName (int scale)
    {
        static const char* const names[] = { "Major", "Natural minor", "Harmonic minor", "Melodic minor",
                                             "Dorian", "Phrygian", "Lydian", "Mixolydian", "Locrian" };
        return names[juce::jlimit (0, numScales - 1, scale)];
    }

    const std::array<int, 7>& scaleSteps (int scale)
    {
        static const std::array<int, 7> steps[] = {
            { 0, 2, 4, 5, 7, 9, 11 },   // major
            { 0, 2, 3, 5, 7, 8, 10 },   // natural minor
            { 0, 2, 3, 5, 7, 8, 11 },   // harmonic minor
            { 0, 2, 3, 5, 7, 9, 11 },   // melodic minor (ascending)
            { 0, 2, 3, 5, 7, 9, 10 },   // Dorian
            { 0, 1, 3, 5, 7, 8, 10 },   // Phrygian
            { 0, 2, 4, 6, 7, 9, 11 },   // Lydian
            { 0, 2, 4, 5, 7, 9, 10 },   // Mixolydian
            { 0, 1, 3, 5, 6, 8, 10 },   // Locrian
        };
        return steps[juce::jlimit (0, numScales - 1, scale)];
    }

    namespace
    {
        int tonicOf (int keyIndex) noexcept { return juce::jlimit (0, numKeys - 1, keyIndex) % 12; }
        int scaleOf (int keyIndex) noexcept { return juce::jlimit (0, numKeys - 1, keyIndex) / 12; }

        // How far the scale's parent major lies below its tonic (A minor -> C major: 9)
        int parentMajorOffset (int scale) noexcept
        {
            static const int offsets[] = { 0, 9, 9, 9, 2, 4, 5, 7, 11 };
            return offsets[juce::jlimit (0, numScales - 1, scale)];
        }

        bool isMinorQuality (const ChordType& t)
        {
            const auto& iv = t.intervals;
            const bool hasMinor3 = std::find (iv.begin(), iv.end(), 3) != iv.end();
            const bool hasMajor3 = std::find (iv.begin(), iv.end(), 4) != iv.end();
            return hasMinor3 && ! hasMajor3;
        }

        std::array<bool, 12> scaleSet (int keyIndex)
        {
            std::array<bool, 12> in {};
            for (int step : scaleSteps (scaleOf (keyIndex)))
                in[(size_t) ((tonicOf (keyIndex) + step) % 12)] = true;
            return in;
        }
    }

    void keySignatureFromIndex (int keyIndex, int& sharpsOrFlats, bool& minor)
    {
        const int scale = scaleOf (keyIndex);
        const int parent = (tonicOf (keyIndex) - parentMajorOffset (scale) + 12) % 12;
        sharpsOrFlats = majorSignature[parent];
        minor = scaleSteps (scale)[2] == 3;
    }

    juce::String keyName (int keyIndex)
    {
        static const char* const majors[] = { "C", "Db", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
        static const char* const minors[] = { "Cm", "C#m", "Dm", "Ebm", "Em", "Fm", "F#m", "Gm", "G#m", "Am", "Bbm", "Bm" };
        static const char* const suffix[] = { "", "", " harm", " mel", " dor", " phr", " lyd", " mix", " loc" };
        keyIndex = juce::jlimit (0, numKeys - 1, keyIndex);
        const int tonic = tonicOf (keyIndex), scale = scaleOf (keyIndex);

        if (scale == 0)
            return majors[tonic];
        if (scale <= 3)
            return minors[tonic] + juce::String (suffix[scale]);   // "Am harm"

        int sf = 0;
        bool minor = false;
        keySignatureFromIndex (keyIndex, sf, minor);
        return pitchClassName (tonic, keyUsesFlats (sf)) + suffix[scale];   // "D dor"
    }

    juce::String keyFullName (int keyIndex)
    {
        keyIndex = juce::jlimit (0, numKeys - 1, keyIndex);
        int sf = 0;
        bool minor = false;
        keySignatureFromIndex (keyIndex, sf, minor);
        const int scale = scaleOf (keyIndex);
        const auto name = scaleName (scale);
        return pitchClassName (tonicOf (keyIndex), keyUsesFlats (sf)) + " " + (scale <= 3 ? name.toLowerCase() : name);
    }

    bool keyUsesFlats (int sharpsOrFlats) noexcept
    {
        return sharpsOrFlats < 0;
    }

    //==========================================================================
    std::vector<Chord> keyChords (int keyIndex)
    {
        const int tonic = tonicOf (keyIndex);
        const auto& steps = scaleSteps (scaleOf (keyIndex));
        const auto in = scaleSet (keyIndex);
        const int major = 0, minor = findChordType ("m"), halfDim = findChordType ("m7(b5)"),
                  dim7 = findChordType ("dim7"), aug = findChordType ("aug"), dom7 = findChordType ("7");

        std::vector<Chord> chords;
        for (int d = 0; d < 7; ++d)
        {
            const int root = (tonic + steps[(size_t) d]) % 12;
            const int third = (steps[(size_t) ((d + 2) % 7)] - steps[(size_t) d] + 12) % 12;
            const int fifth = (steps[(size_t) ((d + 4) % 7)] - steps[(size_t) d] + 12) % 12;

            int type = major;
            if (third == 3 && fifth == 7)      type = minor;
            else if (third == 3 && fifth == 6) type = in[(size_t) ((root + 9) % 12)] ? dim7 : halfDim;
            else if (third == 4 && fifth == 8) type = aug;
            chords.push_back ({ root, type, -1 });
        }

        // V7 when V is a major triad and its seventh is in the scale
        const auto& five = chords[4];
        if (five.type == major && in[(size_t) ((five.root + 10) % 12)])
            chords.push_back ({ five.root, dom7, -1 });

        return chords;
    }

    juce::String chordDegree (const Chord& c, int keyIndex)
    {
        const int interval = ((c.root - tonicOf (keyIndex)) % 12 + 12) % 12;

        static const char* const numerals[] = { "I", "bII", "II", "bIII", "III", "IV", "#IV", "V", "bVI", "VI", "bVII", "VII" };
        juce::String numeral = numerals[interval];

        const auto& types = chordTypes();
        const auto& type = types[(size_t) juce::jlimit (0, (int) types.size() - 1, c.type)];
        const juce::String suffix (type.suffix);

        if (isMinorQuality (type))
            numeral = numeral.toLowerCase();

        if (suffix == "dim7")         numeral << juce::String::charToString ((juce::juce_wchar) 0x00b0) << "7";
        else if (suffix == "m7(b5)")  numeral << juce::String::charToString ((juce::juce_wchar) 0x00f8);
        else if (suffix == "aug")     numeral << "+";
        else if (suffix == "7" || suffix == "m7" || suffix == "9" || suffix == "m9") numeral << suffix.retainCharacters ("79");
        else if (suffix == "maj7")    numeral << "maj7";
        else if (suffix.startsWith ("sus") || suffix == "7sus4") numeral << suffix;

        if (c.bass >= 0)
            numeral << "/" << pitchClassName (c.bass, false);
        return numeral;
    }

    bool chordInKey (const Chord& c, int keyIndex)
    {
        const auto in = scaleSet (keyIndex);
        for (int pc : c.pitchClasses())
            if (! in[(size_t) (((pc % 12) + 12) % 12)])
                return false;
        return c.bass < 0 || in[(size_t) (c.bass % 12)];
    }
}
