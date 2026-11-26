#include <juce_audio_basics/juce_audio_basics.h>

#include <map>

#include "model/PatternFile.h"
#include "model/StrokeMap.h"

using namespace rgpe;

namespace
{
    // The factory library; MYPATED_FACTORY_LIBRARY overrides it
    juce::File factoryLibrary()
    {
        const auto env = juce::SystemStats::getEnvironmentVariable ("MYPATED_FACTORY_LIBRARY", {});
        return juce::File (env.isNotEmpty() ? env
                                            : "C:\\Program Files (x86)\\MusicLab\\RealGuitar 6\\Loops\\Pattern Library");
    }

    PatternReadResult readBytes (const juce::MemoryBlock& data)
    {
        juce::MemoryInputStream in (data, false);
        return readPattern (in);
    }

    juce::MemoryBlock writeBytes (const Riff& riff, int ppq = 0)
    {
        juce::MemoryOutputStream out;
        writePattern (riff, out, ppq);
        return out.getMemoryBlock();
    }

    // Builds a MIDI file directly with JUCE, for reader tests
    juce::MemoryBlock makeFile (int ppq, const std::vector<juce::MidiMessage>& events, double endTick)
    {
        juce::MidiMessageSequence seq;
        for (const auto& m : events)
            seq.addEvent (m);
        seq.addEvent (juce::MidiMessage::endOfTrack().withTimeStamp (endTick));

        juce::MidiFile mf;
        mf.setTicksPerQuarterNote (ppq);
        mf.addTrack (seq);
        juce::MemoryOutputStream out;
        mf.writeTo (out, 0);
        return out.getMemoryBlock();
    }

    juce::String describe (const Stroke& s)
    {
        return "[t " + juce::String (s.tick) + " l " + juce::String (s.length) + " n " + juce::String (s.note)
             + " v " + juce::String (s.velocity) + " c " + juce::String (s.channel) + "]";
    }

    // The first difference between two riffs, for failure messages
    juce::String describeDifference (const Riff& a, const Riff& b)
    {
        if (a.strokes.size() != b.strokes.size())
            return " (" + juce::String ((int) a.strokes.size()) + " vs " + juce::String ((int) b.strokes.size()) + " strokes)";

        for (size_t i = 0; i < a.strokes.size(); ++i)
            if (! (a.strokes[i] == b.strokes[i]))
                return " (stroke " + juce::String ((int) i) + ": " + describe (a.strokes[i]) + " vs " + describe (b.strokes[i]) + ")";

        if (a.controls != b.controls)   return " (controllers)";
        if (a.lengthTicks != b.lengthTicks) return " (length " + juce::String (a.lengthTicks) + " vs " + juce::String (b.lengthTicks) + ")";
        if (a.name != b.name)           return " (name '" + a.name + "' vs '" + b.name + "')";
        return " (header: time signature, tempo, key or resolution)";
    }

    Riff sampleRiff()
    {
        Riff r;
        r.name = "Test riff";
        r.timeSigNumerator = 3;
        r.timeSigDenominator = 4;
        r.lengthTicks = 2 * r.barLengthTicks();
        r.bpm = 96.0;
        r.hasKey = true;
        r.keySharpsOrFlats = -2;
        r.keyIsMinor = true;
        r.sourcePpq = 480;

        const int q = ticksPerQuarter;
        r.strokes = { { 0, q / 2, 9, 110, 1 },
                      { q, q / 4, 17, 96, 1 },
                      { q + q / 2, q / 4, 18, 80, 1 },
                      { 2 * q, q / 2, 19, 70, 2 },
                      { 3 * q, q, 13, 64, 1 },
                      { 4 * q, 2 * q, 21, 127, 1 } };
        r.controls = { { 0, 1, 7, 100 }, { 3 * q, 1, 7, 90 } };
        r.sortEvents();
        return r;
    }
}

class PatternFileTests final : public juce::UnitTest
{
public:
    PatternFileTests() : juce::UnitTest ("Pattern files", "MyPatEd") {}

    void runTest() override
    {
        beginTest ("Write then read gives the same riff");
        {
            const auto riff = sampleRiff();
            const auto r = readBytes (writeBytes (riff));
            expect (r.ok, r.error);
            expect (r.riff == riff);
            expectEquals (r.fileFormat, 1);
            expectEquals (r.fileTracks, 2);
            expect (r.warnings.isEmpty(), r.warnings.joinIntoString ("; "));
        }

        beginTest ("Same riff at every resolution that fits");
        {
            auto riff = sampleRiff();
            for (int ppq : { 120, 480, 960, 1920 })
            {
                auto r = readBytes (writeBytes (riff, ppq));
                expect (r.ok);
                r.riff.sourcePpq = riff.sourcePpq;
                expect (r.riff == riff, "ppq " + juce::String (ppq));
            }
        }

        beginTest ("Resolution choice");
        {
            auto riff = sampleRiff();
            expectEquals (choosePpq (riff), 480);
            riff.sourcePpq = 120;
            expectEquals (choosePpq (riff), 120);
            riff.strokes[1].tick += 1;   // one tick off the 1/1920 grid only
            expectEquals (choosePpq (riff), 1920);
        }

        beginTest ("Note-offs as real note-offs or note-on velocity 0; non-stroke notes left out");
        {
            const auto data = makeFile (120, {
                juce::MidiMessage::noteOn (1, 17, (juce::uint8) 100).withTimeStamp (0),
                juce::MidiMessage::noteOff (1, 17).withTimeStamp (60),
                juce::MidiMessage::noteOn (1, 18, (juce::uint8) 90).withTimeStamp (60),
                juce::MidiMessage::noteOn (1, 18, (juce::uint8) 0).withTimeStamp (120),
                juce::MidiMessage::noteOn (1, 60, (juce::uint8) 90).withTimeStamp (120),
                juce::MidiMessage::noteOff (1, 60).withTimeStamp (240),
            }, 480);

            const auto r = readBytes (data);
            expect (r.ok);
            expectEquals ((int) r.riff.strokes.size(), 2);
            expectEquals (r.skippedNotes, 1);
            expectEquals (r.riff.strokes[0].length, ticksPerQuarter / 2);
            expectEquals (r.riff.strokes[1].tick, ticksPerQuarter / 2);
            expectEquals (r.riff.strokes[1].length, ticksPerQuarter / 2);
            expectEquals (r.riff.lengthTicks, 4 * ticksPerQuarter);
            expectEquals (r.riff.sourcePpq, 120);
        }

        beginTest ("Length is rounded up to whole bars (end of track on the last note-off)");
        {
            const auto r = readBytes (makeFile (120, {
                juce::MidiMessage::noteOn (1, 17, (juce::uint8) 100).withTimeStamp (360),
                juce::MidiMessage::noteOn (1, 17, (juce::uint8) 0).withTimeStamp (420) }, 420));
            expect (r.ok);
            expectEquals (r.riff.lengthTicks, 4 * ticksPerQuarter);
            expectEquals (r.riff.numBars(), 1);
        }

        beginTest ("A note without note-off lasts to the end; notes past the end extend to whole bars");
        {
            const auto a = readBytes (makeFile (480, { juce::MidiMessage::noteOn (1, 9, (juce::uint8) 100).withTimeStamp (480) }, 1920));
            expect (a.ok);
            expectEquals (a.unmatchedNotes, 1);
            expectEquals (a.riff.strokes[0].end(), a.riff.lengthTicks);

            const auto b = readBytes (makeFile (480, {
                juce::MidiMessage::noteOn (1, 17, (juce::uint8) 100).withTimeStamp (1800),
                juce::MidiMessage::noteOff (1, 17).withTimeStamp (2100) }, 1920));
            expect (b.ok);
            expectEquals (b.riff.lengthTicks, 2 * 4 * ticksPerQuarter);   // 2 bars of 4/4
        }

        beginTest ("Doubled strokes (same note, same time) keep both copies at full length");
        {
            const auto data = makeFile (480, {
                juce::MidiMessage::noteOn (2, 17, (juce::uint8) 95).withTimeStamp (0),
                juce::MidiMessage::noteOn (2, 17, (juce::uint8) 95).withTimeStamp (0),
                juce::MidiMessage::noteOn (2, 17, (juce::uint8) 0).withTimeStamp (120),
                juce::MidiMessage::noteOn (2, 17, (juce::uint8) 0).withTimeStamp (120) }, 1920);

            const auto r = readBytes (data);
            expect (r.ok && r.warnings.isEmpty());
            expectEquals ((int) r.riff.strokes.size(), 2);
            for (const auto& s : r.riff.strokes)
                expectEquals (s.length, ticksPerQuarter / 4);

            expect (readBytes (writeBytes (r.riff)).riff == r.riff);
        }

        beginTest ("Not a MIDI file");
        {
            juce::MemoryBlock junk ("hello", 5);
            const auto r = readBytes (junk);
            expect (! r.ok && r.error.isNotEmpty());
        }

        beginTest ("Riff to ValueTree and back, also through XML");
        {
            const auto riff = sampleRiff();
            expect (riffFromValueTree (riffToValueTree (riff)) == riff);

            const auto xml = riffToValueTree (riff).toXmlString();
            const auto back = riffFromValueTree (juce::ValueTree::fromXml (xml));
            expect (back == riff);
        }

        factoryLibraryRoundTrip();
    }

    void factoryLibraryRoundTrip()
    {
        beginTest ("Factory library: every file reads, matches the raw file, and round-trips");

        const auto dir = factoryLibrary();
        if (! dir.isDirectory())
        {
            logMessage ("  (skipped: RealGuitar factory library not found at " + dir.getFullPathName() + ")");
            return;
        }

        const auto files = dir.findChildFiles (juce::File::findFiles, true, "*.mid");
        expect (files.size() > 1000, "found " + juce::String (files.size()) + " files");

        int failures = 0, strokes = 0, notWholeBars = 0, withWarnings = 0;
        std::map<int, int> ppqs, sigs, channels;

        for (const auto& f : files)
        {
            const auto r = readPattern (f);
            if (! r.ok)
            {
                expect (false, f.getFileName() + ": " + r.error);
                ++failures;
                continue;
            }

            const auto& riff = r.riff;
            strokes += (int) riff.strokes.size();
            ++ppqs[riff.sourcePpq];
            ++sigs[riff.timeSigNumerator * 100 + riff.timeSigDenominator];
            for (const auto& s : riff.strokes)
                ++channels[s.channel];
            if (riff.lengthTicks % riff.barLengthTicks() != 0)
                ++notWholeBars;
            expect (riff.lengthTicks % riff.barLengthTicks() == 0, f.getFileName() + ": length isn't whole bars");
            if (! r.warnings.isEmpty())
            {
                ++withWarnings;
                logMessage ("  " + f.getFileName() + ": " + r.warnings.joinIntoString ("; "));
            }

            // Compare with the raw file read by JUCE alone: count, velocity sum and note sum of note-ons
            juce::MidiFile raw;
            {
                juce::FileInputStream in (f);
                raw.readFrom (in);
            }
            int rawCount = 0;
            juce::int64 rawVelSum = 0, rawNoteSum = 0, rawTickSum = 0;
            for (int t = 0; t < raw.getNumTracks(); ++t)
                for (const auto* e : *raw.getTrack (t))
                    if (e->message.isNoteOn())
                    {
                        ++rawCount;
                        rawVelSum += e->message.getVelocity();
                        rawNoteSum += e->message.getNoteNumber();
                        rawTickSum += (juce::int64) std::llround (e->message.getTimeStamp() * ticksPerQuarter / raw.getTimeFormat());
                    }

            juce::int64 velSum = 0, noteSum = 0, tickSum = 0;
            for (const auto& s : riff.strokes)
            {
                velSum += s.velocity;
                noteSum += s.note;
                tickSum += s.tick;
            }

            const bool matchesRaw = rawCount == (int) riff.strokes.size() && rawVelSum == velSum
                                 && rawNoteSum == noteSum && rawTickSum == tickSum && r.skippedNotes == 0;

            const auto again = readBytes (writeBytes (riff));
            const bool roundTrips = again.ok && again.riff == riff && again.warnings.isEmpty();

            if (! matchesRaw || ! roundTrips)
            {
                ++failures;
                expect (false, f.getFileName() + (matchesRaw ? ": round trip differs" : ": differs from the raw file")
                                   + describeDifference (riff, again.riff));
            }
        }

        expectEquals (failures, 0);

        juce::String summary;
        summary << "  " << files.size() << " files, " << strokes << " strokes, " << withWarnings << " with warnings, "
                << notWholeBars << " not whole bars. PPQ:";
        for (auto [k, v] : ppqs)   summary << " " << k << "=" << v;
        summary << ". Time signatures:";
        for (auto [k, v] : sigs)   summary << " " << (k / 100) << "/" << (k % 100) << "=" << v;
        summary << ". Channels:";
        for (auto [k, v] : channels) summary << " " << k << "=" << v;
        logMessage (summary);
    }
};

static PatternFileTests patternFileTests;
