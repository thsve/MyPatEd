#include "engine/TestStrummer.h"

#include <cmath>

#include "model/StrokeMap.h"

namespace rgpe
{
    void TestStrummer::releaseAll (int channel, juce::MidiBuffer& out)
    {
        if (sounding >= 0)
        {
            out.addEvent (juce::MidiMessage::noteOff (channel, sounding), 0);
            sounding = -1;
        }

        if (chordOn)
        {
            for (auto n : chordNotes)
                out.addEvent (juce::MidiMessage::noteOff (channel, n), 0);

            chordOn = false;
        }

        lastEndPpq = -1.0;
    }

    void TestStrummer::process (bool enabled, const TransportInfo& transport, int numSamples, double sampleRate,
                                int channel, juce::MidiBuffer& out)
    {
        if (! enabled || ! transport.isPlaying || numSamples <= 0 || sampleRate <= 0.0 || transport.bpm <= 0.0)
        {
            releaseAll (channel, out);
            return;
        }

        const double ppqPerSample = transport.bpm / 60.0 / sampleRate;
        const double p0 = transport.ppqPosition;
        const double p1 = p0 + numSamples * ppqPerSample;

        // A loop or locate: the pending stroke-off is no longer meaningful, so release it now
        if (lastEndPpq >= 0.0 && std::abs (p0 - lastEndPpq) > 1.0e-3 && sounding >= 0)
        {
            out.addEvent (juce::MidiMessage::noteOff (channel, sounding), 0);
            sounding = -1;
        }

        if (! chordOn)
        {
            for (auto n : chordNotes)
                out.addEvent (juce::MidiMessage::noteOn (channel, n, velocity), 0);

            chordOn = true;
        }

        auto sampleAt = [&] (double ppq)
        {
            return juce::jlimit (0, numSamples - 1, (int) ((ppq - p0) / ppqPerSample));
        };

        auto flushOffBefore = [&] (double limitPpq)
        {
            if (sounding >= 0 && strokeOffPpq < limitPpq)
            {
                out.addEvent (juce::MidiMessage::noteOff (channel, sounding), sampleAt (strokeOffPpq));
                sounding = -1;
            }
        };

        // Strokes on every half beat: down on the beat, up on the "and"
        for (double k = std::ceil (p0 * 2.0); k / 2.0 < p1; k += 1.0)
        {
            const double pos = k / 2.0;
            flushOffBefore (pos + 1.0e-9);

            if (sounding >= 0)   // still on (overlap): end it right before the new stroke
            {
                out.addEvent (juce::MidiMessage::noteOff (channel, sounding), sampleAt (pos));
                sounding = -1;
            }

            const bool onBeat = std::fmod (std::abs (k), 2.0) == 0.0;   // abs: ppq is negative during a pre-roll
            sounding = onBeat ? 17 : 18;   // Full Downstrum / Full Upstrum
            jassert (findStroke (sounding) != nullptr);
            strokeOffPpq = pos + strokeLengthQuarters;
            out.addEvent (juce::MidiMessage::noteOn (channel, sounding, velocity), sampleAt (pos));
        }

        flushOffBefore (p1);
        lastEndPpq = p1;
    }
}
