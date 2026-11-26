#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

namespace rgpe
{
    struct TransportInfo
    {
        bool isPlaying = false;
        double ppqPosition = 0.0;   // quarter notes since the song start
        double bpm = 120.0;
    };

    // Phase 0 routing test: while the host plays, holds a C chord in RealGuitar's Main zone and sends
    // a full downstrum on every beat and a full upstrum on every "and". Everything is released when
    // the host stops, the test is switched off, or the transport jumps.
    class TestStrummer
    {
    public:
        static constexpr int chordNotes[] { 48, 52, 55 };   // C2 E2 G2
        static constexpr double strokeLengthQuarters = 0.25;
        static constexpr juce::uint8 velocity = 100;

        void process (bool enabled, const TransportInfo& transport, int numSamples, double sampleRate,
                      int channel, juce::MidiBuffer& out);

        // Releases everything that is sounding, at sample 0
        void releaseAll (int channel, juce::MidiBuffer& out);

        bool isChordHeld() const noexcept { return chordOn; }

    private:
        bool chordOn = false;
        int sounding = -1;              // stroke note still on, or -1
        double strokeOffPpq = 0.0;
        double lastEndPpq = -1.0;       // ppq at the end of the previous block, to spot jumps
    };
}
