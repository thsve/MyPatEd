#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "ui/EditContext.h"
#include "ui/StrokeGrid.h"

// Riffer's chord track, above the stroke grid and lined up with it. The chords are sent to
// RealGuitar while the pattern plays (a chord played into the track takes over while it's held).
//  - Double-click an empty place: add a chord (until the next chord or the end of the bar)
//  - Click a chord to select it, drag it to move, drag its right edge to resize
//  - Double-click a chord, or right-click: the chord picker (type a symbol like Am7/G, or pick
//    root, type and bass), delete, copy to the next bar, transpose
//  - Delete / Backspace deletes the selected chord
// On the left: the key of the pattern (changing it transposes the chords) and transpose - / +.
class ChordLane final : public juce::Component,
                        public juce::SettableTooltipClient
{
public:
    ChordLane (rgpe::EditContext&, StrokeGrid&);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

    void update();   // after the riff changed

    bool flats() const;   // name chords with flats (the key has flats)

private:
    juce::Rectangle<float> laneArea() const;
    float xFor (double tick) const;
    double tickFor (float x) const;
    juce::Rectangle<float> chordRect (const rgpe::ChordEvent&) const;
    int chordAt (juce::Point<float>) const;
    void addChordAt (float x);
    void openPicker (int index);
    void showMenu (int index, float x);

    rgpe::EditContext& ctx;
    StrokeGrid& grid;

    juce::ComboBox keyBox;
    juce::TextButton downButton { "-" }, upButton { "+" };
    bool updating = false;

    int selected = -1;
    enum class Drag { none, move, resize } drag = Drag::none;
    rgpe::EditableRiff dragStart;
    float downX = 0.0f;
    bool moved = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChordLane)
};
