#include <juce_audio_basics/juce_audio_basics.h>

#include <vector>

#include "engine/PatternPlayer.h"
#include "model/Chords.h"

using namespace rgpe;

namespace
{
    constexpr double sr = 48000.0;            // at 120 BPM: a quarter = 24000 samples
    constexpr int q = ticksPerQuarter;
    constexpr int samplesPerQuarter = 24000;

    struct Ev
    {
        juce::int64 time;   // absolute sample
        bool on;
        int note, velocity, channel;
    };

    // One bar of 4/4: Bass I on 1, full down on 2, full up on 2+, muted down on 3, string 1 on 4
    Riff oneBar()
    {
        Riff r;
        r.lengthTicks = 4 * q;
        r.strokes = { { 0,         q / 2, 9,  100, 1 },
                      { q,         q / 4, 17, 96,  1 },
                      { q + q / 2, q / 4, 18, 80,  1 },
                      { 2 * q,     q / 4, 19, 70,  1 },
                      { 3 * q,     q,     13, 64,  1 } };   // ends exactly at the loop point
        return r;
    }

    // Drives a player like a host: blocks of blockSize, transport from a function of the block start
    struct Rig
    {
        PatternPlayer player;
        PlayerSettings settings;
        std::vector<Ev> events;
        juce::int64 now = 0;

        Rig() { player.prepare (sr); }

        void run (int blocks, int blockSize, std::function<TransportInfo (juce::int64)> transport,
                  std::function<void (juce::int64, juce::MidiBuffer&)> input = {})
        {
            for (int i = 0; i < blocks; ++i)
            {
                juce::MidiBuffer midi;
                if (input)
                    input (now, midi);

                player.process (transport (now), settings, blockSize, midi);

                for (const auto m : midi)
                {
                    const auto& msg = m.getMessage();
                    if (msg.isNoteOnOrOff())
                        events.push_back ({ now + m.samplePosition, msg.isNoteOn(), msg.getNoteNumber(),
                                            msg.isNoteOn() ? (int) msg.getVelocity() : 0, msg.getChannel() });
                }

                now += blockSize;
            }
        }

        static TransportInfo playingFrom (juce::int64 sample, double startPpq = 0.0)
        {
            return { true, startPpq + (double) sample / samplesPerQuarter, 120.0 };
        }

        int count (bool on, int note = -1) const
        {
            int n = 0;
            for (const auto& e : events)
                if (e.on == on && (note < 0 || e.note == note))
                    ++n;
            return n;
        }

        // Every note-on has a later note-off and nothing is left sounding
        bool balanced() const
        {
            std::array<int, 128> sounding {};
            for (const auto& e : events)
                sounding[(size_t) e.note] += e.on ? 1 : -1;
            for (auto s : sounding)
                if (s != 0)
                    return false;
            return true;
        }
    };
}

class PatternPlayerTests final : public juce::UnitTest
{
public:
    PatternPlayerTests() : juce::UnitTest ("Pattern player", "MyPatEd") {}

    void runTest() override
    {
        beginTest ("Host sync: strokes at the right samples, looped, for any block size");
        {
            for (int blockSize : { 1, 64, 480, 512, 6000, 24000, 50000 })
            {
                Rig rig;
                rig.player.setRiff (oneBar());
                const int total = 2 * 4 * samplesPerQuarter;   // two bars
                rig.run (total / blockSize, blockSize, [] (auto s) { return Rig::playingFrom (s); });
                if (const int rest = total % blockSize; rest > 0)
                    rig.run (1, rest, [] (auto s) { return Rig::playingFrom (s); });

                const juce::String bs = "block " + juce::String (blockSize);
                expectEquals (rig.count (true), 10, bs);              // 5 strokes x 2 bars

                // String 1 ends exactly at the end of bar 2: its note-off is due at the next block's
                // sample 0, right before bar 3's Bass I. Then stop, which releases Bass I.
                rig.run (1, 10, [] (auto s) { return Rig::playingFrom (s); });
                bool offThenOn = false;
                for (size_t i = 0; i + 1 < rig.events.size(); ++i)
                    if (! rig.events[i].on && rig.events[i].note == 13 && rig.events[i].time == total)
                        offThenOn = rig.events[i + 1].on && rig.events[i + 1].note == 9 && rig.events[i + 1].time == total;
                expect (offThenOn, bs + ": bar 2 ends and bar 3 starts on time");

                rig.run (1, 10, [] (auto) { return TransportInfo {}; });
                expect (rig.balanced(), bs + ": balanced");

                std::vector<juce::int64> ons;
                for (const auto& e : rig.events)
                    if (e.on && e.time < total)
                        ons.push_back (e.time);

                const std::vector<juce::int64> expected { 0, 24000, 36000, 48000, 72000, 96000, 120000, 132000, 144000, 168000 };
                expect (ons == expected, bs + ": note-on times");

                // String 1 (ends at the loop point) is off exactly where bar 2 starts, before Bass I
                bool found = false;
                for (size_t i = 0; i + 1 < rig.events.size(); ++i)
                    if (! rig.events[i].on && rig.events[i].note == 13 && rig.events[i].time == 96000)
                        found = rig.events[i + 1].on && rig.events[i + 1].note == 9 && rig.events[i + 1].time == 96000;
                expect (found, bs + ": off at the loop point comes first");
            }
        }

        beginTest ("Stress: 44.1 kHz, 97 BPM, random block sizes, 16 loops: nothing lost, doubled or hanging");
        {
            juce::Random rnd (0x5eed);
            PatternPlayer player;
            player.prepare (44100.0);
            player.setRiff (oneBar());
            PlayerSettings settings;

            const double perSample = 97.0 / 60.0 / 44100.0;
            const double endPpq = 16 * 4.0;
            juce::int64 sample = 0;
            int ons = 0, balance = 0, minBalance = 0;

            while (sample * perSample < endPpq)
            {
                const int n = 1 + rnd.nextInt (2048);
                juce::MidiBuffer midi;
                player.process ({ true, sample * perSample, 97.0 }, settings, n, midi);

                for (const auto m : midi)
                {
                    if (m.getMessage().isNoteOn()) { ++ons; ++balance; }
                    else if (m.getMessage().isNoteOff()) { --balance; }
                    minBalance = juce::jmin (minBalance, balance);
                }

                sample += n;
            }

            juce::MidiBuffer last;
            player.process ({}, settings, 64, last);
            for (const auto m : last)
                if (m.getMessage().isNoteOff())
                    --balance;

            expect (ons >= 16 * 5 && ons <= 16 * 5 + 1, "ons " + juce::String (ons));   // +1: bar 17's Bass I may start in the last block
            expectEquals (balance, 0);
            expect (minBalance >= 0, "a note-off before its note-on");
        }

        beginTest ("Muted strokes aren't played");
        {
            Rig rig;
            auto riff = oneBar();
            riff.strokes[1].muted = true;   // Full down
            rig.player.setRiff (riff);
            rig.run (4, 24000, [] (auto s) { return Rig::playingFrom (s); });
            expectEquals (rig.count (true), 4);
            expectEquals (rig.count (true, 17), 0);
        }

        beginTest ("Loop area: the own Play loops it; host sync plays the whole pattern");
        {
            auto riff = oneBar();
            riff.loopStart = q;          // beats 2 and 3: Full down, Full up, Muted down
            riff.loopEnd = 3 * q;

            Rig own;
            own.player.setRiff (riff);
            own.settings.sync = false;
            own.settings.ownPlay = true;
            own.run (4, 24000, [] (auto) { return TransportInfo { false, 0.0, 120.0 }; });   // 4 quarters = 2 passes

            std::vector<juce::int64> ons;
            std::vector<int> notes;
            for (const auto& e : own.events)
                if (e.on) { ons.push_back (e.time); notes.push_back (e.note); }

            const std::vector<juce::int64> expected { 0, 12000, 24000, 48000, 60000, 72000 };
            expect (ons == expected, "loop-area note-on times");
            expect (notes == std::vector<int> { 17, 18, 19, 17, 18, 19 });
            expect (own.player.getPatternTick() >= q && own.player.getPatternTick() < 3 * q);

            Rig host;
            host.player.setRiff (riff);
            host.run (4, 24000, [] (auto s) { return Rig::playingFrom (s); });
            expectEquals (host.count (true), 5);
        }

        beginTest ("Chord lane: chords go out before the strokes, change on time, stop with the transport");
        {
            Riff riff;
            riff.lengthTicks = 8 * q;   // 2 bars
            riff.strokes = { { 0, q / 2, 17, 100, 1 }, { 4 * q, q / 2, 17, 100, 1 } };
            riff.chords = { { 0, 4 * q, *parseChord ("C") }, { 4 * q, 4 * q, *parseChord ("Am") } };

            Rig rig;
            rig.player.setRiff (riff);
            rig.run (8, 24000, [] (auto s) { return Rig::playingFrom (s); });   // 2 bars
            rig.run (1, 100, [] (auto) { return TransportInfo {}; });            // stop

            // Bar 1: C (60 64 67) on at 0, before the stroke
            expect (rig.events[0].on && rig.events[0].note == 60 && rig.events[0].time == 0);
            int strokeIndex = -1;
            for (size_t i = 0; i < rig.events.size(); ++i)
                if (rig.events[i].on && rig.events[i].note == 17 && strokeIndex < 0)
                    strokeIndex = (int) i;
            expectEquals (strokeIndex, 3);

            // Bar 2 (sample 96000): C off, Am (57 60 64) on, then the stroke
            std::vector<std::pair<bool, int>> at96k;
            for (const auto& e : rig.events)
                if (e.time == 96000)
                    at96k.push_back ({ e.on, e.note });
            const std::vector<std::pair<bool, int>> expected { { false, 60 }, { false, 64 }, { false, 67 },
                                                               { true, 57 }, { true, 60 }, { true, 64 }, { true, 17 } };
            expect (at96k == expected, "chord change at bar 2");
            expect (rig.balanced(), "everything released on stop");
        }

        beginTest ("Chord lane: a chord edited while it plays is sent again at once (notes or position)");
        {
            Riff riff;
            riff.lengthTicks = 4 * q;
            riff.chords = { { 0, 4 * q, *parseChord ("C") } };

            Rig rig;
            rig.player.setRiff (riff);
            rig.run (2, 1000, [] (auto s) { return Rig::playingFrom (s); });
            expectEquals (rig.count (true, 60), 1);

            riff.chords[0].chord = *parseChord ("Am");   // same place, other chord
            rig.player.setRiff (riff);
            rig.run (2, 1000, [] (auto s) { return Rig::playingFrom (s); });
            expectEquals (rig.count (false, 67), 1);       // C's G released
            expectEquals (rig.count (true, 57), 1);        // Am's A down
            expectEquals (rig.count (true, 60), 2);        // C played again as part of Am

            riff.chords[0].position = 3;                   // same chord, new position: played again
            rig.player.setRiff (riff);
            rig.run (2, 1000, [] (auto s) { return Rig::playingFrom (s); });
            expectEquals (rig.count (true, 57), 2);

            rig.run (2, 1000, [] (auto s) { return Rig::playingFrom (s); });   // nothing new while it holds
            expectEquals (rig.count (true, 57), 2);
            rig.run (1, 100, [] (auto) { return TransportInfo {}; });
            expect (rig.balanced());
        }

        beginTest ("Chord lane: a chord played into the track takes over while it's held");
        {
            Riff riff;
            riff.lengthTicks = 4 * q;
            riff.chords = { { 0, 4 * q, *parseChord ("C") } };

            Rig rig;
            rig.player.setRiff (riff);
            rig.run (4, 1000, [] (auto s) { return Rig::playingFrom (s); }, [] (juce::int64 t, juce::MidiBuffer& m)
            {
                if (t == 1000) m.addEvent (juce::MidiMessage::noteOn (1, 50, (juce::uint8) 90), 0);   // D in
                if (t == 2000) m.addEvent (juce::MidiMessage::noteOff (1, 50), 0);
            });

            // C on at 0; released at 1000 when D comes in; back on at 2000... once the key is up
            int cOns = 0, cOffs = 0;
            for (const auto& e : rig.events)
                if (e.note == 60) (e.on ? cOns : cOffs) += 1;
            expectEquals (cOffs, 1);
            expectEquals (cOns, 2);
        }

        beginTest ("Preview holds the chord with the stroke");
        {
            Rig rig;
            rig.player.queuePreview (17, 100, keyboardNotes (*parseChord ("G")));
            rig.run (20, 1000, [] (auto) { return TransportInfo {}; });
            expectEquals (rig.count (true), 4);    // G B D + the stroke
            expectEquals (rig.count (false), 4);
            expect (rig.events[3].on && rig.events[3].note == 17);   // the chord first
            expect (rig.balanced());
        }

        beginTest ("Chord position: CC 111 before the chord, the pattern's or the chord's own");
        {
            Riff riff;
            riff.lengthTicks = 8 * q;
            riff.chordPosition = 2;                                                  // pattern: II
            riff.chords = { { 0, 4 * q, *parseChord ("C") },                         // uses II
                            { 4 * q, 4 * q, *parseChord ("Am"), 4 } };               // its own: IV
            PatternPlayer player;
            player.prepare (sr);
            player.setRiff (riff);
            PlayerSettings settings;
            settings.outChannel = 3;

            std::vector<std::pair<juce::int64, juce::String>> seen;   // CC 111 values and note-ons, in order
            for (int block = 0; block < 8; ++block)
            {
                juce::MidiBuffer midi;
                player.process ({ true, block * 1.0, 120.0 }, settings, 24000, midi);
                for (const auto m : midi)
                {
                    const auto& msg = m.getMessage();
                    if (msg.isController() && msg.getControllerNumber() == 111)
                    {
                        expectEquals (msg.getChannel(), 3);
                        seen.push_back ({ block * 24000 + m.samplePosition, "cc" + juce::String (msg.getControllerValue()) });
                    }
                    else if (msg.isNoteOn() && msg.getNoteNumber() >= 40)
                        seen.push_back ({ block * 24000 + m.samplePosition, "n" + juce::String (msg.getNoteNumber()) });
                }
            }

            const std::vector<std::pair<juce::int64, juce::String>> expected {
                { 0, "cc32" }, { 0, "n60" }, { 0, "n64" }, { 0, "n67" },                   // II, then C
                { 96000, "cc96" }, { 96000, "n57" }, { 96000, "n60" }, { 96000, "n64" } }; // IV, then Am
            expect (seen == expected, "position before each chord");

            // Stop and start again: sent again (RealGuitar may have been changed by hand)
            juce::MidiBuffer stop, again;
            player.process ({}, settings, 100, stop);
            player.process ({ true, 0.0, 120.0 }, settings, 100, again);
            int ccs = 0;
            for (const auto m : again)
                ccs += m.getMessage().isController() && m.getMessage().getControllerNumber() == 111 ? 1 : 0;
            expectEquals (ccs, 1);
        }

        beginTest ("Chord position: a preview sets it first");
        {
            PatternPlayer player;
            player.prepare (sr);
            PlayerSettings settings;
            player.queuePreview (17, 100, keyboardNotes (*parseChord ("C")), 3);
            juce::MidiBuffer midi;
            player.process ({}, settings, 100, midi);
            auto it = midi.begin();
            expect (it != midi.end() && (*it).getMessage().isController() && (*it).getMessage().getControllerValue() == 64);
        }

        beginTest ("Velocities kept; every stroke on the output channel");
        {
            Rig rig;
            auto riff = oneBar();
            riff.strokes[1].channel = 3;   // factory files use channels 1..4
            rig.player.setRiff (riff);
            rig.settings.outChannel = 5;
            rig.run (4, 24000, [] (auto s) { return Rig::playingFrom (s); });

            for (const auto& e : rig.events)
                expectEquals (e.channel, 5);

            expectEquals (rig.events.front().velocity, 100);
        }

        beginTest ("Stop releases what is sounding; nothing while stopped");
        {
            Rig rig;
            rig.player.setRiff (oneBar());
            rig.run (1, 1000, [] (auto s) { return Rig::playingFrom (s); });   // Bass I on
            rig.run (5, 1000, [] (auto) { return TransportInfo { false, 0.0, 120.0 }; });
            expectEquals (rig.count (true), 1);
            expectEquals (rig.count (false), 1);
            expectEquals (rig.events.back().time, (juce::int64) 1000);   // at the start of the stopped block
            expect (! rig.player.isRunning());
        }

        beginTest ("A host jump releases, and strokes already under way aren't restarted");
        {
            Rig rig;
            rig.player.setRiff (oneBar());
            rig.run (1, 1000, [] (auto s) { return Rig::playingFrom (s); });                         // Bass I on at 0
            rig.run (1, 1000, [] (auto s) { return Rig::playingFrom (s - 1000, 3.1); });             // jump into String 1
            expectEquals (rig.count (true), 1);
            expectEquals (rig.count (false), 1);
            expect (rig.balanced());
        }

        beginTest ("Pre-roll (negative song position) plays nothing until bar 1");
        {
            Rig rig;
            rig.player.setRiff (oneBar());
            rig.run (2, 12000, [] (auto s) { return Rig::playingFrom (s, -0.5); });
            expectEquals (rig.count (true), 1);
            expectEquals (rig.events.front().time, (juce::int64) 12000);   // Bass I exactly at song position 0
        }

        beginTest ("Doubled strokes are sent once; an overlap retriggers and ends with one note-off");
        {
            Riff r;
            r.lengthTicks = 4 * q;
            r.strokes = { { 0, q, 17, 100, 1 }, { 0, q, 17, 100, 2 },   // doubled (as in 16 factory files)
                          { 2 * q, q, 18, 90, 1 }, { 2 * q + q / 2, q, 18, 90, 1 } };   // overlap
            Rig rig;
            rig.player.setRiff (r);
            rig.run (4, 24000, [] (auto s) { return Rig::playingFrom (s); });

            expectEquals (rig.count (true, 17), 1);
            expectEquals (rig.count (false, 17), 1);
            expectEquals (rig.count (true, 18), 2);
            expectEquals (rig.count (false, 18), 2);   // the retrigger's off, and the final off
            expect (rig.balanced());

            juce::int64 lastOff = 0;
            for (const auto& e : rig.events)
                if (! e.on && e.note == 18)
                    lastOff = e.time;
            expectEquals (lastOff, (juce::int64) (3 * samplesPerQuarter + samplesPerQuarter / 2));
        }

        beginTest ("Loop off plays the pattern once");
        {
            Rig rig;
            rig.player.setRiff (oneBar());
            rig.settings.loop = false;
            rig.run (12, 24000, [] (auto s) { return Rig::playingFrom (s); });
            expectEquals (rig.count (true), 5);
            expect (rig.balanced());
            expect (rig.player.hasFinished());
        }

        beginTest ("Speed 2x and 1/2x");
        {
            Rig fast;
            fast.player.setRiff (oneBar());
            fast.settings.speed = 2.0;
            fast.run (4, 24000, [] (auto s) { return Rig::playingFrom (s); });   // 4 quarters = 2 pattern bars
            expectEquals (fast.count (true), 10);
            expect (fast.events[2].on && fast.events[2].time == 12000);         // full down at half the time

            Rig slow;
            slow.player.setRiff (oneBar());
            slow.settings.speed = 0.5;
            slow.run (8, 24000, [] (auto s) { return Rig::playingFrom (s); });  // 8 quarters = 1 pattern bar
            expectEquals (slow.count (true), 5);
        }

        beginTest ("Own transport: starts at the pattern start, runs at the host tempo or the riff's");
        {
            Rig rig;
            auto riff = oneBar();
            riff.bpm = 60.0;   // used when the host reports no tempo
            rig.player.setRiff (riff);
            rig.settings.sync = false;
            rig.settings.ownPlay = true;
            rig.run (8, 6000, [] (auto) { return TransportInfo { true, 7.3, 0.0 }; });   // host ignored (sync off)

            std::vector<juce::int64> ons;
            for (const auto& e : rig.events)
                if (e.on)
                    ons.push_back (e.time);

            // 60 BPM: a quarter is 48000 samples; 48000 samples = Bass I (0) and Full down (48000) not yet
            expect (! ons.empty() && ons.front() == 0);
            expectEquals ((int) ons.size(), 1);
        }

        beginTest ("A new riff while playing releases the old one's notes");
        {
            Rig rig;
            rig.player.setRiff (oneBar());
            rig.run (1, 1000, [] (auto s) { return Rig::playingFrom (s); });
            rig.player.setRiff (oneBar());
            rig.run (1, 1000, [] (auto s) { return Rig::playingFrom (s); });
            expectEquals (rig.count (false, 9), 1);
            expect (rig.balanced());
        }

        beginTest ("Chord passes through; latch holds it until a new chord");
        {
            auto chordInput = [] (std::vector<std::pair<juce::int64, juce::MidiMessage>> script)
            {
                return [script] (juce::int64 blockStart, juce::MidiBuffer& midi)
                {
                    for (const auto& [t, m] : script)
                        if (t == blockStart)
                            midi.addEvent (m, 0);
                };
            };

            const auto stopped = [] (auto) { return TransportInfo { false, 0.0, 120.0 }; };
            const std::vector<std::pair<juce::int64, juce::MidiMessage>> script {
                { 0,   juce::MidiMessage::noteOn (1, 48, (juce::uint8) 90) },    // C chord (two notes)
                { 0,   juce::MidiMessage::noteOn (1, 52, (juce::uint8) 90) },
                { 100, juce::MidiMessage::noteOff (1, 48) },
                { 100, juce::MidiMessage::noteOff (1, 52) },
                { 200, juce::MidiMessage::noteOn (1, 45, (juce::uint8) 90) },    // new chord: A
                { 300, juce::MidiMessage::noteOff (1, 45) },
                { 300, juce::MidiMessage::noteOn (1, 10, (juce::uint8) 90) },    // a stroke note from the track passes
            };

            Rig plain;
            plain.run (4, 100, stopped, chordInput (script));
            expectEquals (plain.count (true), 4);
            expectEquals (plain.count (false), 3);

            Rig latched;
            latched.settings.latch = true;
            latched.run (3, 100, stopped, chordInput (script));
            // C is held after its keys are released, until A starts
            expectEquals (latched.count (false), 2);
            for (const auto& e : latched.events)
                if (! e.on)
                    expectEquals (e.time, (juce::int64) 200);

            const auto heldNow = latched.player.getHeldChord();
            expect ((heldNow[0] >> 45) & 1u);
            expect (((heldNow[0] >> 48) & 1u) == 0);

            // Bypass (or reset) releases the latched A
            juce::MidiBuffer out;
            latched.player.releaseAll (out, 1);
            int offs = 0;
            for (const auto m : out)
                if (m.getMessage().isNoteOff() && m.getMessage().getNoteNumber() == 45)
                    ++offs;
            expectEquals (offs, 1);
        }

        beginTest ("MIDI played into the track goes out on the strokes' channel");
        {
            Rig rig;
            rig.settings.outChannel = 16;
            rig.run (2, 100, [] (auto) { return TransportInfo {}; }, [] (juce::int64 t, juce::MidiBuffer& m)
            {
                if (t == 0)
                {
                    m.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 90), 0);    // a chord key on channel 1
                    m.addEvent (juce::MidiMessage::controllerEvent (1, 64, 127), 0);        // sustain pedal
                }
                if (t == 100)
                    m.addEvent (juce::MidiMessage::noteOff (1, 60), 0);
            });

            expectEquals (rig.count (true), 1);
            expectEquals (rig.count (false), 1);
            for (const auto& e : rig.events)
                expectEquals (e.channel, 16);
        }

        beginTest ("Switching latch off releases the latched chord");
        {
            Rig rig;
            rig.settings.latch = true;
            rig.run (1, 100, [] (auto) { return TransportInfo {}; }, [] (auto t, juce::MidiBuffer& m)
            {
                if (t == 0)
                {
                    m.addEvent (juce::MidiMessage::noteOn (1, 50, (juce::uint8) 80), 0);
                    m.addEvent (juce::MidiMessage::noteOff (1, 50), 10);
                }
            });
            expectEquals (rig.count (false), 0);
            rig.settings.latch = false;
            rig.run (1, 100, [] (auto) { return TransportInfo {}; });
            expectEquals (rig.count (false), 1);
        }

        beginTest ("Preview: a short stroke now, on the output channel");
        {
            Rig rig;
            rig.settings.outChannel = 2;
            rig.player.queuePreview (17, 110);
            rig.run (30, 1000, [] (auto) { return TransportInfo {}; });
            expectEquals (rig.count (true, 17), 1);
            expectEquals (rig.count (false, 17), 1);
            expectEquals (rig.events.front().channel, 2);
            expectEquals (rig.events.back().time, (juce::int64) (PatternPlayer::previewSeconds * sr));
        }
    }
};

static PatternPlayerTests patternPlayerTests;
