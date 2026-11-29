#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "ui/EditContext.h"

// Riffer's MIDI features, in a call-out from the header's Tools button:
// Dice (new strokes for one bar), Humanize, Quantize swing, Time stretch, Export MIDI.
// Humanize and Swing work on the selected strokes, or on all of them.
class ToolsPanel final : public juce::Component
{
public:
    ToolsPanel (rgpe::EditContext&, std::function<int()> currentBar, std::function<void (bool withChords)> exportMidi);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    juce::Slider& numberBox (juce::Slider&, double min, double max, std::function<juce::String (double)> text,
                             std::function<void (int)> changed, int value);

    rgpe::EditContext& ctx;
    std::function<int()> currentBar;
    std::function<void (bool)> exportMidi;

    juce::ComboBox diceStyle;
    juce::Slider diceDensity, diceVelocityRange;
    juce::TextButton diceButton { "Dice" };

    juce::Slider humanizeTiming, humanizeVelocity;
    juce::TextButton humanizeButton { "Humanize" };

    juce::Slider swingAmount;
    juce::ComboBox swingGrid;
    juce::TextButton swingButton { "Quantize swing" };

    juce::TextButton stretchDouble { juce::String::fromUTF8 ("Stretch \xc3\x97" "2") };
    juce::TextButton stretchHalf { juce::String::fromUTF8 ("Stretch \xc3\x97\xc2\xbd") };

    juce::ToggleButton withChords { "Include the chord lane as notes" };
    juce::TextButton exportButton { juce::String::fromUTF8 ("Export MIDI\xe2\x80\xa6") };

    juce::Random random;
    std::array<juce::Rectangle<int>, 5> sections;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ToolsPanel)
};

// "Drag MIDI": drag the pattern onto a DAW track (RealGuitar's Pattern Manager works the same way).
// With "Include the chord lane as notes" the clip plays RealGuitar on its own.
class DragMidiHandle final : public juce::Component,
                             public juce::SettableTooltipClient
{
public:
    explicit DragMidiHandle (rgpe::EditContext&);

    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }

private:
    rgpe::EditContext& ctx;
    bool dragging = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DragMidiHandle)
};
