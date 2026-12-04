#include "model/UserChords.h"

namespace rgpe
{
    namespace
    {
        // RealGuitar's numbers for all 30 types, from the Types / Types2 banks (docs/UserChordTypes.md)
        const std::vector<std::pair<int, const char*>>& realGuitarTypeTable()
        {
            static const std::vector<std::pair<int, const char*>> table {
                { 0, "" },          { 1, "6" },         { 2, "7" },         { 3, "7(b5)" },
                { 4, "7(#5)" },     { 6, "7(add13)" },  { 7, "maj7" },      { 8, "maj7(b5)" },
                { 9, "maj7(#5)" },  { 11, "add9" },     { 12, "6/9" },      { 13, "9" },
                { 14, "7(b9)" },    { 15, "7(#9)" },    { 16, "9(b5)" },    { 22, "maj9" },
                { 36, "m" },        { 37, "m6" },       { 39, "m7" },       { 41, "m7(b5)" },
                { 42, "m(maj7)" },  { 44, "m(add9)" },  { 46, "m9" },       { 53, "m7(11)" },
                { 58, "sus4" },     { 59, "7sus4" },    { 60, "9sus4" },    { 65, "dim7" },
                { 66, "aug" },      { 69, "sus2" },
            };
            return table;
        }
    }

    const UserChord* UserChordBank::find (const Chord& c, int position) const noexcept
    {
        for (const auto& u : chords)
            if (u.known() && u.position == position && u.chord == c)
                return &u;
        return nullptr;
    }

    void UserChordBank::set (const UserChord& u)
    {
        for (auto& c : chords)
            if (c.position == u.position && c.chord == u.chord)
            {
                c = u;
                return;
            }
        chords.push_back (u);
    }

    bool UserChordBank::remove (const Chord& chord, int position)
    {
        const auto before = chords.size();
        chords.erase (std::remove_if (chords.begin(), chords.end(),
                                      [&] (const UserChord& c) { return c.position == position && c.chord == chord; }),
                      chords.end());
        return chords.size() != before;
    }

    const UserChordBank* UserChordLibrary::bank (const juce::String& name) const noexcept
    {
        for (const auto& b : banks)
            if (b.name == name)
                return &b;
        return nullptr;
    }

    UserChordBank* UserChordLibrary::bank (const juce::String& name) noexcept
    {
        for (auto& b : banks)
            if (b.name == name)
                return &b;
        return nullptr;
    }

    //==========================================================================
    int chordTypeFromRealGuitar (int realGuitarType, int root, const std::array<int, 6>& fret)
    {
        for (const auto& [number, suffix] : realGuitarTypeTable())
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
    int realGuitarTypeNumber (int chordType) noexcept
    {
        for (const auto& [number, suffix] : realGuitarTypeTable())
            if (findChordType (suffix) == chordType)
                return number;
        return -1;
    }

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
            juce::String s;   // one byte per character (Windows Latin-1), as written back
            for (int i = 0; i < length; ++i)
                s << juce::String::charToString ((juce::juce_wchar) bytes[pos + (size_t) i]);
            pos += (size_t) length;
            return s;
        };

        const int version = int32();
        lib.version = version;
        const int numBanks = int32();
        if (bad || version < 1 || version > 10 || numBanks < 0 || numBanks > 1000)
        {
            lib.error = "Not a RealGuitar user chord file.";
            return lib;
        }

        for (int b = 0; b < numBanks && ! bad; ++b)
        {
            UserChordBank bank;
            bank.flag = int32();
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

    BankMerge mergeBank (UserChordLibrary& target, const UserChordBank& source)
    {
        BankMerge result;
        auto* bank = target.bank (source.name);
        if (bank == nullptr)
        {
            target.banks.push_back ({ source.name, source.flag, {} });
            bank = &target.banks.back();
            result.newBank = true;
        }

        for (const auto& u : source.chords)
        {
            const bool exists = std::any_of (bank->chords.begin(), bank->chords.end(), [&] (const UserChord& c)
                                             { return c.position == u.position && c.chord == u.chord; });
            (exists ? result.replaced : result.added)++;
            if (u.known())
                bank->set (u);
            else
                bank->chords.push_back (u);   // an unknown type: kept as it is
        }
        return result;
    }

    juce::MemoryBlock writeUserChords (const UserChordLibrary& lib)
    {
        juce::MemoryOutputStream out;
        auto text = [&out] (const juce::String& s)
        {
            out.writeInt (s.length());   // one byte per character, as read
            for (auto c : s)
                out.writeByte ((char) (juce::uint8) (c <= 255 ? c : '?'));
        };

        out.writeInt (lib.version);
        out.writeInt ((int) lib.banks.size());
        for (const auto& b : lib.banks)
        {
            out.writeInt (b.flag);
            text (b.name);
            out.writeInt ((int) b.chords.size());
            for (const auto& u : b.chords)
            {
                // Keep the file's own type number unless the chord's type was changed
                const int number = u.chord.type < 0 || chordTypeFromRealGuitar (u.realGuitarType, u.chord.root, u.fret) == u.chord.type
                                     ? u.realGuitarType : realGuitarTypeNumber (u.chord.type);
                out.writeByte ((char) (juce::uint8) (u.chord.root % 12));
                out.writeByte ((char) (juce::uint8) juce::jlimit (0, 255, number));
                out.writeByte ((char) (juce::uint8) (u.chord.bass < 0 ? 255 : u.chord.bass % 12));
                out.writeByte ((char) (juce::uint8) juce::jlimit (1, 4, u.position));
                for (int f : u.fret)
                    out.writeByte ((char) (juce::uint8) (f < 0 ? 255 : juce::jlimit (0, 24, f)));
            }
        }
        text (lib.defaultBank.isEmpty() ? juce::String ("-Empty-") : lib.defaultBank);
        return out.getMemoryBlock();
    }

    juce::String saveUserChords (const UserChordLibrary& lib, const juce::File& target, const juce::File& backupFolder)
    {
        const auto data = writeUserChords (lib);

        if (target.existsAsFile())
        {
            if (! backupFolder.createDirectory())
                return "Couldn't make the backup folder " + backupFolder.getFullPathName();
            const auto backup = backupFolder.getNonexistentChildFile (
                "UserChords " + juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H%M%S"), ".kgl", false);
            if (! target.copyFileTo (backup))
                return "Couldn't make a backup in " + backupFolder.getFullPathName() + "; nothing was saved.";
        }
        else if (! target.getParentDirectory().createDirectory())
        {
            return "Couldn't make the folder " + target.getParentDirectory().getFullPathName();
        }

        const auto temp = target.getSiblingFile (target.getFileName() + ".new");
        if (! temp.replaceWithData (data.getData(), data.getSize()))
            return "Couldn't write " + temp.getFullPathName() + "; nothing was changed.";

        juce::MemoryBlock check;
        if (! temp.loadFileAsData (check) || check != data || ! readUserChords (check).error.isEmpty())
        {
            temp.deleteFile();
            return "The written file didn't read back correctly; nothing was changed.";
        }

        if (! temp.moveFileTo (target))
        {
            temp.deleteFile();
            return "Couldn't replace " + target.getFullPathName() + " (is it open elsewhere?); nothing was changed.";
        }
        return {};
    }

    juce::String editionName (int edition)
    {
        static const char* const names[] = { "RealGuitar Classic", "RealGuitar Steel String", "RealStrat" };
        return names[juce::jlimit (0, numEditions - 1, edition)];
    }

    juce::String editionPrefix (int edition)
    {
        static const char* const prefixes[] = { "classic", "steel", "strat" };
        return prefixes[juce::jlimit (0, numEditions - 1, edition)];
    }

    int editionOfBankId (const juce::String& bankId)
    {
        for (int e = 0; e < numEditions; ++e)
            if (bankId.startsWith (editionPrefix (e) + ":"))
                return e;
        return 0;
    }

    juce::File userChordFile (int edition)
    {
        static const char* const folders[] = { "RealGuitar", "RealGuitarSteel", "RealStrat" };
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile ("MusicLab")
                   .getChildFile (folders[juce::jlimit (0, numEditions - 1, edition)])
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
