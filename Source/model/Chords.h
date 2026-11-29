#pragma once

#include <array>
#include <optional>
#include <vector>

#include <juce_core/juce_core.h>

// Chords for the chord lane: the 30 chord types RealGuitar detects (manual, Chord Map p. 54),
// chord symbols, the keyboard notes sent to RealGuitar, and the guitar voicing used to name the
// notes of String 1-4 and Bass I/II strokes. No GUI; unit-tested.
namespace rgpe
{
    struct ChordType
    {
        const char* suffix;              // "", "m7", "7(b9)", ...
        std::vector<int> intervals;      // semitones above the root (9ths as 14, 11ths as 17, 13ths as 21)
    };

    const std::vector<ChordType>& chordTypes();   // 30 entries; index 0 = major
    int findChordType (const juce::String& suffix); // -1 if unknown; accepts common spellings (min, -, M7, °7, +, ...)

    struct Chord
    {
        int root = 0;        // pitch class 0..11 (C = 0)
        int type = 0;        // index into chordTypes()
        int bass = -1;       // slash bass pitch class, -1 = none (the root)

        int bassClass() const noexcept { return bass >= 0 ? bass : root; }
        std::vector<int> pitchClasses() const;   // root first
        bool operator== (const Chord&) const = default;
    };

    juce::String pitchClassName (int pc, bool flats);
    juce::String chordName (const Chord&, bool flats);           // "Am7/G"
    std::optional<Chord> parseChord (const juce::String& symbol); // "Am7/G", "Bb", "F#m7b5", "Cmaj7", "D/F#"

    // The notes sent to RealGuitar's Main zone (E1..B4): the root position chord with its root in
    // E2..D#3; for a slash chord the bass note an octave or so below (needs RealGuitar's Chord/Bass mode)
    std::vector<int> keyboardNotes (const Chord&);

    // A guitar voicing in RealGuitar's chord position I (highest note E3..G#3): frets per string,
    // index 0 = string 1 (high E) ... 5 = string 6 (low E), -1 = not played. Bass I / Bass II are the
    // root (or slash bass) and the alternate bass, as strings 4..6 play them.
    struct GuitarVoicing
    {
        std::array<int, 6> fret { -1, -1, -1, -1, -1, -1 };
        int bass1String = 6, bass1Fret = 0;
        int bass2String = 5, bass2Fret = 0;

        static int openStringPitch (int string) noexcept;   // 1..6 -> MIDI (string 6 = 40, E1 in RealGuitar's names)
        int pitchOfString (int string) const noexcept;      // -1 if not played
        int bass1Pitch() const noexcept { return openStringPitch (bass1String) + bass1Fret; }
        int bass2Pitch() const noexcept { return openStringPitch (bass2String) + bass2Fret; }
        juce::String shape() const;                          // "x32010" (string 6 first, like chord charts)
    };

    // position: RealGuitar's chord position 1..4 (I: highest note E3..G#3, II: G3..B3, III: A#3..D4,
    // IV: C#4..F4). Position I is the verified one (check sheet); II-IV search higher up the neck.
    GuitarVoicing guitarVoicing (const Chord&, int position = 1);

    // RealGuitar's chord position names and its CC 111 values (manual, MIDI CC automation map):
    // 0-15 I, 16-47 II, 48-79 III, 80-111 IV (112-127 Kbd isn't offered)
    inline constexpr int chordPositionCC = 111;
    int chordPositionCCValue (int position) noexcept;   // 1..4
    juce::String chordPositionName (int position);      // "I" .. "IV" (0: "Pattern")
    // The position used for names and the Tab view (1..4)
    inline int namingPosition (int position) noexcept   { return position >= 1 && position <= 4 ? position : 1; }

    // The pitch, string and fret a String 1-4 or Bass I/II stroke (notes 13..8) plays for a voicing.
    // nullopt for other strokes or a string the voicing doesn't use.
    struct StrokePitch { int pitch; int string; int fret; };
    std::optional<StrokePitch> strokePitch (int strokeNote, const GuitarVoicing&);

    // ---- Keys: 0..11 major (C, Db, D, ...), 12..23 minor (Cm, C#m, ...)
    int keyIndexFromSignature (int sharpsOrFlats, bool minor);
    void keySignatureFromIndex (int keyIndex, int& sharpsOrFlats, bool& minor);
    juce::String keyName (int keyIndex);
    bool keyUsesFlats (int sharpsOrFlats) noexcept;
}
