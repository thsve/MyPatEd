#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "PluginProcessor.h"
#include "ui/PatLookAndFeel.h"

// Phase 2 window: header (pattern name, Load), toolbar (Play, Loop, Sync, Latch, Speed, Channel,
// status), library placeholder, and a read-only view of the pattern with a playhead.
// Clicking a row label plays that stroke (needs a chord held in RealGuitar).
class MyPatEdAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                          private juce::Timer
{
public:
    explicit MyPatEdAudioProcessorEditor (MyPatEdAudioProcessor&);
    ~MyPatEdAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

    static constexpr int defaultWidth = 1040, defaultHeight = 660;
    static constexpr int minWidth = 860, minHeight = 520;

private:
    void timerCallback() override;
    void paintStatus (juce::Graphics&, juce::Rectangle<int> area);
    void paintPattern (juce::Graphics&, juce::Rectangle<int> area);
    void chooseAndLoadPattern();
    void updateMoreRowsButton();

    // Layout of the stroke grid (set in resized)
    juce::Rectangle<int> gridLabels, gridArea;
    float rowHeight = 18.0f;

    MyPatEdAudioProcessor& processor;
    PatLookAndFeel lookAndFeel;

    juce::TextButton loadButton { juce::String::fromUTF8 ("Load\xe2\x80\xa6") };
    juce::TextButton playButton { "Play" }, loopButton { "Loop" }, syncButton { "Sync" }, latchButton { "Latch" };
    juce::ComboBox speedBox, channelBox;
    juce::TextButton moreRowsButton { "More rows" };

    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboAttachment  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    // Attachments must be declared after the components they control
    std::unique_ptr<ButtonAttachment> loopAttachment, syncAttachment, latchAttachment;
    std::unique_ptr<ComboAttachment> speedAttachment, channelAttachment;

    std::unique_ptr<juce::FileChooser> chooser;
    juce::String message;            // last load result, shown above the grid
    bool messageIsError = false;

    juce::Rectangle<int> headerArea, toolbarArea, libraryArea, patternArea, statusArea, presetBox;
    int lastRiffVersion = -1;
    double lastTick = -1.0;
    int lastNotesOut = -1, lastNotesIn = -1;
    bool lastRunning = false;
    std::array<juce::uint64, 2> lastHeld {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MyPatEdAudioProcessorEditor)
};
