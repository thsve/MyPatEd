#include "model/Riff.h"

#include <algorithm>
#include <tuple>

namespace rgpe
{
    namespace
    {
        const juce::Identifier strokeType  { "STROKE" };
        const juce::Identifier ccType      { "CC" };
        const juce::Identifier chordType   { "CHORD" };
        const juce::Identifier rootId      { "root" };
        const juce::Identifier typeId      { "type" };
        const juce::Identifier bassId      { "bass" };
        const juce::Identifier positionId  { "position" };
        const juce::Identifier chordPosId  { "chordPosition" };

        const juce::Identifier nameId      { "name" };
        const juce::Identifier sigNumId    { "sigNum" };
        const juce::Identifier sigDenId    { "sigDen" };
        const juce::Identifier lengthId    { "length" };
        const juce::Identifier bpmId       { "bpm" };
        const juce::Identifier hasKeyId    { "hasKey" };
        const juce::Identifier keyId       { "key" };
        const juce::Identifier minorId     { "minor" };
        const juce::Identifier tonicId     { "tonic" };
        const juce::Identifier scaleId     { "scale" };
        const juce::Identifier ppqId       { "sourcePpq" };
        const juce::Identifier loopStartId { "loopStart" };
        const juce::Identifier loopEndId   { "loopEnd" };
        const juce::Identifier mutedId     { "m" };

        const juce::Identifier tickId      { "t" };
        const juce::Identifier lenId       { "l" };
        const juce::Identifier noteId      { "n" };
        const juce::Identifier velId       { "v" };
        const juce::Identifier chanId      { "c" };
        const juce::Identifier ctrlId      { "cc" };
        const juce::Identifier valueId     { "val" };
    }

    int Riff::barLengthTicks() const noexcept
    {
        const int den = juce::jmax (1, timeSigDenominator);
        return juce::jmax (1, timeSigNumerator) * ticksPerQuarter * 4 / den;
    }

    int Riff::numBars() const noexcept
    {
        const int bar = barLengthTicks();
        return juce::jmax (1, (lengthTicks + bar - 1) / bar);
    }

    const ChordEvent* Riff::chordAt (int tick) const noexcept
    {
        for (const auto& c : chords)
            if (tick >= c.tick && tick < c.end())
                return &c;
        return nullptr;
    }

    void Riff::sortEvents()
    {
        std::stable_sort (chords.begin(), chords.end(), [] (const ChordEvent& a, const ChordEvent& b) { return a.tick < b.tick; });

        std::stable_sort (strokes.begin(), strokes.end(), [] (const Stroke& a, const Stroke& b)
        {
            return std::tie (a.tick, a.note, a.channel) < std::tie (b.tick, b.note, b.channel);
        });

        std::stable_sort (controls.begin(), controls.end(), [] (const ControlEvent& a, const ControlEvent& b)
        {
            return a.tick < b.tick;
        });
    }

    juce::ValueTree riffToValueTree (const Riff& riff)
    {
        juce::ValueTree v (riffstate::type);
        v.setProperty (nameId, riff.name, nullptr)
         .setProperty (sigNumId, riff.timeSigNumerator, nullptr)
         .setProperty (sigDenId, riff.timeSigDenominator, nullptr)
         .setProperty (lengthId, riff.lengthTicks, nullptr)
         .setProperty (bpmId, riff.bpm, nullptr)
         .setProperty (hasKeyId, riff.hasKey, nullptr)
         .setProperty (keyId, riff.keySharpsOrFlats, nullptr)
         .setProperty (minorId, riff.keyIsMinor, nullptr)
         .setProperty (tonicId, riff.keyTonic, nullptr)
         .setProperty (scaleId, riff.keyScale, nullptr)
         .setProperty (ppqId, riff.sourcePpq, nullptr)
         .setProperty (loopStartId, riff.loopStart, nullptr)
         .setProperty (loopEndId, riff.loopEnd, nullptr)
         .setProperty (chordPosId, riff.chordPosition, nullptr);

        for (const auto& s : riff.strokes)
        {
            juce::ValueTree c (strokeType);
            c.setProperty (tickId, s.tick, nullptr)
             .setProperty (lenId, s.length, nullptr)
             .setProperty (noteId, s.note, nullptr)
             .setProperty (velId, s.velocity, nullptr)
             .setProperty (chanId, s.channel, nullptr);
            if (s.muted)
                c.setProperty (mutedId, true, nullptr);
            v.appendChild (c, nullptr);
        }

        for (const auto& e : riff.controls)
        {
            juce::ValueTree c (ccType);
            c.setProperty (tickId, e.tick, nullptr)
             .setProperty (chanId, e.channel, nullptr)
             .setProperty (ctrlId, e.controller, nullptr)
             .setProperty (valueId, e.value, nullptr);
            v.appendChild (c, nullptr);
        }

        for (const auto& c : riff.chords)
        {
            juce::ValueTree t (chordType);
            t.setProperty (tickId, c.tick, nullptr)
             .setProperty (lenId, c.length, nullptr)
             .setProperty (rootId, c.chord.root, nullptr)
             .setProperty (typeId, c.chord.type, nullptr)
             .setProperty (bassId, c.chord.bass, nullptr)
             .setProperty (positionId, c.position, nullptr);
            v.appendChild (t, nullptr);
        }

        return v;
    }

    Riff riffFromValueTree (const juce::ValueTree& v)
    {
        Riff r;

        if (! v.hasType (riffstate::type))
            return r;

        r.name               = v.getProperty (nameId, {}).toString();
        r.timeSigNumerator   = juce::jlimit (1, 32, (int) v.getProperty (sigNumId, 4));
        r.timeSigDenominator = juce::jlimit (1, 32, (int) v.getProperty (sigDenId, 4));
        r.lengthTicks        = juce::jmax (1, (int) v.getProperty (lengthId, r.barLengthTicks()));
        r.bpm                = (double) v.getProperty (bpmId, 120.0);
        r.hasKey             = (bool) v.getProperty (hasKeyId, false);
        r.keySharpsOrFlats   = juce::jlimit (-7, 7, (int) v.getProperty (keyId, 0));
        r.keyIsMinor         = (bool) v.getProperty (minorId, false);
        if (r.hasKey)   // older states have only the key signature
            r.setKeyIndex (v.hasProperty (scaleId)
                               ? juce::jlimit (0, numScales - 1, (int) v.getProperty (scaleId)) * 12
                                     + ((int) v.getProperty (tonicId, 0) % 12 + 12) % 12
                               : keyIndexFromSignature (r.keySharpsOrFlats, r.keyIsMinor));
        r.sourcePpq          = (int) v.getProperty (ppqId, 0);
        r.loopStart          = juce::jmax (0, (int) v.getProperty (loopStartId, 0));
        r.loopEnd            = juce::jmax (0, (int) v.getProperty (loopEndId, 0));
        r.chordPosition      = juce::jlimit (1, 4, (int) v.getProperty (chordPosId, 1));

        for (const auto& c : v)
        {
            if (c.hasType (strokeType))
            {
                Stroke s;
                s.tick     = juce::jmax (0, (int) c.getProperty (tickId, 0));
                s.length   = juce::jmax (1, (int) c.getProperty (lenId, ticksPerQuarter / 4));
                s.note     = (int) c.getProperty (noteId, 17);
                s.velocity = juce::jlimit (1, 127, (int) c.getProperty (velId, 100));
                s.channel  = juce::jlimit (1, 16, (int) c.getProperty (chanId, 1));
                s.muted    = (bool) c.getProperty (mutedId, false);
                r.strokes.push_back (s);
            }
            else if (c.hasType (chordType))
            {
                ChordEvent e;
                e.tick = juce::jmax (0, (int) c.getProperty (tickId, 0));
                e.length = juce::jmax (1, (int) c.getProperty (lenId, ticksPerQuarter * 4));
                e.chord.root = juce::jlimit (0, 11, (int) c.getProperty (rootId, 0));
                e.chord.type = juce::jlimit (0, (int) chordTypes().size() - 1, (int) c.getProperty (typeId, 0));
                e.chord.bass = juce::jlimit (-1, 11, (int) c.getProperty (bassId, -1));
                e.position = juce::jlimit (0, 4, (int) c.getProperty (positionId, 0));
                r.chords.push_back (e);
            }
            else if (c.hasType (ccType))
            {
                ControlEvent e;
                e.tick       = juce::jmax (0, (int) c.getProperty (tickId, 0));
                e.channel    = juce::jlimit (1, 16, (int) c.getProperty (chanId, 1));
                e.controller = juce::jlimit (0, 127, (int) c.getProperty (ctrlId, 7));
                e.value      = juce::jlimit (0, 127, (int) c.getProperty (valueId, 0));
                r.controls.push_back (e);
            }
        }

        r.sortEvents();
        return r;
    }

    void Riff::setKeyIndex (int k)
    {
        hasKey = k >= 0;
        if (! hasKey)
            return;

        k = juce::jlimit (0, numKeys - 1, k);
        keyTonic = k % 12;
        keyScale = k / 12;
        keySignatureFromIndex (k, keySharpsOrFlats, keyIsMinor);
    }
}
