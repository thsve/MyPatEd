#pragma once

#include <vector>

#include <juce_data_structures/juce_data_structures.h>

#include "model/Chords.h"

// A riff: one RealGuitar pattern being edited. Times are in ticks of ticksPerQuarter, which divides
// exactly into every resolution found in the factory library (120, 192, 384 and 480).
namespace rgpe
{
    inline constexpr int ticksPerQuarter = 1920;

    struct Stroke
    {
        int tick = 0;           // start
        int length = 0;         // ticks, > 0
        int note = 17;          // Stroke Map note 1..22
        int velocity = 100;     // 1..127
        int channel = 1;        // 1..16; factory files use 1..4 (see PLAN.md, open questions)
        bool muted = false;     // Mute tool: kept in the riff but not played, and left out of saved files

        int end() const noexcept { return tick + length; }
        bool operator== (const Stroke&) const = default;
    };

    // A chord in the chord lane: sent to RealGuitar while it lasts (unless chords come in from the track)
    struct ChordEvent
    {
        int tick = 0;
        int length = 4 * ticksPerQuarter;
        Chord chord;
        int position = 0;        // RealGuitar chord position for this chord: 0 = the pattern's, 1..4 = I..IV

        int end() const noexcept { return tick + length; }
        bool operator== (const ChordEvent&) const = default;
    };

    // Controllers kept as they are (the factory library only has CC7)
    struct ControlEvent
    {
        int tick = 0;
        int channel = 1;
        int controller = 7;
        int value = 0;

        bool operator== (const ControlEvent&) const = default;
    };

    struct Riff
    {
        juce::String name;
        int timeSigNumerator = 4;
        int timeSigDenominator = 4;
        int lengthTicks = 4 * ticksPerQuarter;   // one bar of 4/4
        double bpm = 120.0;                      // from the file; informational (playback follows the host)
        bool hasKey = false;
        int keySharpsOrFlats = 0;                // -7..7  } the key signature: follows keyTonic/keyScale
        bool keyIsMinor = false;                 //        } (set them with setKeyIndex)
        int keyTonic = 0;                        // pitch class
        int keyScale = 0;                        // 0 major, 1 natural minor ... (see Chords.h)
        int sourcePpq = 0;                       // resolution of the file it came from (0 = new riff)
        int loopStart = 0, loopEnd = 0;          // loop area for the plugin's own Play (end <= start: the whole pattern)
        int chordPosition = 1;                   // RealGuitar chord position: 1..4 = I..IV (sent as CC 111)

        std::vector<Stroke> strokes;             // sorted by tick, then note
        std::vector<ControlEvent> controls;      // sorted by tick
        std::vector<ChordEvent> chords;          // chord lane, sorted by tick, not overlapping

        // The key as Chords.h numbers it (scale * 12 + tonic), -1 = no key
        int keyIndex() const noexcept { return hasKey ? keyScale * 12 + keyTonic : -1; }
        void setKeyIndex (int keyIndex);   // < 0: no key

        // The chord at a tick (nullptr if none)
        const ChordEvent* chordAt (int tick) const noexcept;

        // A chord's position (its own, or the pattern's): 1..5
        int positionOf (const ChordEvent& c) const noexcept { return c.position > 0 ? c.position : chordPosition; }

        int barLengthTicks() const noexcept;
        int numBars() const noexcept;            // rounded up
        bool hasLoopArea() const noexcept { return loopEnd > loopStart && (loopStart > 0 || loopEnd < lengthTicks); }
        void sortEvents();

        bool operator== (const Riff&) const = default;
    };

    // Plugin state: a "RIFF" ValueTree with "STROKE" and "CC" children
    juce::ValueTree riffToValueTree (const Riff&);
    Riff riffFromValueTree (const juce::ValueTree&);

    namespace riffstate
    {
        inline const juce::Identifier type { "RIFF" };
    }
}
