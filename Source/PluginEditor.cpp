#include "PluginEditor.h"

#include <cmath>

#include "Parameters.h"
#include "model/StrokeMap.h"

using namespace rgpe;

std::vector<Stroke> MyPatEdAudioProcessorEditor::clipboard;

namespace
{
    const juce::File factoryLibraryFolder { "C:\\Program Files (x86)\\MusicLab\\RealGuitar 6\\Loops\\Pattern Library" };

    juce::String barText (int bars)
    {
        return juce::String (bars) + (bars == 1 ? " bar" : " bars");
    }

    struct SnapChoice { int id; const char* name; int ticks; };
    const SnapChoice snapChoices[] = {
        { 1, "Snap off", 1 },
        { 2, "1/4", 1920 }, { 3, "1/8", 960 }, { 4, "1/16", 480 }, { 5, "1/32", 240 },
        { 6, "1/4T", 1280 }, { 7, "1/8T", 640 }, { 8, "1/16T", 320 },
    };

    const juce::StringArray timeSignatures { "2/4", "3/4", "4/4", "5/4", "6/4", "7/4", "3/8", "6/8", "9/8", "12/8" };
    const int barChoices[] = { 1, 2, 3, 4, 5, 6, 7, 8, 12, 16, 24, 32 };

    // The seven tools, in Riffer's key order
    struct ToolInfo { Tool tool; const char* name; const char* tip; };
    const ToolInfo toolInfos[] = {
        { Tool::select, "Select", "Select (1): click, Ctrl-click, drag a box; drag to move, Alt-drag copies, Shift-drag changes the row only, "
                                  "drag the right edge to resize. Double-click draws, Ctrl+Alt-click splits" },
        { Tool::strum,  "Strum",  "Strum (2): click and drag up for a down strum, down for an up strum. Shift: muted, Alt: slow, Ctrl: top strum" },
        { Tool::split,  "Split",  "Split (3): click a stroke to cut it in two at the grid line" },
        { Tool::glue,   "Glue",   "Glue (4): click a stroke to join it with the next one on its row" },
        { Tool::erase,  "Erase",  "Erase (5): click or drag over strokes" },
        { Tool::draw,   "Draw",   "Draw (6): click a cell to add a stroke, drag right to set its length. In the velocity lane: draw velocities" },
        { Tool::mute,   "Mute",   "Mute (7): click a stroke (or one of the selected) to mute or unmute. Muted strokes don't play and aren't saved to files" },
    };
}

MyPatEdAudioProcessorEditor::MyPatEdAudioProcessorEditor (MyPatEdAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p), ctx (p), properties (ctx), grid (ctx),
      chordLane (ctx, grid), velocityLane (ctx, grid), overview (ctx, grid)
{
    setLookAndFeel (&lookAndFeel);
    setWantsKeyboardFocus (true);
    namespace ids = params;

    // ---- Header
    historyButton.setTooltip ("Undo history: pick a step to go back (or forward) to it");
    historyButton.onClick = [this] { showHistoryMenu(); };
    newButton.setTooltip ("Start a new, empty pattern (Ctrl+Z brings the old one back)");
    newButton.onClick = [this] { newPattern(); };
    loadButton.setTooltip ("Load a pattern (.mid): RealGuitar's factory library or your own");
    loadButton.onClick = [this] { chooseAndLoadPattern(); };
    saveButton.setTooltip ("Save the pattern as a .mid file in RealGuitar's format (Documents\\MyPatEd\\Patterns)");
    saveButton.onClick = [this] { chooseAndSavePattern(); };
    for (auto* b : { &historyButton, &newButton, &loadButton, &saveButton })
        addAndMakeVisible (*b);

    toolsButton.setTooltip ("Dice, Humanize, Quantize swing, Time stretch, Export MIDI");
    toolsButton.onClick = [this] { showToolsPanel(); };
    addAndMakeVisible (toolsButton);
    addAndMakeVisible (dragHandle);

    prevButton.setTooltip ("Previous pattern in the library list (follows the filters)");
    nextButton.setTooltip ("Next pattern in the library list (follows the filters)");
    prevButton.onClick = [this] { step (-1); };
    nextButton.onClick = [this] { step (1); };
    addAndMakeVisible (prevButton);
    addAndMakeVisible (nextButton);

    // ---- Library
    libraryPanel.onLoad = [this] (const juce::File& f, bool play) { loadFile (f, play); };
    libraryPanel.getHostTempo = [this] { return processor.getDisplayState().bpm.load(); };
    libraryPanel.setCurrentFile (processor.getCurrentPatternFile());
    addAndMakeVisible (libraryPanel);

    // ---- Transport
    playButton.setClickingTogglesState (true);
    playButton.setTooltip ("Play the pattern with the plugin's own transport (when the host isn't playing, or Sync is off). "
                           "It loops the loop area when there is one");
    playButton.onClick = [this] { processor.setOwnPlay (playButton.getToggleState()); };
    addAndMakeVisible (playButton);

    for (auto* b : { &loopButton, &syncButton, &latchButton })
    {
        b->setClickingTogglesState (true);
        addAndMakeVisible (*b);
    }

    loopButton.setTooltip ("Repeat the pattern. Off: play it once from the song start");
    syncButton.setTooltip ("Follow the host's transport: the pattern starts at bar 1 of the song and repeats");
    latchButton.setTooltip ("Keep the last chord held after you release its keys, until the next chord");

    speedBox.addItemList (ids::speedNames, 1);
    speedBox.setTooltip ("Half or double time");
    addAndMakeVisible (speedBox);

    for (int ch = 1; ch <= 16; ++ch)
        channelBox.addItem ("Ch " + juce::String (ch), ch);
    channelBox.setTooltip ("MIDI channel for the strokes sent to RealGuitar");
    addAndMakeVisible (channelBox);

    auto& state = processor.getState();
    loopAttachment    = std::make_unique<ButtonAttachment> (state, ids::loop, loopButton);
    syncAttachment    = std::make_unique<ButtonAttachment> (state, ids::sync, syncButton);
    latchAttachment   = std::make_unique<ButtonAttachment> (state, ids::latch, latchButton);
    speedAttachment   = std::make_unique<ComboAttachment> (state, ids::speed, speedBox);
    channelAttachment = std::make_unique<ComboAttachment> (state, ids::outChannel, channelBox);

    // ---- Tool row
    for (size_t i = 0; i < toolButtons.size(); ++i)
    {
        auto& b = toolButtons[i];
        b.setButtonText (toolInfos[i].name);
        b.setTooltip (toolInfos[i].tip);
        b.onClick = [this, i] { setTool (toolInfos[i].tool); };
        addAndMakeVisible (b);
    }
    setTool (Tool::select);

    for (const auto& c : snapChoices)
        snapBox.addItem (c.name, c.id);
    snapBox.setSelectedId (4, juce::dontSendNotification);
    snapBox.setTooltip ("Snap to grid (J toggles). Also the step for Q (quantize) and Shift+Left/Right");
    snapBox.onChange = [this]
    {
        for (const auto& c : snapChoices)
            if (c.id == snapBox.getSelectedId())
            {
                ctx.settings.snapOn = c.ticks > 1;
                if (c.ticks > 1)
                    ctx.settings.gridTicks = c.ticks;
            }
        grid.repaint();
    };
    addAndMakeVisible (snapBox);

    newVelocityBox.setSliderStyle (juce::Slider::LinearBarVertical);
    newVelocityBox.setTextBoxStyle (juce::Slider::TextBoxAbove, false, 100, 20);
    newVelocityBox.setRange (1.0, 127.0, 1.0);
    newVelocityBox.setValue (ctx.settings.defaultVelocity, juce::dontSendNotification);
    newVelocityBox.setMouseDragSensitivity (400);
    newVelocityBox.textFromValueFunction = [] (double v) { return "New vel " + juce::String ((int) v); };
    newVelocityBox.valueFromTextFunction = [] (const juce::String& t) { return (double) t.retainCharacters ("0123456789").getIntValue(); };
    newVelocityBox.setTooltip ("Velocity of new strokes. Shift+V (or the right-click menu) gives it to the selected strokes");
    newVelocityBox.onValueChange = [this] { ctx.settings.defaultVelocity = (int) newVelocityBox.getValue(); };
    newVelocityBox.updateText();
    addAndMakeVisible (newVelocityBox);

    followButton.setClickingTogglesState (true);
    followButton.setTooltip ("Auto scroll (F): the view follows the playhead");
    followButton.onClick = [this] { ctx.settings.followPlayhead = followButton.getToggleState(); };
    addAndMakeVisible (followButton);

    feedbackButton.setClickingTogglesState (true);
    feedbackButton.setToggleState (ctx.settings.feedback, juce::dontSendNotification);
    feedbackButton.setTooltip ("Feedback: play strokes when you click, draw or move them (RealGuitar needs a chord held)");
    feedbackButton.onClick = [this] { ctx.settings.feedback = feedbackButton.getToggleState(); };
    addAndMakeVisible (feedbackButton);

    shapeButton.setClickingTogglesState (true);
    shapeButton.setTooltip ("Shape: the selected chord's fingering over the String / Bass rows, each string on the row of the stroke "
                            "that plays it. Click a chord in the chord lane to select it; while playing it follows the playhead");
    shapeButton.onClick = [this] { ctx.settings.showShape = shapeButton.getToggleState(); grid.repaint(); };
    addAndMakeVisible (shapeButton);

    // ---- Second row (right part)
    for (auto b : barChoices)
        barsBox.addItem (barText (b), b);
    barsBox.setTooltip ("Pattern length. Strokes past the end are removed (Ctrl+Z brings them back)");
    barsBox.onChange = [this]
    {
        if (updatingControls || barsBox.getSelectedId() <= 0)
            return;
        const int bars = barsBox.getSelectedId();
        ctx.apply ("Pattern length", [bars] (EditableRiff& e) { edit::setBars (e, bars); });
    };
    addAndMakeVisible (barsBox);

    sigBox.addItemList (timeSignatures, 1);
    sigBox.setTooltip ("Time signature of the pattern (the number of bars is kept)");
    sigBox.onChange = [this]
    {
        if (updatingControls || sigBox.getSelectedId() <= 0)
            return;
        const auto sig = timeSignatures[sigBox.getSelectedId() - 1];
        const int num = sig.upToFirstOccurrenceOf ("/", false, false).getIntValue();
        const int den = sig.fromFirstOccurrenceOf ("/", false, false).getIntValue();
        ctx.apply ("Time signature", [num, den] (EditableRiff& e) { edit::setTimeSignature (e, num, den); });
    };
    addAndMakeVisible (sigBox);

    for (int pos = 1; pos <= 4; ++pos)
        positionBox.addItem ("Pos " + chordPositionName (pos), pos);
    positionBox.setTooltip ("RealGuitar chord position (I-IV) for the pattern: sent to RealGuitar as CC 111 "
                            "(turn on MIDI CC Automation in RealGuitar's Setup panel). Chords can have their own in the chord picker. "
                            "Note names and the Tab view follow it");
    positionBox.onChange = [this]
    {
        if (updatingControls || positionBox.getSelectedId() <= 0)
            return;
        const int pos = positionBox.getSelectedId();
        ctx.apply ("Chord position", [pos] (EditableRiff& e) { e.riff.chordPosition = pos; });
    };
    addAndMakeVisible (positionBox);

    moreRowsButton.setClickingTogglesState (true);
    moreRowsButton.setTooltip ("Show the rarely used strokes: muted top strums and the 'semitones lower' slide strums");
    moreRowsButton.onClick = [this]
    {
        ctx.settings.showRareRows = moreRowsButton.getToggleState();
        grid.riffChanged();
        overview.repaint();
    };
    addAndMakeVisible (moreRowsButton);

    // ---- Editor parts
    addAndMakeVisible (properties);
    addAndMakeVisible (grid);
    addChildComponent (tabView);
    tabView.onContextMenu = [this] { showContextMenu(); };

    viewBox.addItem ("Strokes", 1);
    viewBox.addItem ("Tab", 2);
    viewBox.setSelectedId (1, juce::dontSendNotification);
    viewBox.setTooltip ("Strokes, or the same strokes as tablature with the frets of the chord lane's chords (T)");
    viewBox.onChange = [this] { setView (viewBox.getSelectedId() == 2 ? View::tab : View::strokes); };
    addAndMakeVisible (viewBox);
    addAndMakeVisible (chordLane);
    addAndMakeVisible (velocityLane);
    addAndMakeVisible (overview);
    grid.onViewChanged = [this] { chordLane.repaint(); tabView.repaint(); velocityLane.repaint(); overview.repaint(); };
    grid.onContextMenu = [this] { showContextMenu(); };
    chordLane.onEditBanks = [this] { openBankEditor(); };

    ctx.onChanged = [this] { riffOrSelectionChanged(); };
    riffOrSelectionChanged();

    // Read the saved size first: setResizeLimits resizes (and resized() saves the size)
    const auto saved = processor.getEditorSize();
    setResizable (true, true);
    setResizeLimits (minWidth, minHeight, 2400, 1600);
    setSize (saved.x >= minWidth ? saved.x : defaultWidth, saved.y >= minHeight ? saved.y : defaultHeight);

    startTimerHz (30);
}

MyPatEdAudioProcessorEditor::~MyPatEdAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

//==============================================================================
void MyPatEdAudioProcessorEditor::setTool (Tool tool)
{
    ctx.settings.tool = tool;

    for (size_t i = 0; i < toolButtons.size(); ++i)
        toolButtons[i].setToggleState (toolInfos[i].tool == tool, juce::dontSendNotification);
}

void MyPatEdAudioProcessorEditor::riffOrSelectionChanged()
{
    grid.riffChanged();
    tabView.repaint();
    chordLane.update();
    repaint (statusArea);   // the key and scale in the status row
    velocityLane.repaint();
    overview.repaint();
    properties.update();
    updatePatternControls();
    repaint (headerArea);
}

void MyPatEdAudioProcessorEditor::updatePatternControls()
{
    const juce::ScopedValueSetter<bool> guard (updatingControls, true);
    const auto& riff = ctx.working.riff;

    const int bars = riff.numBars();
    if (barsBox.indexOfItemId (bars) >= 0 && riff.lengthTicks % riff.barLengthTicks() == 0)
        barsBox.setSelectedId (bars, juce::dontSendNotification);
    else
        barsBox.setText (barText (bars), juce::dontSendNotification);

    positionBox.setSelectedId (juce::jlimit (1, 4, riff.chordPosition), juce::dontSendNotification);

    const auto sig = juce::String (riff.timeSigNumerator) + "/" + juce::String (riff.timeSigDenominator);
    if (const int i = timeSignatures.indexOf (sig); i >= 0)
        sigBox.setSelectedId (i + 1, juce::dontSendNotification);
    else
        sigBox.setText (sig, juce::dontSendNotification);

    int hidden = 0;
    for (const auto& s : riff.strokes)
        if (const auto* info = findStroke (s.note); info != nullptr && info->rareRow)
            ++hidden;

    moreRowsButton.setButtonText (hidden > 0 ? "More rows (" + juce::String (hidden) + ")" : juce::String ("More rows"));
}

//==============================================================================
void MyPatEdAudioProcessorEditor::newPattern()
{
    const auto before = ctx.working.riff;
    Riff fresh;
    fresh.timeSigNumerator = before.timeSigNumerator;
    fresh.timeSigDenominator = before.timeSigDenominator;
    fresh.lengthTicks = fresh.barLengthTicks();
    fresh.bpm = before.bpm;

    ctx.working.riff = fresh;
    ctx.working.selectAll (false);
    ctx.commit ("New pattern", before);
    processor.setCurrentPatternFile ({});
    grid.zoomToFit();
    properties.setMessage ("New pattern: draw strokes with Draw (6) or Strum (2), or double-click a cell.", false);
}

void MyPatEdAudioProcessorEditor::chooseAndLoadPattern()
{
    auto start = processor.getLastFolder();
    if (! start.isDirectory())
        start = factoryLibraryFolder.isDirectory() ? factoryLibraryFolder
                                                   : juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);

    chooser = std::make_unique<juce::FileChooser> ("Load a pattern", start, "*.mid;*.midi");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
    {
        const auto file = fc.getResult();
        if (file != juce::File())
            loadFile (file, false);
    });
}

void MyPatEdAudioProcessorEditor::loadFile (const juce::File& file, bool play)
{
    const auto result = processor.loadPatternFile (file);

    if (result.ok)
    {
        ctx.syncFromProcessor();
        ctx.working.selectAll (false);
        grid.zoomToFit();
        ctx.changed();
        libraryPanel.setCurrentFile (file);

        const auto& r = ctx.working.riff;
        juce::String msg = "Loaded " + r.name + ":  " + juce::String (r.timeSigNumerator) + "/" + juce::String (r.timeSigDenominator)
                         + ",  " + barText (r.numBars()) + ",  " + juce::String ((int) r.strokes.size()) + " strokes";
        if (! result.warnings.isEmpty())
            msg << ".  " << result.warnings.joinIntoString ("  ");
        properties.setMessage (msg, false);

        // Double-click: audition with the own transport (unless the host is playing it already)
        if (play && ! processor.getDisplayState().hostPlaying.load())
            processor.setOwnPlay (true);
    }
    else
    {
        properties.setMessage (file.getFileName() + ": " + result.error, true);
    }
}

void MyPatEdAudioProcessorEditor::step (int direction)
{
    const auto file = libraryPanel.adjacent (processor.getCurrentPatternFile(), direction);
    if (file != juce::File())
        loadFile (file, false);
}

void MyPatEdAudioProcessorEditor::chooseAndSavePattern()
{
    auto folder = MyPatEdAudioProcessor::userPatternFolder();
    folder.createDirectory();

    const auto& riff = ctx.working.riff;
    const auto name = juce::File::createLegalFileName (riff.name.isNotEmpty() ? riff.name : juce::String ("My pattern"));

    chooser = std::make_unique<juce::FileChooser> ("Save the pattern", folder.getChildFile (name + ".mid"), "*.mid");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this] (const juce::FileChooser& fc)
    {
        auto file = fc.getResult();
        if (file == juce::File())
            return;

        if (! file.hasFileExtension ("mid;midi"))
            file = file.withFileExtension ("mid");

        if (file.isAChildOf (factoryLibraryFolder))
        {
            properties.setMessage ("The factory library is read-only. Save your patterns in Documents\\MyPatEd\\Patterns.", true);
            return;
        }

        int muted = 0;
        for (const auto& s : ctx.working.riff.strokes)
            muted += s.muted ? 1 : 0;

        if (processor.savePatternFile (file))
        {
            ctx.syncFromProcessor();
            ctx.changed();
            libraryPanel.rescan();
            libraryPanel.setCurrentFile (file);
            juce::String msg = "Saved " + file.getFullPathName();
            if (muted > 0)
                msg << "  (" << muted << " muted " << (muted == 1 ? "stroke was" : "strokes were") << " left out)";
            properties.setMessage (msg, false);
        }
        else
        {
            properties.setMessage ("Couldn't save " + file.getFullPathName(), true);
        }
    });
}

//==============================================================================
void MyPatEdAudioProcessorEditor::perform (Command c)
{
    auto& w = ctx.working;
    const auto& s = ctx.settings;
    const int g = s.gridTicks;

    switch (c)
    {
        case Command::undo:
        case Command::redo:
        {
            auto& um = processor.getUndoManager();
            if ((c == Command::redo ? um.redo() : um.undo()) && ctx.syncFromProcessor())
                ctx.changed();
            break;
        }

        case Command::copy:      clipboard = edit::copySelection (w); break;
        case Command::cut:
            clipboard = edit::copySelection (w);
            ctx.apply ("Cut", [] (EditableRiff& e) { edit::deleteSelected (e); });
            break;
        case Command::paste:
        {
            const auto at = ctx.insertTick;
            ctx.apply ("Paste", [at] (EditableRiff& e) { edit::paste (e, clipboard, at); });
            break;
        }
        case Command::duplicate: ctx.apply ("Duplicate", [g] (EditableRiff& e) { edit::duplicateSelection (e, g); }); break;
        case Command::remove:
            if (w.anySelected())
                ctx.apply ("Delete", [] (EditableRiff& e) { edit::deleteSelected (e); });
            break;
        case Command::clearAll:  ctx.apply ("Clear all", [] (EditableRiff& e) { e.selectAll (true); edit::deleteSelected (e); }); break;
        case Command::selectAll: w.selectAll (true); ctx.selectionChanged(); break;
        case Command::deselect:  w.selectAll (false); ctx.selectionChanged(); break;
        case Command::quantizeStarts: ctx.apply ("Quantize note on", [g] (EditableRiff& e) { edit::quantizeStarts (e, g); }); break;
        case Command::quantizeEnds:   ctx.apply ("Quantize note off", [g] (EditableRiff& e) { edit::quantizeEnds (e, g); }); break;
        case Command::defaultVelocity:
        {
            const int v = s.defaultVelocity;
            ctx.apply ("Fix velocity", [v] (EditableRiff& e) { edit::setVelocity (e, v); });
            break;
        }
        case Command::mute:
        case Command::unmute:
        {
            const bool m = c == Command::mute;
            ctx.apply (m ? "Mute" : "Unmute", [m] (EditableRiff& e) { edit::setMuted (e, e.selectedIndices(), m); });
            break;
        }
        case Command::deoverlap:       ctx.apply ("Deoverlap", [] (EditableRiff& e) { edit::deoverlap (e); }); break;
        case Command::roundVelocity5:  ctx.apply ("Round velocity", [] (EditableRiff& e) { edit::roundVelocities (e, 5); }); break;
        case Command::roundVelocity10: ctx.apply ("Round velocity", [] (EditableRiff& e) { edit::roundVelocities (e, 10); }); break;
        case Command::loopFromSelection:
            if (w.anySelected())
                ctx.apply ("Loop area", [g] (EditableRiff& e) { edit::loopAreaFromSelection (e, g); });
            break;
        case Command::clearLoop: ctx.apply ("Clear loop area", [] (EditableRiff& e) { edit::setLoopArea (e, 0, 0); }); break;
        case Command::toggleShape:
            shapeButton.setToggleState (! shapeButton.getToggleState(), juce::sendNotification);
            break;
    }
}

void MyPatEdAudioProcessorEditor::openBankEditor()
{
    if (bankWindow != nullptr)
    {
        bankWindow->toFront (true);
        return;
    }

    bankWindow = std::make_unique<ChordBankWindow> (processor, lookAndFeel,
        [this] { ctx.changed(); },                                  // saved: '*' marks, names, Tab view
        [safe = juce::Component::SafePointer<MyPatEdAudioProcessorEditor> (this)]
        {
            juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->bankWindow.reset(); });
        });
}

void MyPatEdAudioProcessorEditor::showContextMenu()
{
    const auto& w = ctx.working;
    const bool sel = w.anySelected();
    const bool any = ! w.riff.strokes.empty();
    auto& um = processor.getUndoManager();
    using C = Command;

    juce::PopupMenu m;
    m.addItem ((int) C::undo, "Undo " + um.getUndoDescription() + "\tCtrl+Z", um.canUndo());
    m.addItem ((int) C::redo, "Redo " + um.getRedoDescription() + "\tCtrl+Shift+Z", um.canRedo());
    m.addSeparator();
    m.addItem ((int) C::cut, "Cut\tCtrl+X", sel);
    m.addItem ((int) C::copy, "Copy\tCtrl+C", sel);
    m.addItem ((int) C::duplicate, "Duplicate\tCtrl+D", sel);
    m.addItem ((int) C::paste, "Paste\tCtrl+V", ! clipboard.empty());
    m.addItem ((int) C::remove, "Delete\tDelete", sel);
    m.addItem ((int) C::clearAll, "Clear all\tCtrl+Delete", any);
    m.addItem ((int) C::selectAll, "Select all\tCtrl+A", any);
    m.addSeparator();
    m.addItem ((int) C::mute, "Mute selected", sel);
    m.addItem ((int) C::unmute, "Unmute selected", sel);
    m.addItem ((int) C::deoverlap, "Deoverlap strokes", any);
    m.addItem ((int) C::defaultVelocity, "Fix velocity to " + juce::String (ctx.settings.defaultVelocity) + "\tShift+V", sel);
    m.addItem ((int) C::roundVelocity5, "Round velocity to 5", sel);
    m.addItem ((int) C::roundVelocity10, "Round velocity to 10", sel);
    m.addItem ((int) C::quantizeStarts, "Quantize note on\tQ", sel);
    m.addItem ((int) C::quantizeEnds, "Quantize note off\tAlt+Q", sel);
    m.addSeparator();
    m.addItem ((int) C::loopFromSelection, "Loop area from selection\tP", sel);
    m.addItem ((int) C::clearLoop, "Clear loop area", w.riff.hasLoopArea());
    m.addSeparator();
    m.addItem ((int) C::toggleShape, "Show the chord shape", true, ctx.settings.showShape);

    // What is written on the strokes
    using ND = NoteDisplay;
    const auto nd = ctx.settings.noteDisplay;
    juce::PopupMenu names;
    names.addItem (200, "Off", true, nd == ND::off);
    names.addItem (201, "Pitch (from the chord lane)", true, nd == ND::pitch);
    names.addItem (202, "Fret (string:fret on the basses)", true, nd == ND::fret);
    names.addItem (203, "Pitch and fret", true, nd == ND::pitchAndFret);
    names.addItem (204, "Velocity", true, nd == ND::velocity);
    names.addSeparator();
    names.addItem (210, "Middle C = C3 (RealGuitar, Cubase)", true, ctx.settings.middleCOctave == 3);
    names.addItem (211, "Middle C = C4", true, ctx.settings.middleCOctave == 4);
    m.addSubMenu ("Note names", names);

    m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [safe = juce::Component::SafePointer (this)] (int id)
    {
        if (safe == nullptr || id <= 0)
            return;

        if (id >= 200 && id <= 204)
        {
            safe->ctx.settings.noteDisplay = (NoteDisplay) (id - 200);
            safe->grid.repaint();
            safe->properties.repaint();
        }
        else if (id == 210 || id == 211)
        {
            safe->ctx.settings.middleCOctave = id == 210 ? 3 : 4;
            safe->grid.repaint();
            safe->properties.repaint();
        }
        else
        {
            safe->perform ((Command) id);
        }
    });
}

void MyPatEdAudioProcessorEditor::setView (View v)
{
    // The stroke grid stays laid out underneath: it keeps the zoom and scroll both views share
    ctx.settings.view = v;
    const bool tab = v == View::tab;
    grid.setVisible (! tab);
    tabView.setVisible (tab);
    viewBox.setSelectedId (tab ? 2 : 1, juce::dontSendNotification);
    viewBox.toFront (false);
    (tab ? static_cast<juce::Component&> (tabView) : grid).grabKeyboardFocus();
}

void MyPatEdAudioProcessorEditor::showToolsPanel()
{
    auto currentBar = [this]
    {
        const auto& player = processor.getPlayer();
        const double tick = player.isRunning() ? player.getPatternTick() : (double) ctx.insertTick;
        return (int) (tick / juce::jmax (1, ctx.working.riff.barLengthTicks()));
    };

    auto panel = std::make_unique<ToolsPanel> (ctx, currentBar, [this] (bool withChords) { exportPattern (withChords); });
    juce::CallOutBox::launchAsynchronously (std::move (panel), toolsButton.getBounds(), this);
}

void MyPatEdAudioProcessorEditor::exportPattern (bool withChords)
{
    auto folder = processor.getLastFolder();
    if (! folder.isDirectory() || folder.isAChildOf (factoryLibraryFolder) || folder == factoryLibraryFolder)
        folder = MyPatEdAudioProcessor::userPatternFolder();
    folder.createDirectory();

    const auto& riff = ctx.working.riff;
    const auto name = juce::File::createLegalFileName ((riff.name.isNotEmpty() ? riff.name : juce::String ("Pattern"))
                                                       + (withChords ? " (with chords)" : ""));

    chooser = std::make_unique<juce::FileChooser> ("Export MIDI", folder.getChildFile (name + ".mid"), "*.mid");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this, withChords] (const juce::FileChooser& fc)
    {
        auto file = fc.getResult();
        if (file == juce::File())
            return;
        if (! file.hasFileExtension ("mid;midi"))
            file = file.withFileExtension ("mid");

        if (file.isAChildOf (factoryLibraryFolder))
        {
            properties.setMessage ("The factory library is read-only.", true);
            return;
        }

        if (writePattern (ctx.working.riff, file, 0, withChords))
            properties.setMessage ("Exported " + file.getFullPathName() + (withChords ? "  (with the chord lane as notes)" : ""), false);
        else
            properties.setMessage ("Couldn't export " + file.getFullPathName(), true);
    });
}

void MyPatEdAudioProcessorEditor::showHistoryMenu()
{
    auto& um = processor.getUndoManager();
    const auto undos = um.getUndoDescriptions();   // most recent first
    const auto redos = um.getRedoDescriptions();   // next first
    const int maxItems = 30;

    juce::PopupMenu m;
    for (int i = juce::jmin (redos.size(), maxItems); --i >= 0;)
        m.addItem (1000 + i, juce::String::fromUTF8 ("\xe2\x86\xbb ") + redos[i]);   // redo i+1 steps

    m.addSectionHeader (undos.isEmpty() && redos.isEmpty() ? juce::String ("No history yet") : juce::String ("Now"));

    for (int i = 0; i < juce::jmin (undos.size(), maxItems); ++i)
        m.addItem (1 + i, undos[i]);                                                    // undo i+1 steps

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&historyButton),
                     [safe = juce::Component::SafePointer (this)] (int id)
    {
        if (safe == nullptr || id <= 0)
            return;

        auto& u = safe->processor.getUndoManager();
        if (id >= 1000)
            for (int n = 0; n <= id - 1000; ++n) u.redo();
        else
            for (int n = 0; n < id; ++n) u.undo();

        if (safe->ctx.syncFromProcessor())
            safe->ctx.changed();
    });
}

//==============================================================================
bool MyPatEdAudioProcessorEditor::keyPressed (const juce::KeyPress& key)
{
    using KP = juce::KeyPress;
    using C = Command;
    const auto mods = key.getModifiers();
    const int code = key.getKeyCode();
    const bool ctrl = mods.isCommandDown() || mods.isCtrlDown();
    const bool shift = mods.isShiftDown();
    const bool alt = mods.isAltDown();
    auto& w = ctx.working;
    const auto& s = ctx.settings;

    if (ctrl)
    {
        switch (code)
        {
            case 'Z': perform (shift ? C::redo : C::undo); return true;
            case 'Y': perform (C::redo); return true;
            case 'A': perform (C::selectAll); return true;
            case 'C': perform (C::copy); return true;
            case 'X': perform (C::cut); return true;
            case 'V': perform (C::paste); return true;
            case 'D': perform (C::duplicate); return true;
            default: break;
        }
    }

    if (code == KP::deleteKey || code == KP::backspaceKey)
    {
        perform (ctrl ? C::clearAll : C::remove);
        return true;
    }

    if (code == KP::upKey || code == KP::downKey)
    {
        const int dir = code == KP::upKey ? 1 : -1;

        if (ctrl)
        {
            const int d = dir * (shift ? 10 : 1);
            ctx.apply ("Velocity", [d] (EditableRiff& e) { edit::changeVelocity (e, d); });
        }
        else if (w.anySelected())
        {
            const bool rare = s.showRareRows;
            ctx.apply ("Change row", [dir, rare] (EditableRiff& e) { edit::moveRows (e, -dir, rare); });
            if (const auto sel = ctx.working.selectedIndices(); ! sel.empty())
                ctx.preview (ctx.working.riff.strokes[(size_t) sel.front()].note, ctx.working.riff.strokes[(size_t) sel.front()].tick);
        }
        return true;
    }

    if (code == KP::leftKey || code == KP::rightKey)
    {
        const int dir = code == KP::rightKey ? 1 : -1;
        const auto sel = w.selectedIndices();

        if (shift && ! sel.empty())
        {
            const bool rare = s.showRareRows;
            const int step = s.gridTicks;   // the snap value, also with snap off
            ctx.apply ("Move", [dir, step, rare, first = sel.front()] (EditableRiff& e)
            {
                e = edit::moved (e, first, dir * step, 0, 1, rare);
            });
        }
        else
        {
            const int from = sel.empty() ? -1 : (dir > 0 ? sel.back() : sel.front());
            const int next = edit::neighbourOnRow (w, from, dir);
            if (next >= 0)
            {
                w.selectOnly (next);
                ctx.selectionChanged();
                ctx.preview (w.riff.strokes[(size_t) next].note, w.riff.strokes[(size_t) next].tick);
            }
        }
        return true;
    }

    if (code == KP::escapeKey) { perform (C::deselect); return true; }

    if (! ctrl && ! alt)
    {
        if (code >= '1' && code <= '7')
        {
            setTool (toolInfos[code - '1'].tool);
            return true;
        }

        switch (code)
        {
            case 'J':
                snapBox.setSelectedId (s.snapOn ? 1 : [this] {
                    for (const auto& c : snapChoices)
                        if (c.ticks == ctx.settings.gridTicks)
                            return c.id;
                    return 4; }());
                return true;

            case 'H':
            case 'G':
            {
                const auto& player = processor.getPlayer();
                const double centre = player.isRunning() ? player.getPatternTick() : grid.getViewCentre();
                grid.zoomBy (code == 'H' ? 1.5 : 1.0 / 1.5, centre);
                return true;
            }

            case 'F':
                followButton.setToggleState (! followButton.getToggleState(), juce::sendNotification);
                return true;

            case 'P':
                perform (C::loopFromSelection);
                return true;

            case 'T':
                setView (ctx.settings.view == View::tab ? View::strokes : View::tab);
                return true;

            default: break;
        }
    }

    if (code == 'Q' && ! ctrl) { perform (alt ? C::quantizeEnds : C::quantizeStarts); return true; }
    if (code == 'V' && shift && ! ctrl) { perform (C::defaultVelocity); return true; }

    return false;
}

//==============================================================================
void MyPatEdAudioProcessorEditor::timerCallback()
{
    if (ctx.syncFromProcessor())   // load, undo/redo or a project load elsewhere
        ctx.changed();

    libraryPanel.setCurrentFile (processor.getCurrentPatternFile());
    libraryPanel.hostTempoChanged();

    if (playButton.getToggleState() != processor.isOwnPlayOn())
        playButton.setToggleState (processor.isOwnPlayOn(), juce::dontSendNotification);

    const auto& player = processor.getPlayer();
    const auto& d = processor.getDisplayState();
    const bool running = player.isRunning();
    const double tick = player.getPatternTick();
    const int out = d.notesOut.load(), in = d.notesIn.load();
    const auto held = player.getHeldChord();

    // While playing, the chord lane's selection follows the playhead (the grid's chord shape shows it)
    if (running)
    {
        const auto& chords = ctx.working.riff.chords;
        const auto* atPlayhead = ctx.working.riff.chordAt ((int) tick);
        const int index = atPlayhead != nullptr ? (int) (atPlayhead - chords.data()) : ctx.selectedChord;
        if (index != ctx.selectedChord)
        {
            ctx.selectedChord = index;
            chordLane.repaint();
            grid.repaint();
        }
    }

    if (running != lastRunning || out != lastNotesOut || in != lastNotesIn || held != lastHeld
        || (running && std::abs (tick - lastTick) > ticksPerQuarter / 8))
        repaint (statusArea);

    if (running != lastRunning || (running && tick != lastTick))
    {
        // Auto scroll: page the view when the playhead leaves it
        if (running && ctx.settings.followPlayhead)
        {
            const double start = grid.getViewStart(), length = grid.getViewLength();
            if (tick < start || tick > start + length * 0.95)
                grid.setViewStart (tick - length * 0.05);
        }

        grid.repaint();
        tabView.repaint();
        overview.repaint();
    }

    lastRunning = running;
    lastTick = tick;
    lastNotesOut = out;
    lastNotesIn = in;
    lastHeld = held;
}

//==============================================================================
void MyPatEdAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (palette::background);

    // Header: product name, pattern name
    drawPanel (g, headerArea.toFloat());
    g.setColour (palette::text);
    g.setFont (juce::FontOptions (15.0f, juce::Font::bold).withKerningFactor (0.12f));
    g.drawText ("MY RG PATTERN EDITOR", headerArea.reduced (14, 0), juce::Justification::centredLeft, false);

    g.setColour (palette::well);
    g.fillRoundedRectangle (presetBox.toFloat(), 5.0f);
    g.setColour (palette::outline);
    g.drawRoundedRectangle (presetBox.toFloat().reduced (0.5f), 5.0f, 1.0f);
    g.setFont (juce::FontOptions (13.0f));
    const auto& riff = ctx.working.riff;
    const bool empty = riff.strokes.empty() && riff.name.isEmpty();
    g.setColour (empty ? palette::textDim : palette::text);
    g.drawText (riff.name.isNotEmpty() ? riff.name : (empty ? juce::String ("New pattern") : juce::String ("Untitled")),
                presetBox.reduced (10, 0), juce::Justification::centred, true);

    drawPanel (g, toolbarArea.toFloat());
    paintStatus (g, statusArea);

    drawPanel (g, patternArea.toFloat());
}

void MyPatEdAudioProcessorEditor::paintStatus (juce::Graphics& g, juce::Rectangle<int> area)
{
    const auto& d = processor.getDisplayState();
    const auto& player = processor.getPlayer();
    const auto& riff = ctx.working.riff;
    const bool running = player.isRunning();
    const bool own = running && ! (d.hostPlaying.load() && processor.getState().getRawParameterValue (params::sync)->load() > 0.5f);

    auto r = area;
    g.setFont (juce::FontOptions (13.0f));
    g.setColour (running ? palette::accent : palette::textDim);
    g.drawText (running ? juce::String::fromUTF8 (own ? "\xe2\x96\xb6 Own" : "\xe2\x96\xb6 Host") : juce::String ("Stopped"),
                r.removeFromLeft (64), juce::Justification::centredLeft, false);

    const double tick = player.getPatternTick();
    const int beatTicks = ticksPerQuarter * 4 / juce::jmax (1, riff.timeSigDenominator);
    const int bar = (int) (tick / riff.barLengthTicks()) + 1;
    const int beat = (int) (std::fmod (tick, (double) riff.barLengthTicks()) / beatTicks) + 1;
    const double bpm = d.bpm.load();

    g.setColour (palette::text);
    const juce::String pos = (bpm > 0.0 ? juce::String (bpm, 1) + " BPM" : juce::String ("-- BPM"))
                           + "    Bar " + juce::String (bar) + "." + juce::String (beat) + " / " + juce::String (riff.numBars());
    g.drawText (pos, r.removeFromLeft (190), juce::Justification::centredLeft, false);

    // The key and scale in full ("A natural minor"); the Key box has only room for "Am"
    g.setColour (riff.hasKey ? palette::text : palette::textDim);
    g.drawText ("Key: " + (riff.hasKey ? keyFullName (riff.keyIndex()) : juce::String ("none")),
                r.removeFromLeft (190), juce::Justification::centredLeft, true);

    const auto held = player.getHeldChord();
    juce::StringArray names;
    for (int n = 0; n < 128; ++n)
        if ((held[(size_t) (n / 64)] >> (n % 64)) & 1u)
            names.add (noteName (n));

    g.setColour (names.isEmpty() ? palette::textDim : palette::strokeBass);
    g.drawText ("Chord: " + (names.isEmpty() ? juce::String ("none") : names.joinIntoString (" ")),
                r.removeFromLeft (juce::jmax (140, r.getWidth() - 150)), juce::Justification::centredLeft, true);

    g.setColour (palette::textDim);
    g.drawText ("In " + juce::String (d.notesIn.load()) + "  Out " + juce::String (d.notesOut.load()),
                r, juce::Justification::centredRight, false);
}

void MyPatEdAudioProcessorEditor::resized()
{
    auto r = getLocalBounds().reduced (8);

    headerArea = r.removeFromTop (40);
    r.removeFromTop (6);
    toolbarArea = r.removeFromTop (40);
    r.removeFromTop (6);
    libraryArea = r.removeFromLeft (juce::jlimit (200, 300, getWidth() / 5));
    r.removeFromLeft (6);
    patternArea = r;
    libraryPanel.setBounds (libraryArea);

    // Header: pattern name in the middle; History, New, Load, Save As on the right
    auto h = headerArea.reduced (8, 5);
    saveButton.setBounds (h.removeFromRight (96));
    loadButton.setBounds (h.removeFromRight (78));
    newButton.setBounds (h.removeFromRight (60));
    historyButton.setBounds (h.removeFromRight (92));
    toolsButton.setBounds (h.removeFromRight (80));
    dragHandle.setBounds (h.removeFromRight (104));
    // The pattern name with < > between the title and the buttons, centred when there's room
    const int titleRight = headerArea.getX() + 14 + 222;
    const int spaceLeft = titleRight + 40, spaceRight = dragHandle.getX() - 40;   // room for < and >
    const int boxWidth = juce::jlimit (120, 320, spaceRight - spaceLeft - 8);
    const int centre = juce::jlimit (spaceLeft + boxWidth / 2, spaceRight - boxWidth / 2, headerArea.getCentreX());
    presetBox = juce::Rectangle<int> (boxWidth, 24).withCentre ({ centre, headerArea.getCentreY() });
    prevButton.setBounds (presetBox.getX() - 32, presetBox.getY() - 3, 30, 30);
    nextButton.setBounds (presetBox.getRight() + 2, presetBox.getY() - 3, 30, 30);

    // Transport toolbar
    auto t = toolbarArea.reduced (8, 5);
    playButton.setBounds (t.removeFromLeft (76));
    loopButton.setBounds (t.removeFromLeft (76));
    syncButton.setBounds (t.removeFromLeft (76));
    latchButton.setBounds (t.removeFromLeft (80));
    t.removeFromLeft (6);
    speedBox.setBounds (t.removeFromLeft (60).reduced (0, 2));
    t.removeFromLeft (6);
    channelBox.setBounds (t.removeFromLeft (76).reduced (0, 2));
    t.removeFromLeft (14);
    statusArea = t;

    // Pattern panel, row 1: tools, snap, new velocity, follow, feedback
    auto p = patternArea.reduced (10, 8);
    auto row1 = p.removeFromTop (30);
    for (auto& b : toolButtons)
        b.setBounds (row1.removeFromLeft (49));
    row1.removeFromLeft (8);
    snapBox.setBounds (row1.removeFromLeft (82).reduced (0, 3));
    row1.removeFromLeft (6);
    newVelocityBox.setBounds (row1.removeFromLeft (94).reduced (0, 3));
    feedbackButton.setBounds (row1.removeFromRight (96));
    followButton.setBounds (row1.removeFromRight (80));
    shapeButton.setBounds (row1.removeFromRight (72));

    // Row 2: properties of the selection; pattern length, time signature, more rows on the right
    p.removeFromTop (4);
    auto row2 = p.removeFromTop (28);
    moreRowsButton.setBounds (row2.removeFromRight (112));
    row2.removeFromRight (4);
    positionBox.setBounds (row2.removeFromRight (78).reduced (0, 2));
    row2.removeFromRight (4);
    sigBox.setBounds (row2.removeFromRight (66).reduced (0, 2));
    row2.removeFromRight (6);
    barsBox.setBounds (row2.removeFromRight (84).reduced (0, 2));
    row2.removeFromRight (10);
    properties.setBounds (row2);

    // Chord lane, grid, velocity lane, overview
    p.removeFromTop (6);
    chordLane.setBounds (p.removeFromTop (24));
    p.removeFromTop (3);
    overview.setBounds (p.removeFromBottom (24));
    p.removeFromBottom (4);
    velocityLane.setBounds (p.removeFromBottom (juce::jlimit (44, 80, p.getHeight() / 6)));
    p.removeFromBottom (2);
    grid.setBounds (p);
    tabView.setBounds (p);
    viewBox.setBounds (p.getX(), p.getY(), StrokeGrid::labelWidth - 8, StrokeGrid::rulerHeight - 1);
    viewBox.toFront (false);

    processor.setEditorSize ({ getWidth(), getHeight() });
}
