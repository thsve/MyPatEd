#include <juce_core/juce_core.h>

#include <iostream>

#include "model/PatternFile.h"
#include "model/StrokeMap.h"

namespace
{
    // JUCE logs to the debugger on Windows. Info lines from the tests (starting with two spaces)
    // are printed to stdout as well.
    class Runner final : public juce::UnitTestRunner
    {
        void logMessage (const juce::String& message) override
        {
            if (message.startsWith ("  "))
                std::cout << message << std::endl;

            UnitTestRunner::logMessage (message);
        }
    };

    // A 4-bar pattern for the open question in PLAN.md: full downstrums on every quarter,
    // bar 1 on MIDI channel 1, bar 2 on channel 2, bar 3 on 3 and bar 4 on 4.
    int writeChannelTest (const juce::File& file)
    {
        rgpe::Riff riff;
        riff.name = "Channel test 1-4";
        riff.lengthTicks = 4 * riff.barLengthTicks();
        riff.bpm = 100.0;

        for (int bar = 0; bar < 4; ++bar)
            for (int beat = 0; beat < 4; ++beat)
                riff.strokes.push_back ({ (bar * 4 + beat) * rgpe::ticksPerQuarter, rgpe::ticksPerQuarter / 2,
                                          17, 100, bar + 1 });

        if (! rgpe::writePattern (riff, file))
        {
            std::cout << "Couldn't write " << file.getFullPathName() << std::endl;
            return 1;
        }

        std::cout << "Wrote " << file.getFullPathName() << std::endl;
        return 0;
    }

    // A 2-bar picking pattern with a chord lane (C | Am), like the layout sketch: Bass I, String 3,
    // String 2, String 1, Bass II, String 4, String 2, String 1 on 8ths
    int writeChordDemo (const juce::File& file)
    {
        rgpe::Riff riff;
        riff.name = "Chord names demo";
        riff.lengthTicks = 2 * riff.barLengthTicks();
        riff.bpm = 100.0;
        const int e8 = rgpe::ticksPerQuarter / 2;
        const int order[] = { 9, 11, 12, 13, 8, 10, 12, 13 };

        for (int bar = 0; bar < 2; ++bar)
            for (int i = 0; i < 8; ++i)
                riff.strokes.push_back ({ (bar * 8 + i) * e8, e8, order[i], i == 0 || i == 4 ? 104 : 88, 1 });

        riff.chords = { { 0, riff.barLengthTicks(), *rgpe::parseChord ("C") },
                        { riff.barLengthTicks(), riff.barLengthTicks(), *rgpe::parseChord ("Am") } };

        if (! rgpe::writePattern (riff, file))
        {
            std::cout << "Couldn't write " << file.getFullPathName() << std::endl;
            return 1;
        }

        std::cout << "Wrote " << file.getFullPathName() << std::endl;
        return 0;
    }

    // A 4-bar strum pattern in C major for scale awareness: C | Am | F G7 | Bb (Bb is outside the key)
    int writeKeyDemo (const juce::File& file, int keyIndex = 0)
    {
        rgpe::Riff riff;
        riff.name = "Key demo";
        riff.lengthTicks = 4 * riff.barLengthTicks();
        riff.bpm = 100.0;
        riff.setKeyIndex (keyIndex);   // C major by default
        const int e8 = rgpe::ticksPerQuarter / 2;
        const int order[] = { 9, 17, 17, 18, 8, 17, 18, 17 };   // Bass I, full down/up, Bass II

        for (int bar = 0; bar < 4; ++bar)
            for (int i = 0; i < 8; ++i)
                riff.strokes.push_back ({ (bar * 8 + i) * e8, e8, order[i], i == 0 || i == 4 ? 104 : 88, 1 });

        const int bar = riff.barLengthTicks();
        riff.chords = { { 0, bar, *rgpe::parseChord ("C") },
                        { bar, bar, *rgpe::parseChord ("Am") },
                        { 2 * bar, bar / 2, *rgpe::parseChord ("F") },
                        { 2 * bar + bar / 2, bar / 2, *rgpe::parseChord ("G7") },
                        { 3 * bar, bar, *rgpe::parseChord ("Bb") } };

        if (! rgpe::writePattern (riff, file))
        {
            std::cout << "Couldn't write " << file.getFullPathName() << std::endl;
            return 1;
        }

        std::cout << "Wrote " << file.getFullPathName() << std::endl;
        return 0;
    }

    // A 2-bar strum pattern with a chord lane (G | D), for the Tab view: Bass I, full down/up,
    // muted, top strum, Bass II, slow strum, and a slide strum
    int writeStrumDemo (const juce::File& file)
    {
        rgpe::Riff riff;
        riff.name = "Strum demo";
        riff.lengthTicks = 2 * riff.barLengthTicks();
        riff.bpm = 100.0;
        const int e8 = rgpe::ticksPerQuarter / 2;
        const int bar1[] = { 9, 17, 18, 19, 8, 4, 5, 17 };          // Bass I, down, up, muted, Bass II, top down, top up, down
        const int bar2[] = { 9, 17, 18, 17, 8, 21, 0, 15 };         // ..., slow down (2 eighths), slide strum 2 lower

        for (int i = 0; i < 8; ++i)
        {
            riff.strokes.push_back ({ i * e8, e8, bar1[i], i % 4 == 0 ? 104 : 90, 1 });
            if (bar2[i] != 0)
                riff.strokes.push_back ({ (8 + i) * e8, bar2[i] == 21 ? 2 * e8 : e8, bar2[i], i % 4 == 0 ? 104 : 90, 1 });
        }

        riff.chords = { { 0, riff.barLengthTicks(), *rgpe::parseChord ("G") },
                        { riff.barLengthTicks(), riff.barLengthTicks(), *rgpe::parseChord ("D") } };
        riff.sortEvents();

        if (! rgpe::writePattern (riff, file))
        {
            std::cout << "Couldn't write " << file.getFullPathName() << std::endl;
            return 1;
        }

        std::cout << "Wrote " << file.getFullPathName() << std::endl;
        return 0;
    }

    // The check-sheet table (docs/VoicingCheck.md): what the plugin names for each stroke
    int printVoicings (int position)
    {
        std::cout << "Chord position " << position << std::endl << std::endl;
        std::cout << "| Chord | Shape (6..1) | Bass I | Bass II | String 4 | String 3 | String 2 | String 1 |" << std::endl;
        std::cout << "|---|---|---|---|---|---|---|---|" << std::endl;

        for (auto symbol : { "C", "G", "D", "A", "E", "Am", "Em", "Dm", "F", "Bm", "Cm", "G7", "C7", "D/F#", "Bb", "F#m" })
        {
            const auto v = rgpe::guitarVoicing (*rgpe::parseChord (symbol), position);
            auto cell = [&] (int strokeNote)
            {
                const auto p = rgpe::strokePitch (strokeNote, v);
                return p ? juce::String (rgpe::noteName (p->pitch)) + " (" + juce::String (p->string) + ":" + juce::String (p->fret) + ")"
                         : juce::String ("-");
            };
            std::cout << "| " << symbol << " | " << v.shape() << " | " << cell (9) << " | " << cell (8) << " | " << cell (10)
                      << " | " << cell (11) << " | " << cell (12) << " | " << cell (13) << " |" << std::endl;
        }
        return 0;
    }
}

int main (int argc, char* argv[])
{
    // MyPatEdTests --print-voicings [position 1..4]
    if ((argc == 2 || argc == 3) && juce::String (argv[1]) == "--print-voicings")
        return printVoicings (argc == 3 ? juce::jlimit (1, 4, juce::String (argv[2]).getIntValue()) : 1);

    // MyPatEdTests --write-strum-demo <file.mid>
    if (argc == 3 && juce::String (argv[1]) == "--write-strum-demo")
        return writeStrumDemo (juce::File::getCurrentWorkingDirectory().getChildFile (juce::String::fromUTF8 (argv[2])));

    // MyPatEdTests --write-key-demo <file.mid> [keyIndex: scale * 12 + tonic]
    if ((argc == 3 || argc == 4) && juce::String (argv[1]) == "--write-key-demo")
        return writeKeyDemo (juce::File::getCurrentWorkingDirectory().getChildFile (juce::String::fromUTF8 (argv[2])),
                             argc == 4 ? juce::String (argv[3]).getIntValue() : 0);

    // MyPatEdTests --write-chord-demo <file.mid>
    if (argc == 3 && juce::String (argv[1]) == "--write-chord-demo")
        return writeChordDemo (juce::File::getCurrentWorkingDirectory().getChildFile (juce::String::fromUTF8 (argv[2])));

    // MyPatEdTests --write-channel-test <file.mid>
    if (argc == 3 && juce::String (argv[1]) == "--write-channel-test")
        return writeChannelTest (juce::File::getCurrentWorkingDirectory().getChildFile (juce::String::fromUTF8 (argv[2])));

    Runner runner;
    runner.setAssertOnFailure (false);
    runner.runTestsInCategory ("MyPatEd");

    int failures = 0;
    for (int i = 0; i < runner.getNumResults(); ++i)
    {
        const auto* r = runner.getResult (i);
        failures += r->failures;
        std::cout << (r->failures == 0 ? "[PASS] " : "[FAIL] ")
                  << r->unitTestName << " / " << r->subcategoryName
                  << "  (" << r->passes << " passed, " << r->failures << " failed)\n";
        for (const auto& msg : r->messages)
            std::cout << "       " << msg << "\n";
    }

    std::cout << (failures == 0 ? "ALL TESTS PASSED" : "TESTS FAILED: " + std::to_string (failures)) << std::endl;
    return failures == 0 ? 0 : 1;
}
