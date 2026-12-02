#pragma once

#include <functional>

#include "PluginProcessor.h"
#include "model/MidiTools.h"
#include "model/RiffEdit.h"

// Shared by the editor's parts (stroke grid, properties bar, toolbar): the working copy of the
// riff with its selection, the edit settings, and the way changes reach the processor.
namespace rgpe
{
    // What is written on the strokes (String 1-4 and Bass I/II get pitch or fret from the chord lane)
    enum class NoteDisplay { off, pitch, fret, pitchAndFret, velocity };

    // Riffer's tools, numbered like its keys: 1 Select, 2 Strum, 3 Split, 4 Glue, 5 Erase, 6 Draw, 7 Mute
    enum class Tool { select, strum, split, glue, erase, draw, mute };

    // The pattern area shows the strokes, or the same strokes as tablature (Riffer's two modes)
    enum class View { strokes, tab };

    struct EditSettings
    {
        Tool tool = Tool::select;
        int gridTicks = ticksPerQuarter / 4;   // snap value (1/16)
        bool snapOn = true;
        int defaultVelocity = 100;
        bool showRareRows = false;
        int lastLength = ticksPerQuarter / 4;  // length of new strokes (the last one drawn or resized)
        bool feedback = true;                  // play strokes when they're clicked, drawn or moved
        bool followPlayhead = false;           // auto scroll (F)
        NoteDisplay noteDisplay = NoteDisplay::pitch;
        View view = View::strokes;
        int middleCOctave = 3;                 // 3: RealGuitar and Cubase (60 = C3); 4: 60 = C4
        bool showShape = false;                // the selected chord's shape over the String / Bass rows (Shape button)

        // Tools panel (phase 6): kept while the window is open
        tools::DiceSettings dice;
        int humanizeTiming = 10;               // % of a 1/16
        int humanizeVelocity = 8;              // +-
        int swingAmount = 50;                  // 0 straight .. 100 triplet feel
        int swingGrid = ticksPerQuarter / 2;   // 1/8
        bool dragWithChords = true;            // Drag MIDI / export: include the chord lane as notes

        int grid() const noexcept { return snapOn ? gridTicks : 1; }
        int minLength() const noexcept { return snapOn ? gridTicks : ticksPerQuarter / 32; }
    };

    class EditContext
    {
    public:
        explicit EditContext (MyPatEdAudioProcessor& p) : processor (p) { syncFromProcessor(); }

        MyPatEdAudioProcessor& processor;
        EditableRiff working;
        EditSettings settings;
        int insertTick = 0;                    // where Paste goes (last click in the grid)
        int selectedChord = -1;                // the chord lane's selected chord (follows the playhead while playing)
        std::function<void()> onChanged;       // riff or selection changed: repaint, update the bars

        // The fingering the plugin assumes RealGuitar plays for a chord of the chord lane: from the
        // RealGuitar user chord bank in use, or the plugin's own voicing (in the chord's position)
        GuitarVoicing voicingFor (const ChordEvent& c) const
        {
            return chordVoicing (c.chord, namingPosition (working.riff.positionOf (c)), processor.getChordBank());
        }

        // Sends the working riff to the processor without an undo step (while dragging)
        void live()
        {
            processor.setRiff (working.riff);
            knownVersion = processor.getRiffVersion();
            changed();
        }

        // One undo step from `before` to the working riff
        void commit (const juce::String& actionName, const Riff& before)
        {
            processor.commitEdit (actionName, before, working.riff);
            knownVersion = processor.getRiffVersion();
            changed();
        }

        // Applies an edit to the working copy as one undo step
        template <typename Fn>
        void apply (const juce::String& actionName, Fn&& fn)
        {
            const auto before = working.riff;
            fn (working);
            working.normalise();
            commit (actionName, before);
        }

        void selectionChanged() { changed(); }

        // Plays a stroke (if Feedback is on) with the chord the chord lane has at that tick
        void preview (int note, int tick)
        {
            if (! settings.feedback || note < 1 || note > 22)
                return;

            const auto* chord = working.riff.chordAt (tick);
            processor.previewStroke (note, chord != nullptr ? keyboardNotes (chord->chord) : std::vector<int> {},
                                     chord != nullptr ? working.riff.positionOf (*chord) : working.riff.chordPosition);
        }

        // Picks up changes made elsewhere (load, undo/redo, project load). True if there was one.
        bool syncFromProcessor()
        {
            if (processor.getRiffVersion() == knownVersion)
                return false;

            working.setRiffKeepSelectionIfSameSize (processor.getRiff());
            knownVersion = processor.getRiffVersion();
            return true;
        }

        void changed() { if (onChanged) onChanged(); }

    private:
        int knownVersion = -1;
    };
}
