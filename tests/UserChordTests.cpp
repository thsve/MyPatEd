#include <juce_core/juce_core.h>

#include <set>

#include "model/UserChords.h"

using namespace rgpe;

namespace
{
    // A user chord file as RealGuitar writes it (format in UserChords.h)
    struct FileWriter
    {
        juce::MemoryOutputStream out;

        void int32 (int v) { out.writeInt (v); }   // little-endian
        void text (const char* s)
        {
            int32 ((int) strlen (s));
            out.write (s, strlen (s));
        }
        void chord (int root, int type, int bass, int position, std::array<int, 6> frets)
        {
            const juce::uint8 head[] = { (juce::uint8) root, (juce::uint8) type, (juce::uint8) bass, (juce::uint8) position };
            out.write (head, 4);
            for (int f : frets)
                out.writeByte ((char) (f < 0 ? 255 : f));
        }
        juce::MemoryBlock data() const { return out.getMemoryBlock(); }
    };

    juce::MemoryBlock sampleFile()
    {
        FileWriter w;
        w.int32 (2);
        w.int32 (2);

        w.int32 (1);
        w.text ("Close 7");
        w.int32 (2);
        w.chord (4, 2, 255, 1, { 0, 3, 1, 2, 2, 0 });    // E7 (type 2)
        w.chord (4, 39, 255, 1, { 0, 3, 0, 2, 2, 0 });   // Em7 (type 39)

        w.int32 (1);
        w.text ("Odd");
        w.int32 (3);
        w.chord (2, 0, 255, 2, { 8, 5, 5, 5, -1, -1 });  // "D" in position II, fingered as C on strings 1-4
        w.chord (0, 99, 255, 1, { 0, 1, 0, 2, 3, -1 });  // an unknown type number with C major's notes: major
        w.chord (0, 98, 255, 1, { 0, 0, 0, 0, 0, 0 });   // unknown type, notes of no single type

        w.text ("Odd");                                   // the default bank
        return w.data();
    }
}

class UserChordTests final : public juce::UnitTest
{
public:
    UserChordTests() : juce::UnitTest ("RealGuitar user chords", "MyPatEd") {}

    void runTest() override
    {
        beginTest ("Reading a user chord file: banks, chords, positions, frets, default bank");
        {
            const auto lib = readUserChords (sampleFile());
            expect (lib.error.isEmpty(), lib.error);
            expectEquals ((int) lib.banks.size(), 2);
            expectEquals (lib.banks[0].name, juce::String ("Close 7"));
            expectEquals (lib.defaultBank, juce::String ("Odd"));

            const auto& close = lib.banks[0].chords;
            expect (close[0].chord == *parseChord ("E7") && close[0].position == 1);
            expect (close[1].chord == *parseChord ("Em7"));
            expect (close[0].fret == std::array<int, 6> { 0, 3, 1, 2, 2, 0 });

            const auto& odd = lib.banks[1].chords;
            expect (odd[0].chord == *parseChord ("D") && odd[0].position == 2);
            expect (odd[0].fret[4] == -1 && odd[0].fret[5] == -1);
            expect (odd[1].chord == *parseChord ("C"), "type 99 recognised from its notes");
            expect (! odd[2].known(), "no single type: not used");
            expect (lib.bank ("Odd") == &lib.banks[1] && lib.bank ("Nope") == nullptr);
        }

        beginTest ("RealGuitar's 30 type numbers: each a different one of the 30 types");
        {
            const std::array<int, 6> nothing { -1, -1, -1, -1, -1, -1 };
            const int numbers[] = { 0, 1, 2, 3, 4, 6, 7, 8, 9, 11, 12, 13, 14, 15, 16, 22,
                                    36, 37, 39, 41, 42, 44, 46, 53, 58, 59, 60, 65, 66, 69 };
            std::set<int> seen;
            for (int n : numbers)
            {
                const int t = chordTypeFromRealGuitar (n, 0, nothing);
                expect (t >= 0, "number " + juce::String (n));
                seen.insert (t);
            }
            expectEquals ((int) seen.size(), 30);
            expectEquals (chordTypeFromRealGuitar (7, 0, nothing), findChordType ("maj7"));
            expectEquals (chordTypeFromRealGuitar (22, 0, nothing), findChordType ("maj9"));
            expectEquals (chordTypeFromRealGuitar (59, 0, nothing), findChordType ("7sus4"));
            expectEquals (chordTypeFromRealGuitar (5, 0, nothing), -1);   // not a type number, no notes
        }

        beginTest ("Bad files: an error, never a crash");
        {
            expect (readUserChords (juce::MemoryBlock()).error.isNotEmpty());

            juce::MemoryBlock junk;
            junk.setSize (40);
            junk.fillWith (0xee);
            expect (readUserChords (junk).error.isNotEmpty());

            auto data = sampleFile();
            for (size_t cut = 1; cut < data.getSize(); ++cut)   // every truncation
            {
                juce::MemoryBlock part (data.getData(), cut);
                const auto lib = readUserChords (part);
                for (const auto& b : lib.banks)
                    for (const auto& u : b.chords)
                        expect (u.position >= 1 && u.position <= 4);
            }
        }

        beginTest ("Voicings: the bank's fingering wins in its position, else the plugin's own");
        {
            const auto lib = readUserChords (sampleFile());
            const auto* close = lib.bank ("Close 7");
            const auto* odd = lib.bank ("Odd");

            // E7: Bass I = string 6 (lowest), Bass II = string 5 (the next one up)
            const auto e7 = chordVoicing (*parseChord ("E7"), 1, close);
            expect (e7.bass1String == 6 && e7.bass1Fret == 0 && e7.bass2String == 5 && e7.bass2Fret == 2);
            expectEquals (strokePitch (12, e7)->pitch, GuitarVoicing::openStringPitch (2) + 3);   // String 2 fret 3 = D

            // "D" in position II plays C on strings 1-4: String 1 is C (fret 8), Bass I the 4th string
            const auto d2 = chordVoicing (*parseChord ("D"), 2, odd);
            expectEquals (strokePitch (13, d2)->fret, 8);
            expect (d2.bass1String == 4 && d2.bass1Fret == 5);

            // Other positions and chords: the plugin's own voicing
            expect (chordVoicing (*parseChord ("D"), 1, odd).fret == guitarVoicing (*parseChord ("D"), 1).fret);
            expect (chordVoicing (*parseChord ("E7"), 1, nullptr).fret == guitarVoicing (*parseChord ("E7"), 1).fret);
        }

        beginTest ("Writing: the same bytes back; edits, new banks, names with accents");
        {
            const auto data = sampleFile();
            const auto lib = readUserChords (data);
            expect (writeUserChords (lib) == data, "sample file written back byte for byte");

            auto edited = lib;
            auto* odd = edited.bank ("Odd");
            UserChord u;
            u.chord = *parseChord ("F#m");
            u.position = 3;
            u.fret = { 9, 10, 11, 11, 9, 9 };
            odd->set (u);                                  // added
            u.fret = { 9, 10, 11, 11, 9, -1 };
            odd->set (u);                                  // replaced (same chord and position)
            expect (odd->remove (*parseChord ("D"), 2));
            edited.banks.push_back ({ juce::String::fromUTF8 ("BlÃ¥ Ã¶vning"), 1, {} });
            edited.defaultBank = {};

            const auto back = readUserChords (writeUserChords (edited));
            expect (back.error.isEmpty());
            expectEquals ((int) back.banks.size(), 3);
            const auto* odd2 = back.bank ("Odd");
            expectEquals ((int) odd2->chords.size(), 3);
            const auto* fsm = odd2->find (*parseChord ("F#m"), 3);
            expect (fsm != nullptr && fsm->fret[5] == -1 && fsm->realGuitarType == 36);
            expect (odd2->find (*parseChord ("D"), 2) == nullptr);
            expect (back.banks[2].name == juce::String::fromUTF8 ("BlÃ¥ Ã¶vning"));
            expect (back.defaultBank.isEmpty());

            // Unknown type numbers are kept as they were
            expectEquals (back.bank ("Odd")->chords[1].realGuitarType, 98);
        }

        beginTest ("Copying a bank to another instrument: added, or merged into the same name");
        {
            const auto source = readUserChords (sampleFile());
            const auto& close = *source.bank ("Close 7");

            // A new bank
            UserChordLibrary strat;
            auto r = mergeBank (strat, close);
            expect (r.newBank && r.added == 2 && r.replaced == 0);
            expect (strat.bank ("Close 7")->chords.size() == 2);

            // Merged: one chord replaced, one added, the target's own chord stays
            UserChordLibrary steel;
            UserChordBank own { "Close 7", 1, {} };
            UserChord e7 = close.chords[0];
            e7.fret = { 0, 0, 1, 0, 2, 0 };                 // another E7 for the same position
            UserChord mine;
            mine.chord = *parseChord ("A7");
            mine.fret = { 0, 2, 0, 2, 0, -1 };
            own.chords = { e7, mine };
            steel.banks.push_back (own);

            r = mergeBank (steel, close);
            expect (! r.newBank && r.added == 1 && r.replaced == 1);
            const auto* merged = steel.bank ("Close 7");
            expectEquals ((int) merged->chords.size(), 3);
            expect (merged->find (*parseChord ("E7"), 1)->fret == close.chords[0].fret, "the copied fingering wins");
            expect (merged->find (*parseChord ("A7"), 1) != nullptr, "the target's own chord stays");
            expect (readUserChords (writeUserChords (steel)).error.isEmpty());
        }

        beginTest ("Saving: a backup first, then the new file; the folder is created");
        {
            const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("MyPatEdUserChordTest");
            dir.deleteRecursively();
            const auto target = dir.getChildFile ("RG").getChildFile ("UserChords.kgl");
            const auto backups = dir.getChildFile ("Backups");

            const auto lib = readUserChords (sampleFile());
            expect (saveUserChords (lib, target, backups).isEmpty(), "first save");
            expect (target.existsAsFile() && ! backups.exists(), "nothing to back up the first time");

            auto edited = lib;
            edited.banks.pop_back();
            expect (saveUserChords (edited, target, backups).isEmpty(), "second save");
            expectEquals (backups.getNumberOfChildFiles (juce::File::findFiles), 1);
            expectEquals ((int) readUserChords (target).banks.size(), 1);
            expect (! target.getSiblingFile ("UserChords.kgl.new").exists());
            dir.deleteRecursively();
        }

        beginTest ("Editions: RealGuitar Classic, Steel String and RealStrat");
        {
            expect (userChordFile (0).getFullPathName().contains ("MusicLab\\RealGuitar\\6"));
            expect (userChordFile (1).getFullPathName().contains ("MusicLab\\RealGuitarSteel\\6"));
            expect (userChordFile (2).getFullPathName().contains ("MusicLab\\RealStrat\\6"));
            expectEquals (editionOfBankId ("strat:Close 7"), 2);
            expectEquals (editionOfBankId ("steel:My Bank"), 1);
            expectEquals (editionOfBankId ("classic:x"), 0);
            expectEquals (editionOfBankId ("other"), 0);
            expectEquals (editionName (2), juce::String ("RealStrat"));
        }

        beginTest ("The user's own files, if there are any, read and write back byte for byte");
        {
            for (int edition = 0; edition < numEditions; ++edition)
            {
                const auto file = userChordFile (edition);
                if (! file.existsAsFile())
                    continue;
                juce::MemoryBlock data;
                file.loadFileAsData (data);
                const auto lib = readUserChords (data);
                expect (lib.error.isEmpty(), lib.error);
                expect (writeUserChords (lib) == data, "written back byte for byte: " + file.getFullPathName());
                logMessage ("  " + juce::String ((int) lib.banks.size()) + " banks in " + file.getFullPathName());
            }
        }
    }
};

static UserChordTests userChordTests;
