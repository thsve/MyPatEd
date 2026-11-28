#include "PluginEditor.h"

#include <cmath>

#include "Parameters.h"
#include "model/StrokeMap.h"

using namespace rgpe;

std::vector<Stroke> MyPatEdAudioProcessorEditor::clipboard;

namespace
{
    void drawPlaceholder (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& text)
    {
        g.setColour (palette::textDim);
        g.setFont (juce::FontOptions (13.0f));
        g.drawFittedText (text, area, juce::Justification::centred, 4);
    }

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
}

MyPatEdAudioProcessorEditor::MyPatEdAudioProcessorEditor (MyPatEdAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p), ctx (p), properties (ctx), grid (ctx)
{
    setLookAndFeel (&lookAndFeel);
    setWantsKeyboardFocus (true);
    namespace ids = params;

    // ---- Header
    newButton.setTooltip ("Start a new, empty pattern (Ctrl+Z brings the old one back)");
    newButton.onClick = [this] { newPattern(); };
    loadButton.setTooltip ("Load a pattern (.mid): RealGuitar's factory library or your own");
    loadButton.onClick = [this] { chooseAndLoadPattern(); };
    saveButton.setTooltip ("Save the pattern as a .mid file in RealGuitar's format (Documents\\MyPatEd\\Patterns)");
    saveButton.onClick = [this] { chooseAndSavePattern(); };
    for (auto* b : { &newButton, &loadButton, &saveButton })
        addAndMakeVisible (*b);

    // ---- Transport
    playButton.setClickingTogglesState (true);
    playButton.setTooltip ("Play the pattern with the plugin's own transport (when the host isn't playing, or Sync is off)");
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

    // ---- Pattern tool row
    selectTool.setTooltip ("Select (1): click, Ctrl-click, drag a box; drag to move, Alt-drag copies, "
                           "Shift-drag changes the row only, drag the right edge to resize. Double-click draws");
    drawTool.setTooltip ("Draw (6): click a cell to add a stroke, drag right to set its length");
    eraseTool.setTooltip ("Erase (5): click or drag over strokes");
    for (auto* b : { &selectTool, &drawTool, &eraseTool })
    {
        b->setClickingTogglesState (true);
        b->setRadioGroupId (1001);
        addAndMakeVisible (*b);
    }
    selectTool.onClick = [this] { setTool (Tool::select); };
    drawTool.onClick   = [this] { setTool (Tool::draw); };
    eraseTool.onClick  = [this] { setTool (Tool::erase); };
    selectTool.setToggleState (true, juce::dontSendNotification);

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
    newVelocityBox.setTooltip ("Velocity of new strokes. Shift+V gives it to the selected strokes");
    newVelocityBox.onValueChange = [this] { ctx.settings.defaultVelocity = (int) newVelocityBox.getValue(); };
    newVelocityBox.updateText();
    addAndMakeVisible (newVelocityBox);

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

    moreRowsButton.setClickingTogglesState (true);
    moreRowsButton.setTooltip ("Show the rarely used strokes: muted top strums and the 'semitones lower' slide strums");
    moreRowsButton.onClick = [this]
    {
        ctx.settings.showRareRows = moreRowsButton.getToggleState();
        grid.riffChanged();
    };
    addAndMakeVisible (moreRowsButton);

    // ---- Editor parts
    addAndMakeVisible (properties);
    addAndMakeVisible (grid);
    scrollBar.addListener (this);
    scrollBar.setAutoHide (false);
    scrollBar.setColour (juce::ScrollBar::thumbColourId, palette::panelLight.brighter (0.35f));
    scrollBar.setColour (juce::ScrollBar::trackColourId, palette::well);
    addAndMakeVisible (scrollBar);
    grid.onViewChanged = [this]
    {
        scrollBar.setRangeLimits (0.0, (double) juce::jmax (1, ctx.working.riff.lengthTicks), juce::dontSendNotification);
        scrollBar.setCurrentRange (grid.getViewStart(), grid.getViewLength(), juce::dontSendNotification);
    };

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
    scrollBar.removeListener (this);
    setLookAndFeel (nullptr);
}

//==============================================================================
void MyPatEdAudioProcessorEditor::setTool (Tool tool)
{
    ctx.settings.tool = tool;
    selectTool.setToggleState (tool == Tool::select, juce::dontSendNotification);
    drawTool.setToggleState (tool == Tool::draw, juce::dontSendNotification);
    eraseTool.setToggleState (tool == Tool::erase, juce::dontSendNotification);
}

void MyPatEdAudioProcessorEditor::riffOrSelectionChanged()
{
    grid.riffChanged();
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

void MyPatEdAudioProcessorEditor::scrollBarMoved (juce::ScrollBar*, double newRangeStart)
{
    grid.setViewStart (newRangeStart);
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
    grid.zoomToFit();
    properties.setMessage ("New pattern: draw strokes with the Draw tool (6), or double-click a cell.", false);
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
        if (file == juce::File())
            return;

        const auto result = processor.loadPatternFile (file);

        if (result.ok)
        {
            ctx.syncFromProcessor();
            ctx.working.selectAll (false);
            grid.zoomToFit();
            ctx.changed();

            const auto& r = ctx.working.riff;
            juce::String msg = "Loaded " + r.name + ":  " + juce::String (r.timeSigNumerator) + "/" + juce::String (r.timeSigDenominator)
                             + ",  " + barText (r.numBars()) + ",  " + juce::String ((int) r.strokes.size()) + " strokes";
            if (! result.warnings.isEmpty())
                msg << ".  " << result.warnings.joinIntoString ("  ");
            properties.setMessage (msg, false);
        }
        else
        {
            properties.setMessage (file.getFileName() + ": " + result.error, true);
        }
    });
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

        if (processor.savePatternFile (file))
        {
            ctx.syncFromProcessor();
            ctx.changed();
            properties.setMessage ("Saved " + file.getFullPathName(), false);
        }
        else
        {
            properties.setMessage ("Couldn't save " + file.getFullPathName(), true);
        }
    });
}

void MyPatEdAudioProcessorEditor::undo (bool redo)
{
    auto& um = processor.getUndoManager();
    const bool done = redo ? um.redo() : um.undo();

    if (done && ctx.syncFromProcessor())
        ctx.changed();
}

//==============================================================================
bool MyPatEdAudioProcessorEditor::keyPressed (const juce::KeyPress& key)
{
    using KP = juce::KeyPress;
    const auto mods = key.getModifiers();
    const int code = key.getKeyCode();
    const bool ctrl = mods.isCommandDown() || mods.isCtrlDown();
    const bool shift = mods.isShiftDown();
    const bool alt = mods.isAltDown();
    auto& w = ctx.working;
    const auto& s = ctx.settings;
    const int stepTicks = s.gridTicks;   // Shift+Left/Right move by the snap value, also with snap off

    if (ctrl && code == 'Z') { undo (shift); return true; }
    if (ctrl && code == 'Y') { undo (true); return true; }

    if (ctrl && code == 'A') { w.selectAll (true); ctx.selectionChanged(); return true; }

    if (ctrl && code == 'C') { clipboard = edit::copySelection (w); return true; }

    if (ctrl && code == 'X')
    {
        clipboard = edit::copySelection (w);
        ctx.apply ("Cut", [] (EditableRiff& e) { edit::deleteSelected (e); });
        return true;
    }

    if (ctrl && code == 'V')
    {
        const auto at = ctx.insertTick;
        ctx.apply ("Paste", [at] (EditableRiff& e) { edit::paste (e, clipboard, at); });
        return true;
    }

    if (ctrl && code == 'D')
    {
        const int g = s.gridTicks;
        ctx.apply ("Duplicate", [g] (EditableRiff& e) { edit::duplicateSelection (e, g); });
        return true;
    }

    if (code == KP::deleteKey || code == KP::backspaceKey)
    {
        if (ctrl)
            ctx.apply ("Clear all", [] (EditableRiff& e) { e.selectAll (true); edit::deleteSelected (e); });
        else if (w.anySelected())
            ctx.apply ("Delete", [] (EditableRiff& e) { edit::deleteSelected (e); });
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
                processor.previewStroke (ctx.working.riff.strokes[(size_t) sel.front()].note);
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
            ctx.apply ("Move", [dir, stepTicks, rare, first = sel.front()] (EditableRiff& e)
            {
                e = edit::moved (e, first, dir * stepTicks, 0, 1, rare);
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
                processor.previewStroke (w.riff.strokes[(size_t) next].note);
            }
        }
        return true;
    }

    if (code == KP::escapeKey) { w.selectAll (false); ctx.selectionChanged(); return true; }

    if (! ctrl && ! alt)
    {
        switch (code)
        {
            case '1': setTool (Tool::select); return true;
            case '5': setTool (Tool::erase);  return true;
            case '6': setTool (Tool::draw);   return true;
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
            default: break;
        }
    }

    if (code == 'Q' && ! ctrl)
    {
        const int g = s.gridTicks;
        if (alt)
            ctx.apply ("Quantize note off", [g] (EditableRiff& e) { edit::quantizeEnds (e, g); });
        else
            ctx.apply ("Quantize note on", [g] (EditableRiff& e) { edit::quantizeStarts (e, g); });
        return true;
    }

    if (code == 'V' && shift && ! ctrl)
    {
        const int v = s.defaultVelocity;
        ctx.apply ("Default velocity", [v] (EditableRiff& e) { edit::setVelocity (e, v); });
        return true;
    }

    return false;
}

//==============================================================================
void MyPatEdAudioProcessorEditor::timerCallback()
{
    if (ctx.syncFromProcessor())   // load, undo/redo or a project load elsewhere
        ctx.changed();

    if (playButton.getToggleState() != processor.isOwnPlayOn())
        playButton.setToggleState (processor.isOwnPlayOn(), juce::dontSendNotification);

    const auto& player = processor.getPlayer();
    const auto& d = processor.getDisplayState();
    const bool running = player.isRunning();
    const double tick = player.getPatternTick();
    const int out = d.notesOut.load(), in = d.notesIn.load();
    const auto held = player.getHeldChord();

    if (running != lastRunning || out != lastNotesOut || in != lastNotesIn || held != lastHeld
        || (running && std::abs (tick - lastTick) > ticksPerQuarter / 8))
        repaint (statusArea);

    if (running != lastRunning || (running && tick != lastTick))
        grid.repaint();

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

    drawPanel (g, libraryArea.toFloat());
    drawPanelTitle (g, libraryArea.toFloat(), "LIBRARY");
    drawPlaceholder (g, libraryArea.reduced (12, 30), juce::String::fromUTF8 ("Factory and user patterns\n(phase 4)\n\nUse Load\xe2\x80\xa6 for now"));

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
    libraryArea = r.removeFromLeft (juce::jlimit (170, 260, getWidth() / 6));
    r.removeFromLeft (6);
    patternArea = r;

    // Header: pattern name in the middle; New, Load, Save As on the right
    presetBox = juce::Rectangle<int> (juce::jlimit (220, 340, getWidth() / 4), 24).withCentre (headerArea.getCentre());
    auto h = headerArea.reduced (8, 5);
    saveButton.setBounds (h.removeFromRight (104));
    loadButton.setBounds (h.removeFromRight (86));
    newButton.setBounds (h.removeFromRight (64));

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

    // Pattern panel: tool row, properties bar, grid, scroll bar
    auto p = patternArea.reduced (10, 8);
    auto tools = p.removeFromTop (30);
    selectTool.setBounds (tools.removeFromLeft (74));
    drawTool.setBounds (tools.removeFromLeft (70));
    eraseTool.setBounds (tools.removeFromLeft (72));
    tools.removeFromLeft (10);
    snapBox.setBounds (tools.removeFromLeft (92).reduced (0, 3));
    tools.removeFromLeft (6);
    newVelocityBox.setBounds (tools.removeFromLeft (100).reduced (0, 3));
    tools.removeFromLeft (6);
    barsBox.setBounds (tools.removeFromLeft (86).reduced (0, 3));
    tools.removeFromLeft (6);
    sigBox.setBounds (tools.removeFromLeft (70).reduced (0, 3));
    moreRowsButton.setBounds (tools.removeFromRight (132));

    p.removeFromTop (4);
    properties.setBounds (p.removeFromTop (28));
    p.removeFromTop (6);
    scrollBar.setBounds (p.removeFromBottom (12).withTrimmedLeft (StrokeGrid::labelWidth));
    p.removeFromBottom (2);
    grid.setBounds (p);

    processor.setEditorSize ({ getWidth(), getHeight() });
}
