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

        const int count = juce::jmin ((int) riff.strokes.size(), maxStrokes);
        s.events.reserve ((size_t) count * 2);

        for (int i = 0; i < count; ++i)
        {
            const auto& st = riff.strokes[(size_t) i];

            if (st.tick < 0 || st.tick >= s.lengthTicks || st.note < 0 || st.note > 127)
                continue;

            s.events.push_back ({ st.tick, i, st.note, juce::jlimit (1, 127, st.velocity) });
            s.events.push_back ({ juce::jmin (st.end(), s.lengthTicks), i, st.note, 0 });
        }

        std::stable_sort (s.events.begin(), s.events.end(), [] (const Event& a, const Event& b)
        {
            if (a.tick != b.tick)
                return a.tick < b.tick;

            const bool aOff = a.velocity == 0, bOff = b.velocity == 0;
            return aOff && ! bOff;   // note-offs first
        });

        return s;
    }

    //==========================================================================
    void PatternPlayer::setRiff (const Riff& riff)
    {
        schedules.getWriteBuffer() = PlaySchedule::fromRiff (riff, ++scheduleVersion);
        schedules.publish();
    }

    void PatternPlayer::queuePreview (int note, int velocity)
    {
        const auto scope = previewFifo.write (1);

        if (scope.blockSize1 > 0)
            previewQueue[(size_t) scope.startIndex1] = { note, juce::jlimit (1, 127, velocity) };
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
            const auto& msg = m.getMessage();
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

                out.addEvent (juce::MidiMessage::noteOn (soundingChannel, req.note, (juce::uint8) req.velocity), 0);
                *slot = { req.note, soundingChannel, (int) (previewSeconds * sampleRate) };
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
                out.addEvent (juce::MidiMessage::noteOff (p.channel, p.note), juce::jmax (0, p.samplesLeft));
                p.note = -1;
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
                out.addEvent (juce::MidiMessage::noteOff (p.channel, p.note), 0);

            p.note = -1;
        }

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
            soundingChannel = channel;
        }

        if (sched.version != currentVersion)   // a new riff: what's sounding belongs to the old one
        {
            stopStrokes (scratch, 0);
            currentVersion = sched.version;
        }

        handleInput (midi, settings.latch, scratch);

        // Where are we? The host when it plays (and sync is on), else the own transport
        bool run = false;
        double q0 = 0.0, quartersPerSample = 0.0;
        const double bpm = host.bpm > 0.0 ? host.bpm : (sched.bpm > 0.0 ? sched.bpm : settings.fallbackBpm);

        if (settings.sync && host.isPlaying)
        {
            run = true;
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

        const bool continuous = wasRunning && std::abs (pt0 - expectedPos) <= jumpTolerance;

        if (wasRunning && ! continuous)
            stopStrokes (scratch, 0);   // locate or loop in the host

        wasRunning = true;
        running.store (true);
        expectedPos = pt1;

        // The block covers the pattern ticks whose nearest sample is 0 .. numSamples-1: from half a
        // sample before its start to half a sample before its end. An event exactly on a block
        // boundary therefore lands at sample 0 of the later block, never twice and never lost.
        const double tpq = ticksPerQuarter;
        const double L = sched.lengthTicks;
        const double b = (pt0 + (numSamples - 0.5) * perSample) * tpq;
        double a = continuous ? nextFromTick : (pt0 - 0.5 * perSample) * tpq;

        if (L > 0.0 && ! sched.events.empty() && b > 0.0 && a < b)
        {
            a = juce::jmax (0.0, a);

            auto sampleFor = [&] (double absTick)
            {
                return juce::jlimit (0, numSamples - 1, (int) std::llround ((absTick / tpq - pt0) / perSample));
            };

            // Note-offs that fall exactly on the loop point (tick == L) sit at the end of the list
            const auto endOffs = std::lower_bound (sched.events.begin(), sched.events.end(), sched.lengthTicks,
                                                   [] (const PlaySchedule::Event& e, int t) { return e.tick < t; });

            auto cycle = (juce::int64) std::floor (a / L);
            double pos = a;

            while (pos < b)
            {
                const double cycleStart = (double) cycle * L;

                // At a loop point: end the previous pass (its offs at tick L, then anything still ringing)
                if (cycle >= 1 && pos == cycleStart)
                {
                    const int s = sampleFor (cycleStart);

                    for (auto it = endOffs; it != sched.events.end(); ++it)
                        strokeOff (*it, s, scratch);

                    stopStrokes (scratch, s);
                }

                if (! settings.loop && cycle >= 1)
                    break;

                const double segEnd = juce::jmin (b, cycleStart + L);
                const double lo = pos - cycleStart;
                const double hi = segEnd - cycleStart;

                auto it = std::lower_bound (sched.events.begin(), endOffs, lo,
                                            [] (const PlaySchedule::Event& e, double t) { return (double) e.tick < t; });

                for (; it != endOffs && (double) it->tick < hi; ++it)
                {
                    const double absTick = cycleStart + it->tick;
                    const int sample = sampleFor (absTick);

                    if (it->velocity == 0)
                        strokeOff (*it, sample, scratch);
                    else
                        strokeOn (*it, (juce::int64) absTick, sample, scratch);
                }

                pos = segEnd;

                if (segEnd < cycleStart + L)
                    break;

                ++cycle;
            }
        }

        nextFromTick = b;

        if (L > 0.0)
        {
            const double p = juce::jmax (0.0, b);
            patternTick.store (settings.loop ? std::fmod (p, L) : juce::jmin (p, L));
            finished.store (! settings.loop && p >= L);
        }

        handlePreviews (numSamples, scratch);
        midi.swapWith (scratch);
    }
}
