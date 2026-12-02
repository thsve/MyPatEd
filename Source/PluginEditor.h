#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "PluginProcessor.h"
#include "ui/ChordBankEditor.h"
#include "ui/ChordLane.h"
#include "ui/EditContext.h"
#include "ui/Lanes.h"
#include "ui/LibraryPanel.h"
#include "ui/PatLookAndFeel.h"
#include "ui/PropertiesBar.h"
#include "ui/StrokeGrid.h"
#include "ui/TabView.h"
#include "ui/ToolsPanel.h"

// Main window: header (previous/next, pattern name, History, New, Load, Save As), transport
// toolbar, the library panel, and the pattern editor: tool row, properties bar, stroke grid, velocity lane and
// overview. Shortcut keys and the right-click menu follow Riffer (see PLAN.md, phase 3).
class MyPatEdAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                          private juce::Timer
{
public:
    explicit MyPatEdAudioProcessorEditor (MyPatEdAudioProcessor&);
    ~MyPatEdAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    static constexpr int defaultWidth = 1180, defaultHeight = 720;
    static constexpr int minWidth = 1040, minHeight = 600;

    // Editing commands, shared by the keys and the right-click menu
    enum class Command
    {
        undo = 1, redo, cut, copy, paste, duplicate, remove, clearAll, selectAll, deselect,
        quantizeStarts, quantizeEnds, defaultVelocity, mute, unmute, deoverlap, roundVelocity5,
        roundVelocity10, loopFromSelection, clearLoop, toggleShape
    };
    void perform (Command);

private:
    void timerCallback() override;
    void paintStatus (juce::Graphics&, juce::Rectangle<int> area);
    void chooseAndLoadPattern();
    void loadFile (const juce::File&, bool play);
    void step (int direction);   // previous / next pattern in the library
    void chooseAndSavePattern();
    void newPattern();
    void setTool (rgpe::Tool);
    void riffOrSelectionChanged();
    void updatePatternControls();
    void showContextMenu();
    void showHistoryMenu();
    void showToolsPanel();
    void setView (rgpe::View);
    void exportPattern (bool withChords);

    MyPatEdAudioProcessor& processor;
    PatLookAndFeel lookAndFeel;
    std::unique_ptr<ChordBankWindow> bankWindow;   // the chord bank editor, when open (after lookAndFeel: closed first)
    void openBankEditor();
    rgpe::EditContext ctx;

    // Header
    juce::TextButton prevButton { "<" }, nextButton { ">" };
    juce::TextButton toolsButton { juce::String::fromUTF8 ("Tools \xe2\x96\xbe") };
    DragMidiHandle dragHandle { ctx };
    juce::TextButton historyButton { juce::String::fromUTF8 ("History \xe2\x96\xbe") };
    juce::TextButton newButton { "New" };
    juce::TextButton loadButton { juce::String::fromUTF8 ("Load\xe2\x80\xa6") };
    juce::TextButton saveButton { juce::String::fromUTF8 ("Save As\xe2\x80\xa6") };

    // Transport
    juce::TextButton playButton { "Play" }, loopButton { "Loop" }, syncButton { "Sync" }, latchButton { "Latch" };
    juce::ComboBox speedBox, channelBox;

    // Pattern tool row: the seven tools (keys 1-7), snap, velocity of new strokes, follow, feedback
    std::array<juce::TextButton, 7> toolButtons;
    juce::ComboBox snapBox;
    juce::Slider newVelocityBox;
    juce::TextButton followButton { "Follow" }, feedbackButton { "Feedback" }, shapeButton { "Shape" };

    // Second row, right of the properties: pattern length, time signature, more rows
    juce::ComboBox barsBox, sigBox, positionBox;
    juce::TextButton moreRowsButton { "More rows" };

    LibraryPanel libraryPanel;
    PropertiesBar properties;
    StrokeGrid grid;
    TabView tabView { ctx, grid };
    juce::ComboBox viewBox;
    ChordLane chordLane;
    VelocityLane velocityLane;
    Overview overview;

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
