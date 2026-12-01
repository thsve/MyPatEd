#include "model/UserChords.h"

namespace rgpe
{
    const UserChord* UserChordBank::find (const Chord& c, int position) const noexcept
    {
        for (const auto& u : chords)
            if (u.known() && u.position == position && u.chord == c)
                return &u;
        return nullptr;
    }

    const UserChordBank* UserChordLibrary::bank (const juce::String& name) const noexcept
    {
        for (const auto& b : banks)
            if (b.name == name)
                return &b;
        return nullptr;
    }

    //==========================================================================
    int chordTypeFromRealGuitar (int realGuitarType, int root, const std::array<int, 6>& fret)
    {
        // RealGuitar's numbers for all 30 types, from the Types / Types2 banks (docs/UserChordTypes.md)
        static const std::pair<int, const char*> known[] = {
            { 0, "" },          { 1, "6" },         { 2, "7" },         { 3, "7(b5)" },
            { 4, "7(#5)" },     { 6, "7(add13)" },  { 7, "maj7" },      { 8, "maj7(b5)" },
            { 9, "maj7(#5)" },  { 11, "add9" },     { 12, "6/9" },      { 13, "9" },
            { 14, "7(b9)" },    { 15, "7(#9)" },    { 16, "9(b5)" },    { 22, "maj9" },
            { 36, "m" },        { 37, "m6" },       { 39, "m7" },       { 41, "m7(b5)" },
            { 42, "m(maj7)" },  { 44, "m(add9)" },  { 46, "m9" },       { 53, "m7(11)" },
            { 58, "sus4" },     { 59, "7sus4" },    { 60, "9sus4" },    { 65, "dim7" },
            { 66, "aug" },      { 69, "sus2" },
        };
        for (const auto& [number, suffix] : known)
            if (number == realGuitarType)
                return findChordType (suffix);

        // Otherwise from the notes, when they are exactly one type's
        bool played[12] = {};
        for (int s = 1; s <= 6; ++s)
            if (fret[(size_t) s - 1] >= 0)
                played[(GuitarVoicing::openStringPitch (s) + fret[(size_t) s - 1] - root + 120) % 12] = true;

        int match = -1;
        const auto& types = chordTypes();
        for (int t = 0; t < (int) types.size(); ++t)
        {
            bool in[12] = {};
            for (int iv : types[(size_t) t].intervals)
                in[iv % 12] = true;

            if (std::equal (std::begin (in), std::end (in), std::begin (played)))
            {
                if (match >= 0)
                    return -1;   // two types with the same notes: can't tell
                match = t;
            }
        }
        return match;
    }

    //==========================================================================
    UserChordLibrary readUserChords (const juce::MemoryBlock& data)
    {
        UserChordLibrary lib;
        const auto* bytes = static_cast<const juce::uint8*> (data.getData());
        const size_t size = data.getSize();
        size_t pos = 0;
        bool bad = false;

        auto need = [&] (size_t n) { if (pos + n > size) bad = true; return ! bad; };
        auto int32 = [&]
        {
            if (! need (4)) return 0;
            const auto v = (int) juce::ByteOrder::littleEndianInt (bytes + pos);
            pos += 4;
            return v;
        };
        auto text = [&]
        {
            const int length = int32();
            if (bad || length < 0 || length > 1000 || ! need ((size_t) length))
            {
                bad = true;
                return juce::String();
            }
            auto s = juce::String::createStringFromData (bytes + pos, length);
            pos += (size_t) length;
            return s;
        };

        const int version = int32();
        const int numBanks = int32();
        if (bad || version < 1 || version > 10 || numBanks < 0 || numBanks > 1000)
        {
            lib.error = "Not a RealGuitar user chord file.";
            return lib;
        }

        for (int b = 0; b < numBanks && ! bad; ++b)
        {
            UserChordBank bank;
            int32();   // flag (1 in every file seen)
            bank.name = text();
            const int count = int32();
            if (bad || count < 0 || count > 10000 || ! need ((size_t) count * 10))
            {
                bad = true;
                break;
            }

            for (int i = 0; i < count; ++i)
            {
                const auto* e = bytes + pos;
                pos += 10;

                UserChord u;
                u.realGuitarType = e[1];
                u.position = juce::jlimit (1, 4, (int) e[3]);
                for (int s = 0; s < 6; ++s)
                    u.fret[(size_t) s] = e[4 + s] == 255 ? -1 : juce::jlimit (0, 24, (int) e[4 + s]);

                u.chord.root = e[0] % 12;
                u.chord.bass = e[2] == 255 ? -1 : e[2] % 12;
                if (u.chord.bass == u.chord.root)
                    u.chord.bass = -1;
                u.chord.type = chordTypeFromRealGuitar (u.realGuitarType, u.chord.root, u.fret);
                bank.chords.push_back (u);
            }
            lib.banks.push_back (std::move (bank));
        }

        if (! bad && pos < size)
        {
            const auto name = text();
            if (! bad && name != "-Empty-")
                lib.defaultBank = name;
        }

        if (bad && lib.banks.empty())
            lib.error = "The RealGuitar user chord file couldn't be read.";
        return lib;
    }

    UserChordLibrary readUserChords (const juce::File& file)
    {
        juce::MemoryBlock data;
        if (! file.existsAsFile() || ! file.loadFileAsData (data))
        {
            UserChordLibrary lib;
            lib.error = "No user chords: " + file.getFullPathName();
            return lib;
        }
        return readUserChords (data);
    }

    juce::File userChordFile (bool steel)
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile ("MusicLab")
                   .getChildFile (steel ? "RealGuitarSteel" : "RealGuitar")
                   .getChildFile ("6")
                   .getChildFile ("UserChords.kgl");
    }

    //==========================================================================
    GuitarVoicing voicingOf (const UserChord& u)
    {
        GuitarVoicing v;
        v.fret = u.fret;

        int lowest = -1, next = -1;
        for (int s = 6; s >= 1; --s)
            if (u.fret[(size_t) s - 1] >= 0)
            {
                if (lowest < 0)      lowest = s;
                else if (next < 0)   next = s;
            }

        if (lowest < 0)
            return v;   // nothing played (an empty fingering)

        v.bass1String = lowest;
        v.bass1Fret = u.fret[(size_t) lowest - 1];
        v.bass2String = next >= 0 ? next : lowest;
        v.bass2Fret = u.fret[(size_t) v.bass2String - 1];
        return v;
    }

    GuitarVoicing chordVoicing (const Chord& c, int position, const UserChordBank* bank)
    {
        if (bank != nullptr)
            if (const auto* u = bank->find (c, position))
                return voicingOf (*u);
        return guitarVoicing (c, position);
    }
}
