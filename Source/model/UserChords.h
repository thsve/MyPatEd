#pragma once

#include <array>
#include <vector>

#include <juce_core/juce_core.h>

#include "model/Chords.h"

// RealGuitar's User Chord banks (its Chord Editor), read-only: the plugin names notes and draws the
// Tab view with the fingering RealGuitar really plays for a chord.
//
// File: %APPDATA%\MusicLab\RealGuitar[Steel]\6\UserChords.kgl, little-endian, undocumented:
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
        std::vector<UserChord> chords;

        // The fingering for a chord in a position, or nullptr
        const UserChord* find (const Chord&, int position) const noexcept;
    };

    struct UserChordLibrary
    {
        std::vector<UserChordBank> banks;
        juce::String defaultBank;       // empty when none is set
        juce::String error;             // why it couldn't be read (empty when fine)

        const UserChordBank* bank (const juce::String& name) const noexcept;
    };

    UserChordLibrary readUserChords (const juce::MemoryBlock& fileData);
    UserChordLibrary readUserChords (const juce::File&);

    // Where RealGuitar keeps it: steel = RealGuitar Steel String, else Classic
    juce::File userChordFile (bool steel);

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
