#include <juce_audio_basics/juce_audio_basics.h>

#include <vector>

#include "engine/TestStrummer.h"

using namespace rgpe;

namespace
{
    struct Ev
    {
        int sample;
        bool on;
        int note;
    };

    std::vector<Ev> events (const juce::MidiBuffer& b)
    {
        std::vector<Ev> v;
        for (const auto m : b)
        {
            const auto& msg = m.getMessage();
            if (msg.isNoteOnOrOff())
                v.push_back ({ m.samplePosition, msg.isNoteOn(), msg.getNoteNumber() });
        }
        return v;
    }

    int countOn (const std::vector<Ev>& v, int note = -1)
    {
        int n = 0;
        for (const auto& e : v)
            if (e.on && (note < 0 || e.note == note))
                ++n;
        return n;
    }

    int countOff (const std::vector<Ev>& v)
    {
        int n = 0;
        for (const auto& e : v)
            if (! e.on)
                ++n;
        return n;
    }

    constexpr double sr = 48000.0;   // at 120 BPM a quarter note is 24000 samples
}

class TestStrummerTests final : public juce::UnitTest
{
public:
    TestStrummerTests() : juce::UnitTest ("Test strummer", "MyPatEd") {}

    void runTest() override
    {
        beginTest ("Chord plus down/up strokes on 8ths, at the right samples");
        {
            TestStrummer s;
            juce::MidiBuffer out;
            s.process (true, { true, 0.0, 120.0 }, 24000, sr, 1, out);
            const auto v = events (out);

            expectEquals (countOn (v, 48) + countOn (v, 52) + countOn (v, 55), 3);
            expectEquals (countOn (v, 17), 1);
            expectEquals (countOn (v, 18), 1);

            for (const auto& e : v)
            {
                if (e.on && e.note == 17) expectEquals (e.sample, 0);
                if (e.on && e.note == 18) expectEquals (e.sample, 12000);
                if (! e.on && e.note == 17) expectEquals (e.sample, 6000);
                if (! e.on && e.note == 18) expectEquals (e.sample, 18000);
            }

            expect (s.isChordHeld());
        }

        beginTest ("Continues across blocks without doubling a stroke");
        {
            TestStrummer s;
            int downs = 0, ups = 0;
            double ppq = 0.0;

            for (int block = 0; block < 64; ++block)   // 64 x 3000 samples = 8 quarters
            {
                juce::MidiBuffer out;
                s.process (true, { true, ppq, 120.0 }, 3000, sr, 1, out);
                const auto v = events (out);
                downs += countOn (v, 17);
                ups += countOn (v, 18);
                ppq += 3000.0 / 24000.0;
            }

            expectEquals (downs, 8);
            expectEquals (ups, 8);
        }

        beginTest ("Stop releases everything; nothing more while stopped");
        {
            TestStrummer s;
            juce::MidiBuffer a, b, c;
            s.process (true, { true, 0.0, 120.0 }, 1000, sr, 1, a);   // chord + down stroke still on
            s.process (true, { false, 0.0, 120.0 }, 1000, sr, 1, b);
            const auto v = events (b);
            expectEquals (countOff (v), 4);
            expectEquals (countOn (v), 0);
            expect (! s.isChordHeld());

            s.process (true, { false, 0.0, 120.0 }, 1000, sr, 1, c);
            expect (c.isEmpty());
        }

        beginTest ("Switching the test off releases everything");
        {
            TestStrummer s;
            juce::MidiBuffer a, b;
            s.process (true, { true, 0.0, 120.0 }, 1000, sr, 1, a);
            s.process (false, { true, 1000.0 / 24000.0, 120.0 }, 1000, sr, 1, b);
            expectEquals (countOff (events (b)), 4);
        }

        beginTest ("A transport jump releases the sounding stroke first");
        {
            TestStrummer s;
            juce::MidiBuffer a, b;
            s.process (true, { true, 0.0, 120.0 }, 1000, sr, 1, a);    // stroke 17 on, off due at 0.25
            s.process (true, { true, 8.1, 120.0 }, 1000, sr, 1, b);    // jump: no stroke boundary in this block
            const auto v = events (b);
            expect (! v.empty() && ! v.front().on && v.front().note == 17 && v.front().sample == 0);
            expectEquals (countOn (v), 0);   // chord still held, no new stroke yet
        }

        beginTest ("Output on the chosen channel");
        {
            TestStrummer s;
            juce::MidiBuffer out;
            s.process (true, { true, 0.0, 120.0 }, 100, sr, 5, out);
            for (const auto m : out)
                expectEquals (m.getMessage().getChannel(), 5);
        }
    }
};

static TestStrummerTests testStrummerTests;
