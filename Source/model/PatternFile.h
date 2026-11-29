#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include "model/Riff.h"

// Reading and writing RealGuitar pattern files (Standard MIDI Files with Stroke Map notes).
// Factory files are format 1 with 2 tracks: track 1 has tempo, time signature and key; track 2 has
// the notes, with note-offs sent as note-on velocity 0. Written files use the same layout.
namespace rgpe
{
    struct PatternReadResult
    {
        bool ok = false;
        juce::String error;          // set when ok is false
        Riff riff;

        int fileFormat = -1;         // 0, 1 or 2
        int fileTracks = 0;
        int skippedNotes = 0;        // notes outside the Stroke Map (dropped)
        int unmatchedNotes = 0;      // note-ons without a note-off (they last to the end)
        juce::StringArray warnings;
    };

    PatternReadResult readPattern (juce::InputStream& in);
    PatternReadResult readPattern (const juce::File& file);   // the riff gets the file name if the file has none

    // Writes the riff. ppq = 0 picks the riff's source resolution if every event fits it exactly,
    // else the first of 480, 960, 1920 that does. With includeChordNotes, the chord lane is also
    // written as notes in RealGuitar's chord zone (channel 1), so the file alone drives RealGuitar
    // from a DAW track ("Export with chords"); such a file isn't a plain pattern any more.
    bool writePattern (const Riff& riff, juce::OutputStream& out, int ppq = 0, bool includeChordNotes = false);
    bool writePattern (const Riff& riff, const juce::File& file, int ppq = 0, bool includeChordNotes = false);

    // The resolution writePattern would use for ppq = 0
    int choosePpq (const Riff& riff);
}
