#include "model/PatternFile.h"

#include <cmath>
#include <deque>
#include <map>

#include "model/StrokeMap.h"

namespace rgpe
{
    namespace
    {
        // The chord lane is kept in pattern files as text events, which RealGuitar ignores:
        // "MyPatEd chord <symbol> <length in file ticks>"
        const juce::String chordTag { "MyPatEd chord " };
        const juce::String positionTag { "MyPatEd chord position " };
        const juce::String scaleTag { "MyPatEd key " };   // tonic and scale beyond what a key signature says   // the pattern's chord position (1..5)

        bool isPlaceholderName (const juce::String& s)
        {
            return s.trim().isEmpty() || s.trim().equalsIgnoreCase ("untitled");
        }

        bool fitsResolution (const Riff& riff, int ppq)
        {
            if (ppq <= 0 || ticksPerQuarter % ppq != 0)
                return false;

            const int f = ticksPerQuarter / ppq;
            auto fits = [f] (int t) { return t % f == 0; };

            if (! fits (riff.lengthTicks))
                return false;

            for (const auto& s : riff.strokes)
                if (! fits (s.tick) || ! fits (s.end()))
                    return false;

            for (const auto& e : riff.controls)
                if (! fits (e.tick))
                    return false;

            for (const auto& c : riff.chords)
                if (! fits (c.tick) || ! fits (c.end()))
                    return false;

            return true;
        }
    }

    PatternReadResult readPattern (juce::InputStream& in)
    {
        PatternReadResult result;
        auto& riff = result.riff;
        riff.strokes.clear();

        juce::MidiFile mf;
        int format = -1;

        // Note-offs are paired below, first in first out. JUCE's own pairing treats a doubled
        // note-on (same note, same time; 16 factory files have them) as a retrigger and cuts the
        // first copy to zero length.
        if (! mf.readFrom (in, false, &format))
        {
            result.error = "This isn't a readable MIDI file.";
            return result;
        }

        const int ppq = mf.getTimeFormat();

        if (ppq <= 0)
        {
            result.error = "MIDI files with SMPTE timing aren't supported.";
            return result;
        }

        result.fileFormat = format;
        result.fileTracks = mf.getNumTracks();
        riff.sourcePpq = ppq;

        if (ticksPerQuarter % ppq != 0)
            result.warnings.add ("The file's resolution (" + juce::String (ppq) + " per quarter) doesn't divide "
                                 + juce::String (ticksPerQuarter) + ", so times are rounded.");

        auto toTicks = [ppq] (double fileTicks)
        {
            return (int) std::llround (fileTicks * ticksPerQuarter / ppq);
        };

        bool gotSig = false, gotTempo = false;
        int scaleKey = -1;   // from the plugin's own key text event
        int endOfTrack = 0;
        juce::String noteTrackName, anyName;
        std::vector<size_t> unmatched;   // indexes into riff.strokes

        for (int t = 0; t < mf.getNumTracks(); ++t)
        {
            const auto* seq = mf.getTrack (t);
            juce::String trackName;
            bool trackHasNotes = false;
            std::map<int, std::deque<size_t>> open;   // (channel, note) -> strokes waiting for a note-off

            for (int i = 0; i < seq->getNumEvents(); ++i)
            {
                const auto& m = seq->getEventPointer (i)->message;
                const int tick = toTicks (m.getTimeStamp());

                if (m.isNoteOff())   // includes note-on velocity 0 (JUCE puts note-offs first at equal times)
                {
                    auto it = open.find (m.getChannel() * 128 + m.getNoteNumber());

                    if (it != open.end() && ! it->second.empty())
                    {
                        auto& s = riff.strokes[it->second.front()];
                        it->second.pop_front();
                        s.length = tick - s.tick;

                        if (s.length <= 0)
                        {
                            s.length = 1;
                            result.warnings.addIfNotAlreadyThere ("Some notes have no length; they were given the shortest length.");
                        }
                    }
                }
                else if (m.isEndOfTrackMetaEvent())
                {
                    endOfTrack = juce::jmax (endOfTrack, tick);
                }
                else if (m.isTimeSignatureMetaEvent())
                {
                    int num = 4, den = 4;
                    m.getTimeSignatureInfo (num, den);

                    if (! gotSig)
                    {
                        riff.timeSigNumerator = juce::jlimit (1, 32, num);
                        riff.timeSigDenominator = juce::jlimit (1, 32, den);
                        gotSig = true;
                    }
                    else if (num != riff.timeSigNumerator || den != riff.timeSigDenominator)
                    {
                        result.warnings.addIfNotAlreadyThere ("The file changes time signature; the first one is used.");
                    }
                }
                else if (m.isTempoMetaEvent())
                {
                    if (! gotTempo && m.getTempoSecondsPerQuarterNote() > 0.0)
                    {
                        riff.bpm = 60.0 / m.getTempoSecondsPerQuarterNote();
                        gotTempo = true;
                    }
                }
                else if (m.isKeySignatureMetaEvent())
                {
                    if (! riff.hasKey)
                    {
                        riff.hasKey = true;
                        riff.keySharpsOrFlats = juce::jlimit (-7, 7, m.getKeySignatureNumberOfSharpsOrFlats());
                        riff.keyIsMinor = ! m.isKeySignatureMajorKey();
                        riff.setKeyIndex (keyIndexFromSignature (riff.keySharpsOrFlats, riff.keyIsMinor));
                    }
                }
                else if (m.isTextMetaEvent() && m.getMetaEventType() == 1
                         && m.getTextFromTextMetaEvent().startsWith (chordTag)
                         && ! m.getTextFromTextMetaEvent().startsWith (positionTag))
                {
                    juce::StringArray parts;
                    parts.addTokens (m.getTextFromTextMetaEvent().substring (chordTag.length()), " ", {});
                    if (parts.size() >= 2)
                        if (const auto chord = parseChord (parts[0]))
                            riff.chords.push_back ({ tick, juce::jmax (1, toTicks (parts[1].getDoubleValue())), *chord,
                                                     parts.size() >= 3 ? juce::jlimit (0, 4, parts[2].getIntValue()) : 0 });
                }
                else if (m.isTextMetaEvent() && m.getMetaEventType() == 1
                         && m.getTextFromTextMetaEvent().startsWith (scaleTag))
                {
                    scaleKey = m.getTextFromTextMetaEvent().substring (scaleTag.length()).getIntValue();
                }
                else if (m.isTextMetaEvent() && m.getMetaEventType() == 1
                         && m.getTextFromTextMetaEvent().startsWith (positionTag))
                {
                    riff.chordPosition = juce::jlimit (1, 4, m.getTextFromTextMetaEvent().substring (positionTag.length()).getIntValue());
                }
                else if (m.isTrackNameEvent())
                {
                    trackName = m.getTextFromTextMetaEvent();

                    if (anyName.isEmpty() && ! isPlaceholderName (trackName))
                        anyName = trackName;
                }
                else if (m.isNoteOn())
                {
                    trackHasNotes = true;

                    if (! isStrokeNote (m.getNoteNumber()))
                    {
                        ++result.skippedNotes;
                        continue;
                    }

                    Stroke s;
                    s.tick = tick;
                    s.note = m.getNoteNumber();
                    s.velocity = juce::jlimit (1, 127, (int) m.getVelocity());
                    s.channel = m.getChannel();
                    s.length = 0;   // set by its note-off

                    open[s.channel * 128 + s.note].push_back (riff.strokes.size());
                    riff.strokes.push_back (s);
                }
                else if (m.isController())
                {
                    riff.controls.push_back ({ tick, m.getChannel(), m.getControllerNumber(), m.getControllerValue() });
                }
            }

            if (trackHasNotes && noteTrackName.isEmpty() && ! isPlaceholderName (trackName))
                noteTrackName = trackName;

            for (const auto& [key, waiting] : open)
                for (auto i : waiting)
                {
                    unmatched.push_back (i);
                    ++result.unmatchedNotes;
                }
        }

        riff.name = noteTrackName.isNotEmpty() ? noteTrackName : anyName;

        // Length: whole bars covering the end of track and every note. In 461 factory files the end of
        // track sits on the last note-off instead of the bar line (e.g. tick 420 of a 480-tick bar).
        int lastEnd = 0;
        for (size_t i = 0; i < riff.strokes.size(); ++i)
        {
            const auto& s = riff.strokes[i];
            lastEnd = juce::jmax (lastEnd, s.length > 0 ? s.end() : s.tick + 1);
        }
        for (const auto& e : riff.controls)
            lastEnd = juce::jmax (lastEnd, e.tick);

        {
            const int bar = riff.barLengthTicks();
            const int end = juce::jmax (1, endOfTrack, lastEnd);
            riff.lengthTicks = ((end + bar - 1) / bar) * bar;
        }

        for (auto i : unmatched)
        {
            auto& s = riff.strokes[i];
            s.length = juce::jmax (1, riff.lengthTicks - s.tick);
        }

        if (result.skippedNotes > 0)
            result.warnings.add (juce::String (result.skippedNotes) + " notes outside RealGuitar's Stroke Map (1-22) were left out.");

        if (result.unmatchedNotes > 0)
            result.warnings.add (juce::String (result.unmatchedNotes) + " notes had no note-off; they last to the end.");

        if (scaleKey >= 0)   // the plugin's own tonic and scale win over the key signature
            riff.setKeyIndex (juce::jlimit (0, numKeys - 1, scaleKey));

        riff.sortEvents();
        result.ok = true;
        return result;
    }

    PatternReadResult readPattern (const juce::File& file)
    {
        juce::FileInputStream in (file);

        if (! in.openedOk())
        {
            PatternReadResult r;
            r.error = "Couldn't open " + file.getFileName() + ".";
            return r;
        }

        auto r = readPattern (in);

        if (r.ok && r.riff.name.isEmpty())
            r.riff.name = file.getFileNameWithoutExtension();

        return r;
    }

    int choosePpq (const Riff& riff)
    {
        for (int ppq : { riff.sourcePpq, 480, 960 })
            if (fitsResolution (riff, ppq))
                return ppq;

        return ticksPerQuarter;
    }

    bool writePattern (const Riff& riff, juce::OutputStream& out, int ppq, bool includeChordNotes)
    {
        if (ppq <= 0)
            ppq = choosePpq (riff);

        auto toFile = [ppq] (int tick)
        {
            return (double) std::llround ((double) tick * ppq / ticksPerQuarter);
        };

        const double end = toFile (riff.lengthTicks);

        // Track 1: tempo, time signature, key
        juce::MidiMessageSequence meta;
        meta.addEvent (juce::MidiMessage::timeSignatureMetaEvent (riff.timeSigNumerator, riff.timeSigDenominator).withTimeStamp (0));

        if (riff.hasKey)
            meta.addEvent (juce::MidiMessage::keySignatureMetaEvent (riff.keySharpsOrFlats, riff.keyIsMinor).withTimeStamp (0));

        const double bpm = riff.bpm > 0.0 ? riff.bpm : 120.0;
        meta.addEvent (juce::MidiMessage::tempoMetaEvent ((int) std::llround (60.0e6 / bpm)).withTimeStamp (0));
        meta.addEvent (juce::MidiMessage::endOfTrack().withTimeStamp (end));

        // Track 2: the strokes. At equal times: note-offs, then controllers, then note-ons.
        // (addEvent puts an event after the ones already there with the same time.)
        juce::MidiMessageSequence notes;

        if (riff.name.isNotEmpty())
            notes.addEvent (juce::MidiMessage::textMetaEvent (3, riff.name).withTimeStamp (0));

        if (riff.hasKey && riff.keyScale >= 2)   // a key signature says only major or (natural) minor
            notes.addEvent (juce::MidiMessage::textMetaEvent (1, scaleTag + juce::String (riff.keyIndex())).withTimeStamp (0));

        if (riff.chordPosition != 1)
            notes.addEvent (juce::MidiMessage::textMetaEvent (1, positionTag + juce::String (riff.chordPosition)).withTimeStamp (0));

        for (const auto& c : riff.chords)
            notes.addEvent (juce::MidiMessage::textMetaEvent (1, chordTag + chordName (c.chord, false) + " "
                                                                 + juce::String ((juce::int64) toFile (c.length))
                                                                 + (c.position > 0 ? " " + juce::String (c.position) : juce::String()))
                                .withTimeStamp (toFile (c.tick)));

        if (includeChordNotes)
            for (const auto& c : riff.chords)
                for (auto n : keyboardNotes (c.chord))
                    notes.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) 0).withTimeStamp (toFile (c.end())));

        for (const auto& s : riff.strokes)   // note-off = note-on with velocity 0, like the factory files
            if (! s.muted)
                notes.addEvent (juce::MidiMessage::noteOn (s.channel, s.note, (juce::uint8) 0).withTimeStamp (toFile (s.end())));

        for (const auto& e : riff.controls)
            notes.addEvent (juce::MidiMessage::controllerEvent (e.channel, e.controller, e.value).withTimeStamp (toFile (e.tick)));

        if (includeChordNotes)   // before the strokes at the same time, so RealGuitar has the chord first
            for (const auto& c : riff.chords)
                for (auto n : keyboardNotes (c.chord))
                    notes.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) 100).withTimeStamp (toFile (c.tick)));

        for (const auto& s : riff.strokes)
            if (! s.muted)
                notes.addEvent (juce::MidiMessage::noteOn (s.channel, s.note, (juce::uint8) s.velocity).withTimeStamp (toFile (s.tick)));

        notes.addEvent (juce::MidiMessage::endOfTrack().withTimeStamp (end));

        juce::MidiFile mf;
        mf.setTicksPerQuarterNote (ppq);
        mf.addTrack (meta);
        mf.addTrack (notes);
        return mf.writeTo (out, 1);
    }

    bool writePattern (const Riff& riff, const juce::File& file, int ppq, bool includeChordNotes)
    {
        juce::TemporaryFile temp (file);

        {
            juce::FileOutputStream out (temp.getFile());

            if (! out.openedOk() || ! writePattern (riff, out, ppq, includeChordNotes))
                return false;

            out.flush();

            if (out.getStatus().failed())
                return false;
        }

        return temp.overwriteTargetFileWithTemporary();
    }
}
