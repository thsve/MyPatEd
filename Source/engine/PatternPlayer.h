#pragma once

#include <array>
#include <atomic>
#include <bitset>
#include <vector>

#include <juce_audio_basics/juce_audio_basics.h>

#include "engine/TripleBuffer.h"
#include "model/Riff.h"

namespace rgpe
{
    struct TransportInfo
    {
        bool isPlaying = false;
        double ppqPosition = 0.0;   // quarter notes since the song start
        double bpm = 120.0;         // <= 0: unknown
    };

    struct PlayerSettings
    {
        bool sync = true;           // follow the host's transport
        bool loop = true;           // repeat the pattern; off = play it once
        bool latch = false;         // keep the last chord after its keys are released
        bool ownPlay = false;       // the plugin's own Play button (used when the host isn't playing, or sync is off)
        double speed = 1.0;         // 0.5, 1 or 2
        int outChannel = 1;         // every stroke goes out on this channel
        double fallbackBpm = 120.0; // own transport tempo when the host reports none
    };

    // The riff as a play list: note-on / note-off events in pattern ticks, sorted
    // (at equal ticks: note-offs first). Built on the message thread.
    struct PlaySchedule
    {
        struct Event
        {
            int tick;
            int stroke;     // index, for pairing an off with its own on
            int note;
            int velocity;   // 0 = note-off
        };

        std::vector<Event> events;
        int lengthTicks = 0;
        int version = 0;
        double bpm = 120.0;
        int loopStart = 0, loopEnd = 0;   // the riff's loop area (own transport only); 0, 0 = none

        // The chord lane: the keyboard notes of each chord, and every tick where the chord changes
        static constexpr int maxChordNotes = 8;
        struct ChordSpan
        {
            int tick, end;
            std::array<juce::int8, maxChordNotes> notes {};
            int count = 0;
            int position = 1;             // RealGuitar chord position for it (1..5), sent as CC 111
        };
        int patternPosition = 1;          // used where no chord has its own
        std::vector<ChordSpan> chords;
        std::vector<int> chordChanges;    // sorted, unique
        int chordIndexAt (int tick) const noexcept;

        static constexpr int maxStrokes = 4096;
        static PlaySchedule fromRiff (const Riff&, int version);
    };

    // Plays the riff into RealGuitar: sample-accurate strokes on one channel, following the host
    // (or its own transport, which loops the riff's loop area when it has one), looped; passes
    // incoming MIDI through, with optional chord latch. Muted strokes aren't played.
    // Never leaves a note hanging: stop, transport jumps, a new riff, the loop end and bypass all
    // release what is sounding.
    class PatternPlayer
    {
    public:
        // Message thread
        void setRiff (const Riff& riff);
        // One stroke now, ~1/4 s long (the "feedback" click). With chord notes, the chord is held with
        // it (when nothing is playing and no chord comes in from the track), so RealGuitar can sound it.
        // position: RealGuitar chord position to set first (1..5; 0 = leave it)
        void queuePreview (int note, int velocity, const std::vector<int>& chordNotes = {}, int position = 0);

        // Audio thread. midi holds the incoming events and is replaced by the output.
        void prepare (double sampleRate);
        void process (const TransportInfo& host, const PlayerSettings& settings, int numSamples, juce::MidiBuffer& midi);

        // Releases every stroke, preview and latched chord note, at sample 0 (audio thread; bypass)
        void releaseAll (juce::MidiBuffer& out, int outChannel);

        // For the editor (any thread)
        bool isRunning() const noexcept               { return running.load(); }
        double getPatternTick() const noexcept        { return patternTick.load(); }
        bool hasFinished() const noexcept             { return finished.load(); }   // loop off: reached the end
        // Notes being held for RealGuitar's chord (incoming, plus latched): bits 0..63 and 64..127
        std::array<juce::uint64, 2> getHeldChord() const noexcept { return { heldLow.load(), heldHigh.load() }; }

        static constexpr int mainZoneLowest = 40, mainZoneHighest = 83;
        static constexpr double previewSeconds = 0.25;

    private:
        void handleInput (const juce::MidiBuffer& in, bool latch, juce::MidiBuffer& out);
        void releaseLatched (juce::MidiBuffer& out, int sample, bool onlyReleasedKeys);
        void stopStrokes (juce::MidiBuffer& out, int sample);
        void strokeOn (const PlaySchedule::Event&, juce::int64 absTick, int sample, juce::MidiBuffer& out);
        void strokeOff (const PlaySchedule::Event&, int sample, juce::MidiBuffer& out);
        void handlePreviews (int numSamples, juce::MidiBuffer& out);
        bool inputChordActive() const noexcept;
        void releaseLaneChord (juce::MidiBuffer& out, int sample);
        void syncLaneChord (const PlaySchedule&, int chordIndex, int sample, juce::MidiBuffer& out);
        bool sendPosition (int position, int sample, juce::MidiBuffer& out);   // true if sent
        int lastSentPosition = -1;   // chord position last sent to RealGuitar (-1: send again)
        void publishHeld();

        juce::MidiBuffer scratch;                // output being built (capacity kept between blocks)

        TripleBuffer<PlaySchedule> schedules;   // message thread -> audio thread
        int scheduleVersion = 0;                 // message thread
        int currentVersion = -1;                 // audio thread

        double sampleRate = 44100.0;

        // Strokes sounding on the output channel
        std::array<int, 128> refCount {};
        std::array<juce::int64, 128> lastOnTick {};
        std::bitset<PlaySchedule::maxStrokes> active;
        int soundingChannel = 1;

        // Transport
        bool wasRunning = false;
        double expectedPos = 0.0;    // pattern quarters expected at the next block start
        double nextFromTick = 0.0;   // loop-time tick where the next block continues
        int windowStart = -1, windowEnd = -1;   // the part of the pattern that loops (last block)
        bool ownWasPlaying = false;
        double ownPpq = 0.0;

        // Chord input: keys physically down, and notes held for RealGuitar (bit = channel - 1)
        std::array<juce::uint16, 128> keysDown {};
        std::array<juce::uint16, 128> held {};
        bool latchWasOn = false;

        // The chord lane's chord being held for RealGuitar (on the output channel)
        int laneChord = -1;                      // index into the schedule's chords, -1 = none
        std::array<bool, 128> laneOn {};

        // Previews: requests from the message thread, and their pending note-offs
        struct PreviewRequest
        {
            int note = -1, velocity = 100;
            std::array<juce::int8, PlaySchedule::maxChordNotes> chord {};
            int chordCount = 0;
            int position = 0;
        };
        juce::AbstractFifo previewFifo { 32 };
        std::array<PreviewRequest, 32> previewQueue {};
        struct PendingOff
        {
            int note = -1, channel = 1, samplesLeft = 0;
            std::array<juce::int8, PlaySchedule::maxChordNotes> chord {};
            int chordCount = 0;
        };
        std::array<PendingOff, 16> previewOffs {};

        std::atomic<bool> running { false }, finished { false };
        std::atomic<double> patternTick { 0.0 };
        std::atomic<juce::uint64> heldLow { 0 }, heldHigh { 0 };
    };
}
