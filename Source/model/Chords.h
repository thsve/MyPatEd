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

    // ---- Keys and scales. keyIndex = scale * 12 + tonic (pitch class), so 0..11 are the major
    // keys (C, Db, D, ...) and 12..23 the natural minor keys (Cm, C#m, ...) as in a MIDI key signature.
    // Scales: 0 major, 1 natural minor, 2 harmonic minor, 3 melodic minor, 4 Dorian, 5 Phrygian,
    // 6 Lydian, 7 Mixolydian, 8 Locrian.
    inline constexpr int numScales = 9;
    inline constexpr int numKeys = numScales * 12;
    juce::String scaleName (int scale);                       // "Natural minor", "Dorian", ...
    const std::array<int, 7>& scaleSteps (int scale);         // semitones above the tonic
    int keyIndexFromSignature (int sharpsOrFlats, bool minor); // 0..23
    // The key signature that spells the key (modes: their parent major's), minor = a minor third
    void keySignatureFromIndex (int keyIndex, int& sharpsOrFlats, bool& minor);
    juce::String keyName (int keyIndex);       // short, for the Key box: "C", "Am", "Am harm", "D dor"
    juce::String keyFullName (int keyIndex);   // "A natural minor", "D Dorian"
    bool keyUsesFlats (int sharpsOrFlats) noexcept;

    // ---- Scale awareness
    // The scale's own chords for the chord picker: the triad on each degree (a diminished one as
    // m7(b5), or dim7 when that is in the scale; augmented as aug), plus V7 when V is major and
    // its seventh is in the scale. C major: C Dm Em F G Am Bm7(b5) G7.
    std::vector<Chord> keyChords (int keyIndex);
    // The chord's degree, numbered from the major scale on the tonic: "I", "vi", "V7", "iiø",
    // "bVII", "vii°7" ... (in A natural minor C is bIII, as usual for modes and pop)
    juce::String chordDegree (const Chord&, int keyIndex);
    // All its notes (and a slash bass) in the scale
    bool chordInKey (const Chord&, int keyIndex);
}
