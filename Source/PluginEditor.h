#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "PluginProcessor.h"
#include "ui/EditContext.h"
#include "ui/PatLookAndFeel.h"
#include "ui/PropertiesBar.h"
#include "ui/StrokeGrid.h"

// Main window: header (pattern name, New, Load, Save As), transport toolbar, library placeholder,
// and the pattern editor (tool row, properties bar, stroke grid, scroll bar).
// Shortcut keys follow Riffer (see PLAN.md, phase 3).
class MyPatEdAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                          private juce::Timer,
                                          private juce::ScrollBar::Listener
{
public:
    explicit MyPatEdAudioProcessorEditor (MyPatEdAudioProcessor&);
    ~MyPatEdAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    static constexpr int defaultWidth = 1100, defaultHeight = 680;
    static constexpr int minWidth = 900, minHeight = 540;

private:
    void timerCallback() override;
    void scrollBarMoved (juce::ScrollBar*, double newRangeStart) override;
    void paintStatus (juce::Graphics&, juce::Rectangle<int> area);
    void chooseAndLoadPattern();
    void chooseAndSavePattern();
    void newPattern();
    void setTool (rgpe::Tool);
    void riffOrSelectionChanged();
    void updatePatternControls();
    void undo (bool redo);

    MyPatEdAudioProcessor& processor;
    PatLookAndFeel lookAndFeel;
    rgpe::EditContext ctx;

    // Header
    juce::TextButton newButton { "New" };
    juce::TextButton loadButton { juce::String::fromUTF8 ("Load\xe2\x80\xa6") };
    juce::TextButton saveButton { juce::String::fromUTF8 ("Save As\xe2\x80\xa6") };

    // Transport
    juce::TextButton playButton { "Play" }, loopButton { "Loop" }, syncButton { "Sync" }, latchButton { "Latch" };
    juce::ComboBox speedBox, channelBox;

    // Pattern tool row
    juce::TextButton selectTool { "Select" }, drawTool { "Draw" }, eraseTool { "Erase" };
    juce::ComboBox snapBox, barsBox, sigBox;
    juce::Slider newVelocityBox;
    juce::TextButton moreRowsButton { "More rows" };

    PropertiesBar properties;
    StrokeGrid grid;
    juce::ScrollBar scrollBar { false };

    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboAttachment  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    // Attachments must be declared after the components they control
    std::unique_ptr<ButtonAttachment> loopAttachment, syncAttachment, latchAttachment;
    std::unique_ptr<ComboAttachment> speedAttachment, channelAttachment;

    std::unique_ptr<juce::FileChooser> chooser;
    bool updatingControls = false;

    juce::Rectangle<int> headerArea, toolbarArea, libraryArea, patternArea, statusArea, presetBox;
    double lastTick = -1.0;
    int lastNotesOut = -1, lastNotesIn = -1;
    bool lastRunning = false;
    std::array<juce::uint64, 2> lastHeld {};

    static std::vector<rgpe::Stroke> clipboard;   // shared by all open editors

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MyPatEdAudioProcessorEditor)
};
