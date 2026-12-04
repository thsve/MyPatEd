#pragma once

#include <array>
#include <vector>

#include <juce_core/juce_core.h>

#include "model/Chords.h"

// RealGuitar's User Chord banks (its Chord Editor): the plugin names notes and draws the Tab view
// with the fingering RealGuitar really plays for a chord, and its Chord bank editor changes them
// (writeUserChords / saveUserChords, with a backup first).
//
// File: %APPDATA%\MusicLab\<RealGuitar | RealGuitarSteel | RealStrat>\6\UserChords.kgl (the same
// format for all three; RealStrat also uses the same type numbers), little-endian, undocumented:
//   int32 version (2), int32 bank count,
//   per bank: int32 flag, int32 name length, name, int32 chord count,
//             per chord 10 bytes: root (pitch class), RealGuitar chord type, bass (pitch class,
//             255 = none), position (1..4), fret per string 1..6 (255 = not played),
//   int32 length + name of the default bank ("-Empty-" = none).
// No GUI; unit-tested.
namespace rgpe
{
    struct UserChord
    {
        Chord chord;                    // the chord RealGuitar plays this fingering for (type -1: unknown type)
        int realGuitarType = 0;         // RealGuitar's own type number, as in the file
        int position = 1;               // 1..4
        std::array<int, 6> fret { -1, -1, -1, -1, -1, -1 };   // string 1 (high E) first, -1 = not played

        bool known() const noexcept { return chord.type >= 0; }
    };

    struct UserChordBank
    {
        juce::String name;
        int flag = 1;                   // as in the file (1 in every file seen)
        std::vector<UserChord> chords;

        // The fingering for a chord in a position, or nullptr
        const UserChord* find (const Chord&, int position) const noexcept;
        // Adds the chord, or replaces the one for the same chord and position
        void set (const UserChord&);
        bool remove (const Chord&, int position);
    };

    struct UserChordLibrary
    {
        int version = 2;
        std::vector<UserChordBank> banks;
        juce::String defaultBank;       // empty when none is set
        juce::String error;             // why it couldn't be read (empty when fine)

        const UserChordBank* bank (const juce::String& name) const noexcept;
        UserChordBank* bank (const juce::String& name) noexcept;
    };

    // Copies a bank into a library (another instrument's): a bank with the same name gets the chords
    // merged in (added, or replacing the one for the same chord and position; its other chords stay),
    // else the bank is added.
    struct BankMerge { bool newBank = false; int added = 0, replaced = 0; };
    BankMerge mergeBank (UserChordLibrary& target, const UserChordBank& source);

    // The file's bytes for a library (the format read by readUserChords)
    juce::MemoryBlock writeUserChords (const UserChordLibrary&);

    // Writes the library to RealGuitar's file safely: the old file is copied to backupFolder first
    // (UserChords <date time>.kgl), the new one is written next to it and swapped in, then read back
    // and compared. Returns an empty string, or what went wrong (the old file stays then).
    juce::String saveUserChords (const UserChordLibrary&, const juce::File& target, const juce::File& backupFolder);

    // RealGuitar's type number for chordTypes()[type], -1 if none
    int realGuitarTypeNumber (int chordType) noexcept;

    UserChordLibrary readUserChords (const juce::MemoryBlock& fileData);
    UserChordLibrary readUserChords (const juce::File&);

    // The instruments whose user chords the plugin knows: 0 RealGuitar Classic, 1 RealGuitar Steel
    // String, 2 RealStrat. A bank id is "<prefix>:<bank name>" (classic, steel, strat).
    inline constexpr int numEditions = 3;
    juce::String editionName (int edition);            // "RealGuitar Classic", "RealGuitar Steel String", "RealStrat"
    juce::String editionPrefix (int edition);          // "classic", "steel", "strat"
    int editionOfBankId (const juce::String& bankId);  // from the prefix (Classic when unknown)
    juce::File userChordFile (int edition);

    // RealGuitar's chord type number -> index into chordTypes() (all 30 known, checked with RealGuitar
    // Classic). Any other number is recognised from the fingering when its notes match exactly one
    // type, else -1.
    int chordTypeFromRealGuitar (int realGuitarType, int root, const std::array<int, 6>& fret);

    // The voicing of a user chord: Bass I = its lowest string (as RealGuitar does), Bass II = the
    // next string up that it plays
    GuitarVoicing voicingOf (const UserChord&);

    // The fingering the plugin assumes RealGuitar plays: the bank's, or the plugin's own voicing
    GuitarVoicing chordVoicing (const Chord&, int position, const UserChordBank* bank);
}
