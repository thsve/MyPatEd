#include <juce_core/juce_core.h>

#include <iostream>

#include "model/PatternFile.h"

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
}

int main (int argc, char* argv[])
{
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
