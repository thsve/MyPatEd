#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "PluginProcessor.h"
#include "ui/PatLookAndFeel.h"

// Phase 0 window: the final layout (header, toolbar, library panel, pattern area) with
// placeholders, the Stroke Map rows, host status and the routing-test switch.
class MyPatEdAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                          private juce::Timer
{
public:
    explicit MyPatEdAudioProcessorEditor (MyPatEdAudioProcessor&);
    ~MyPatEdAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int defaultWidth = 1040, defaultHeight = 660;
    static constexpr int minWidth = 800, minHeight = 520;

private:
    void timerCallback() override;
    void paintStatus (juce::Graphics&, juce::Rectangle<int> area);
    void paintStrokeRows (juce::Graphics&, juce::Rectangle<int> area);

    MyPatEdAudioProcessor& processor;
    PatLookAndFeel lookAndFeel;

    juce::TextButton testStrumButton { "Test strum" };
    juce::TextButton moreRowsButton { "More rows" };

    juce::Rectangle<int> headerArea, toolbarArea, libraryArea, patternArea;
    bool lastPlaying = false;
    int lastNotesOut = -1, lastNotesIn = -1;
    double lastPpq = -1.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MyPatEdAudioProcessorEditor)
};
