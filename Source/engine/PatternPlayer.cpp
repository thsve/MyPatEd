#include "engine/PatternPlayer.h"

#include <algorithm>
#include <cmath>

namespace rgpe
{
    namespace
    {
        // A transport move larger than this (in pattern quarters) is a jump, not host jitter.
        // 0.002 quarters is about 50 samples at 120 BPM / 48 kHz.
        constexpr double jumpTolerance = 0.002;

        bool inMainZone (int note) noexcept
        {
            return note >= PatternPlayer::mainZoneLowest && note <= PatternPlayer::mainZoneHighest;
        }
    }

    //==========================================================================
    PlaySchedule PlaySchedule::fromRiff (const Riff& riff, int version)
    {
        PlaySchedule s;
        s.version = version;
        s.lengthTicks = juce::jmax (0, riff.lengthTicks);
        s.bpm = riff.bpm > 0.0 ? riff.bpm : 120.0;
        s.patternPosition = juce::jlimit (1, 4, riff.chordPosition);

        if (riff.hasLoopArea())
        {
            s.loopStart = riff.loopStart;
            s.loopEnd = riff.loopEnd;
        }

        const int count = juce::jmin ((int) riff.strokes.size(), maxStrokes);
        s.events.reserve ((size_t) count * 2);

        for (int i = 0; i < count; ++i)
        {
            const auto& st = riff.strokes[(size_t) i];

            if (st.muted || st.tick < 0 || st.tick >= s.lengthTicks || st.note < 0 || st.note > 127)
                continue;

            s.events.push_back ({ st.tick, i, st.note, juce::jlimit (1, 127, st.velocity) });
            s.events.push_back ({ juce::jmin (st.end(), s.lengthTicks), i, st.note, 0 });
        }

        for (const auto& c : riff.chords)
        {
            if (c.tick >= s.lengthTicks)
                continue;

            ChordSpan span { c.tick, juce::jmin (c.end(), s.lengthTicks) };
            span.position = riff.positionOf (c);
            for (auto n : keyboardNotes (c.chord))
                if (span.count < maxChordNotes)
                    span.notes[(size_t) span.count++] = (juce::int8) n;

            s.chords.push_back (span);
            s.chordChanges.push_back (span.tick);
            s.chordChanges.push_back (span.end);
        }

        std::sort (s.chordChanges.begin(), s.chordChanges.end());
        s.chordChanges.erase (std::unique (s.chordChanges.begin(), s.chordChanges.end()), s.chordChanges.end());

        std::stable_sort (s.events.begin(), s.events.end(), [] (const Event& a, const Event& b)
        {
            if (a.tick != b.tick)
                return a.tick < b.tick;

            const bool aOff = a.velocity == 0, bOff = b.velocity == 0;
            return aOff && ! bOff;   // note-offs first
        });

        return s;
    }

    int PlaySchedule::chordIndexAt (int tick) const noexcept
    {
        for (size_t i = 0; i < chords.size(); ++i)
            if (tick >= chords[i].tick && tick < chords[i].end)
                return (int) i;
        return -1;
    }

    //==========================================================================
    void PatternPlayer::setRiff (const Riff& riff)
    {
        schedules.getWriteBuffer() = PlaySchedule::fromRiff (riff, ++scheduleVersion);
        schedules.publish();
    }

    void PatternPlayer::queuePreview (int note, int velocity, const std::vector<int>& chordNotes, int position)
    {
        const auto scope = previewFifo.write (1);

        if (scope.blockSize1 > 0)
        {
            PreviewRequest r;
            r.note = note;
            r.velocity = juce::jlimit (1, 127, velocity);
            r.position = juce::jlimit (0, 4, position);
            for (auto n : chordNotes)
                if (r.chordCount < PlaySchedule::maxChordNotes && n >= 0 && n <= 127)
                    r.chord[(size_t) r.chordCount++] = (juce::int8) n;
            previewQueue[(size_t) scope.startIndex1] = r;
        }
    }

    bool PatternPlayer::inputChordActive() const noexcept
    {
        return std::any_of (held.begin(), held.end(), [] (auto h) { return h != 0; });
    }

    void PatternPlayer::releaseLaneChord (juce::MidiBuffer& out, int sample)
    {
        for (int n = 0; n < 128; ++n)
            if (laneOn[(size_t) n])
            {
                out.addEvent (juce::MidiMessage::noteOff (soundingChannel, n), sample);
                laneOn[(size_t) n] = false;
            }
    }

    bool PatternPlayer::sendPosition (int position, int sample, juce::MidiBuffer& out)
    {
        if (position < 1 || position == lastSentPosition)
            return false;

        out.addEvent (juce::MidiMessage::controllerEvent (soundingChannel, chordPositionCC, chordPositionCCValue (position)), sample);
        lastSentPosition = position;
        return true;
    }

    void PatternPlayer::syncLaneChord (const PlaySchedule& sched, int chordIndex, int sample, juce::MidiBuffer& out)
    {
        // The chord position first: the chord's own, or the pattern's (RealGuitar builds the chord with it)
        const bool positionChanged = sendPosition (chordIndex >= 0 && chordIndex < (int) sched.chords.size()
                                                       ? sched.chords[(size_t) chordIndex].position : sched.patternPosition,
                                                   sample, out);

        const bool sounding = std::any_of (laneOn.begin(), laneOn.end(), [] (bool b) { return b; });
        const bool wanted = chordIndex >= 0 && ! inputChordActive();

        // The same chord still held? Not when it was edited in place (other notes), and not after a new
        // position: RealGuitar builds the chord when the keys go down, so it is played again
        bool sameNotes = true;
        if (wanted && sounding && chordIndex < (int) sched.chords.size())
        {
            std::array<bool, 128> want {};
            const auto& c = sched.chords[(size_t) chordIndex];
            for (int i = 0; i < c.count; ++i)
                want[(size_t) c.notes[(size_t) i]] = true;
            sameNotes = want == laneOn;
        }

        if (chordIndex == laneChord && sounding == wanted && sameNotes && ! (positionChanged && sounding))
            return;

        releaseLaneChord (out, sample);
        laneChord = chordIndex;

        if (wanted && chordIndex < (int) sched.chords.size())
        {
            const auto& c = sched.chords[(size_t) chordIndex];
            for (int i = 0; i < c.count; ++i)
            {
                const int n = c.notes[(size_t) i];
                out.addEvent (juce::MidiMessage::noteOn (soundingChannel, n, (juce::uint8) 100), sample);
                laneOn[(size_t) n] = true;
            }
        }
    }

    void PatternPlayer::prepare (double newSampleRate)
    {
        sampleRate = newSampleRate > 0.0 ? newSampleRate : 44100.0;
        scratch.ensureSize (8192);

        refCount.fill (0);
        active.reset();
        wasRunning = false;
        ownWasPlaying = false;
        for (auto& p : previewOffs)
            p.note = -1;
        laneOn.fill (false);
        laneChord = -1;
    }

    //==========================================================================
    void PatternPlayer::stopStrokes (juce::MidiBuffer& out, int sample)
    {
        for (int n = 0; n < 128; ++n)
        {
            if (refCount[(size_t) n] > 0)
                out.addEvent (juce::MidiMessage::noteOff (soundingChannel, n), sample);

            refCount[(size_t) n] = 0;
        }

        active.reset();
    }

    void PatternPlayer::strokeOn (const PlaySchedule::Event& e, juce::int64 absTick, int sample, juce::MidiBuffer& out)
    {
        auto& count = refCount[(size_t) e.note];

        if (count > 0)
        {
            if (lastOnTick[(size_t) e.note] == absTick)   // doubled stroke: same note, same moment -> send once
            {
                ++count;
                active.set ((size_t) e.stroke);
                return;
            }

            out.addEvent (juce::MidiMessage::noteOff (soundingChannel, e.note), sample);   // overlap: retrigger
        }

        out.addEvent (juce::MidiMessage::noteOn (soundingChannel, e.note, (juce::uint8) e.velocity), sample);
        ++count;
        lastOnTick[(size_t) e.note] = absTick;
        active.set ((size_t) e.stroke);
    }

    void PatternPlayer::strokeOff (const PlaySchedule::Event& e, int sample, juce::MidiBuffer& out)
    {
        if (! active.test ((size_t) e.stroke))
            return;   // its note-on was before the start, or was already released

        active.reset ((size_t) e.stroke);
        auto& count = refCount[(size_t) e.note];

        if (count > 0 && --count == 0)
            out.addEvent (juce::MidiMessage::noteOff (soundingChannel, e.note), sample);
    }

    //==========================================================================
    void PatternPlayer::releaseLatched (juce::MidiBuffer& out, int sample, bool onlyReleasedKeys)
    {
        for (int n = mainZoneLowest; n <= mainZoneHighest; ++n)
        {
            for (int ch = 0; ch < 16; ++ch)
            {
                const auto bit = (juce::uint16) (1u << ch);

                if ((held[(size_t) n] & bit) == 0 || (onlyReleasedKeys && (keysDown[(size_t) n] & bit) != 0))
                    continue;

                out.addEvent (juce::MidiMessage::noteOff (ch + 1, n), sample);
                held[(size_t) n] = (juce::uint16) (held[(size_t) n] & ~bit);
            }
        }
    }

    void PatternPlayer::handleInput (const juce::MidiBuffer& in, bool latch, juce::MidiBuffer& out)
    {
        if (latchWasOn && ! latch)
            releaseLatched (out, 0, true);

        latchWasOn = latch;

        auto anyHeld = [this]
        {
            return std::any_of (held.begin(), held.end(), [] (auto h) { return h != 0; });
        };

        auto anyKeyDown = [this]
        {
            return std::any_of (keysDown.begin(), keysDown.end(), [] (auto k) { return k != 0; });
        };

        for (const auto m : in)
        {
            // Everything played into the track goes on to RealGuitar on the strokes' channel
            auto msg = m.getMessage();
            if (msg.getChannel() > 0)
                msg.setChannel (soundingChannel);
            const int s = m.samplePosition;

            if (msg.isNoteOnOrOff() && inMainZone (msg.getNoteNumber()))
            {
                const int n = msg.getNoteNumber();
                const auto bit = (juce::uint16) (1u << (msg.getChannel() - 1));

                if (msg.isNoteOn())
                {
                    // Latched chord and all keys up: this note starts a new chord
                    if (latch && ! anyKeyDown() && anyHeld())
                        releaseLatched (out, s, false);

                    if ((held[(size_t) n] & bit) != 0)   // still held (latched): restart it
                        out.addEvent (juce::MidiMessage::noteOff (msg.getChannel(), n), s);

                    keysDown[(size_t) n] = (juce::uint16) (keysDown[(size_t) n] | bit);
                    held[(size_t) n] = (juce::uint16) (held[(size_t) n] | bit);
                    out.addEvent (msg, s);
                }
                else
                {
                    keysDown[(size_t) n] = (juce::uint16) (keysDown[(size_t) n] & ~bit);

                    if (! latch)
                    {
                        held[(size_t) n] = (juce::uint16) (held[(size_t) n] & ~bit);
                        out.addEvent (msg, s);
                    }
                }

                continue;
            }

            if (msg.isAllNotesOff() || msg.isAllSoundOff())
            {
                const auto bit = (juce::uint16) (1u << (msg.getChannel() - 1));
                for (int n = 0; n < 128; ++n)
                {
                    keysDown[(size_t) n] = (juce::uint16) (keysDown[(size_t) n] & ~bit);
                    held[(size_t) n] = (juce::uint16) (held[(size_t) n] & ~bit);
                }
            }

            out.addEvent (msg, s);
        }

        publishHeld();
    }

    void PatternPlayer::publishHeld()
    {
        juce::uint64 lo = 0, hi = 0;

        for (int n = 0; n < 128; ++n)
            if (held[(size_t) n] != 0)
                (n < 64 ? lo : hi) |= (juce::uint64) 1 << (n & 63);

        heldLow.store (lo);
        heldHigh.store (hi);
    }

    //==========================================================================
    void PatternPlayer::handlePreviews (int numSamples, juce::MidiBuffer& out)
    {
        // New previews start at sample 0 of this block; then every pending note-off counts down
        const auto scope = previewFifo.read (previewFifo.getNumReady());

        auto play = [&] (int start, int size)
        {
            for (int i = start; i < start + size; ++i)
            {
                const auto req = previewQueue[(size_t) i];

                if (req.note < 0 || req.note > 127 || refCount[(size_t) req.note] > 0)
                    continue;   // the pattern is playing this stroke right now

                auto slot = std::find_if (previewOffs.begin(), previewOffs.end(), [] (const auto& p) { return p.note < 0; });

                if (slot == previewOffs.end())
                    continue;

                PendingOff pending;
                pending.note = req.note;
                pending.channel = soundingChannel;
                pending.samplesLeft = (int) (previewSeconds * sampleRate);

                // The chord position, then the chord with it, unless one is coming in or the pattern is playing
                if (! running.load() && req.position > 0)
                    sendPosition (req.position, 0, out);

                if (! running.load() && ! inputChordActive())
                    for (int k = 0; k < req.chordCount; ++k)
                    {
                        const int n = req.chord[(size_t) k];
                        if (laneOn[(size_t) n])
                            continue;
                        out.addEvent (juce::MidiMessage::noteOn (soundingChannel, n, (juce::uint8) 100), 0);
                        pending.chord[(size_t) pending.chordCount++] = (juce::int8) n;
                    }

                out.addEvent (juce::MidiMessage::noteOn (soundingChannel, req.note, (juce::uint8) req.velocity), 0);
                *slot = pending;
            }
        };

        play (scope.startIndex1, scope.blockSize1);
        play (scope.startIndex2, scope.blockSize2);

        for (auto& p : previewOffs)
        {
            if (p.note < 0)
                continue;

            if (p.samplesLeft < numSamples)
            {
                const int s = juce::jmax (0, p.samplesLeft);
                out.addEvent (juce::MidiMessage::noteOff (p.channel, p.note), s);
                for (int k = 0; k < p.chordCount; ++k)
                    out.addEvent (juce::MidiMessage::noteOff (p.channel, p.chord[(size_t) k]), s);
                p.note = -1;
                p.chordCount = 0;
            }
            else
            {
                p.samplesLeft -= numSamples;
            }
        }
    }

    void PatternPlayer::releaseAll (juce::MidiBuffer& out, int outChannel)
    {
        stopStrokes (out, 0);

        for (auto& p : previewOffs)
        {
            if (p.note >= 0)
            {
                out.addEvent (juce::MidiMessage::noteOff (p.channel, p.note), 0);
                for (int k = 0; k < p.chordCount; ++k)
                    out.addEvent (juce::MidiMessage::noteOff (p.channel, p.chord[(size_t) k]), 0);
            }

            p.note = -1;
            p.chordCount = 0;
        }

        releaseLaneChord (out, 0);
        laneChord = -1;
        releaseLatched (out, 0, false);
        publishHeld();
        soundingChannel = juce::jlimit (1, 16, outChannel);
        wasRunning = false;
        running.store (false);
    }

    //==========================================================================
    void PatternPlayer::process (const TransportInfo& host, const PlayerSettings& settings, int numSamples, juce::MidiBuffer& midi)
    {
        scratch.clear();
        const auto& sched = schedules.read();
        const int channel = juce::jlimit (1, 16, settings.outChannel);

        if (channel != soundingChannel)
        {
            stopStrokes (scratch, 0);
            releaseLaneChord (scratch, 0);
            laneChord = -1;
            lastSentPosition = -1;
            soundingChannel = channel;
        }

        if (sched.version != currentVersion)   // a new riff: what's sounding belongs to the old one
        {
            stopStrokes (scratch, 0);
            currentVersion = sched.version;
        }

        handleInput (midi, settings.latch, scratch);

        // A chord coming in from the track takes over from the chord lane while it's held
        if (inputChordActive())
            releaseLaneChord (scratch, 0);

        // Where are we? The host when it plays (and sync is on), else the own transport
        bool run = false, fromHost = false;
        double q0 = 0.0, quartersPerSample = 0.0;
        const double bpm = host.bpm > 0.0 ? host.bpm : (sched.bpm > 0.0 ? sched.bpm : settings.fallbackBpm);

        if (settings.sync && host.isPlaying)
        {
            run = true;
            fromHost = true;
            q0 = host.ppqPosition;
            quartersPerSample = bpm / 60.0 / sampleRate;
            ownWasPlaying = false;
        }
        else if (settings.ownPlay)
        {
            if (! ownWasPlaying)
                ownPpq = 0.0;

            ownWasPlaying = true;
            run = true;
            q0 = ownPpq;
            quartersPerSample = bpm / 60.0 / sampleRate;
            ownPpq += numSamples * quartersPerSample;
        }
        else
        {
            ownWasPlaying = false;
        }

        if (! run || numSamples <= 0)
        {
            if (wasRunning)
                stopStrokes (scratch, 0);

            releaseLaneChord (scratch, 0);
            laneChord = -1;
            lastSentPosition = -1;

            wasRunning = false;
            running.store (false);
            handlePreviews (numSamples, scratch);
            midi.swapWith (scratch);
            return;
        }

        const double speed = settings.speed > 0.0 ? settings.speed : 1.0;
        const double pt0 = q0 * speed;
        const double perSample = quartersPerSample * speed;   // pattern quarters per sample
        const double pt1 = pt0 + numSamples * perSample;

        // The part of the pattern that loops: the loop area for the own transport, else all of it
        const double tpq = ticksPerQuarter;
        const int L = sched.lengthTicks;
        int w0 = 0, w1 = L;

        if (! fromHost && sched.loopEnd > sched.loopStart)
        {
            w0 = juce::jlimit (0, L, sched.loopStart);
            w1 = juce::jlimit (w0, L, sched.loopEnd);
        }

        const bool sameWindow = w0 == windowStart && w1 == windowEnd;
        windowStart = w0;
        windowEnd = w1;

        const bool continuous = wasRunning && sameWindow && std::abs (pt0 - expectedPos) <= jumpTolerance;

        if (wasRunning && ! continuous)
            stopStrokes (scratch, 0);   // locate or loop in the host, or a new loop area

        wasRunning = true;
        running.store (true);
        expectedPos = pt1;

        // The block covers the ticks whose nearest sample is 0 .. numSamples-1: from half a sample
        // before its start to half a sample before its end. An event exactly on a block boundary
        // therefore lands at sample 0 of the later block, never twice and never lost.
        // Positions below are in "loop time": ticks since the start, counting the loop's length.
        const double loopLength = w1 - w0;
        const double b = (pt0 + (numSamples - 0.5) * perSample) * tpq;
        double a = continuous ? nextFromTick : (pt0 - 0.5 * perSample) * tpq;

        if (loopLength > 0.0 && (! sched.events.empty() || ! sched.chords.empty()) && b > 0.0 && a < b)
        {
            a = juce::jmax (0.0, a);

            auto sampleFor = [&] (double loopTick)
            {
                return juce::jlimit (0, numSamples - 1, (int) std::llround ((loopTick / tpq - pt0) / perSample));
            };

            auto byTick = [] (const PlaySchedule::Event& e, double t) { return (double) e.tick < t; };
            const auto first = std::lower_bound (sched.events.begin(), sched.events.end(), (double) w0, byTick);
            const auto last  = std::lower_bound (first, sched.events.end(), (double) w1, byTick);   // offs at w1 excluded

            auto cycle = (juce::int64) std::floor (a / loopLength);
            double pos = a;

            while (pos < b)
            {
                const double cycleStart = (double) cycle * loopLength;

                // At the loop point: end everything of the previous pass (also its note-offs at w1)
                if (cycle >= 1 && pos == cycleStart)
                    stopStrokes (scratch, sampleFor (cycleStart));

                if (! settings.loop && cycle >= 1)
                    break;

                const double segEnd = juce::jmin (b, cycleStart + loopLength);
                const double lo = w0 + (pos - cycleStart);
                const double hi = w0 + (segEnd - cycleStart);

                // Chord lane: the chord at the start of the segment, then each change in order with the
                // strokes (a change comes before a stroke at the same tick, so RealGuitar has the chord)
                syncLaneChord (sched, sched.chordIndexAt ((int) std::ceil (lo - 1.0e-9)), sampleFor (pos), scratch);
                auto change = std::upper_bound (sched.chordChanges.begin(), sched.chordChanges.end(), (int) std::ceil (lo - 1.0e-9));

                auto applyChangesUpTo = [&] (double tick)
                {
                    for (; change != sched.chordChanges.end() && (double) *change <= tick && (double) *change < hi; ++change)
                        syncLaneChord (sched, sched.chordIndexAt (*change), sampleFor (cycleStart + (*change - w0)), scratch);
                };

                for (auto it = std::lower_bound (first, last, lo, byTick); it != last && (double) it->tick < hi; ++it)
                {
                    applyChangesUpTo (it->tick);

                    const double loopTick = cycleStart + (it->tick - w0);
                    const int sample = sampleFor (loopTick);

                    if (it->velocity == 0)
                        strokeOff (*it, sample, scratch);
                    else
                        strokeOn (*it, (juce::int64) loopTick, sample, scratch);
                }

                applyChangesUpTo (hi);

                pos = segEnd;

                if (segEnd < cycleStart + loopLength)
                    break;

                ++cycle;
            }
        }

        nextFromTick = b;

        if (loopLength > 0.0)
        {
            const double p = juce::jmax (0.0, b);
            patternTick.store (w0 + (settings.loop ? std::fmod (p, loopLength) : juce::jmin (p, loopLength)));
            finished.store (! settings.loop && p >= loopLength);
        }

        handlePreviews (numSamples, scratch);
        midi.swapWith (scratch);
    }
}
