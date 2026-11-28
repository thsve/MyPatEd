#include "PluginEditor.h"

#include <cmath>

#include "Parameters.h"
#include "model/StrokeMap.h"

namespace
{
    juce::Colour colourFor (rgpe::StrokeGroup group)
    {
        using G = rgpe::StrokeGroup;

        switch (group)
        {
            case G::full:     return palette::strokeFull;
            case G::slide:    return palette::strokeFull.darker (0.25f);
            case G::muted:    return palette::strokeMuted;
            case G::mutedTop: return palette::strokeMuted.darker (0.25f);
            case G::slow:     return palette::strokeSlow;
            case G::top:      return palette::strokeTop;
            case G::topSlide: return palette::strokeTop.darker (0.25f);
            case G::string:   return palette::strokeString;
            case G::bass:     return palette::strokeBass;
        }

        return palette::text;
    }

    void drawPlaceholder (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& text)
    {
        g.setColour (palette::textDim);
        g.setFont (juce::FontOptions (13.0f));
        g.drawFittedText (text, area, juce::Justification::centred, 3);
    }

    const juce::File factoryLibraryFolder { "C:\\Program Files (x86)\\MusicLab\\RealGuitar 6\\Loops\\Pattern Library" };

    juce::String barText (int bars)
    {
        return juce::String (bars) + (bars == 1 ? " bar" : " bars");
    }

    // The stroke shown in a grid row
    const rgpe::StrokeInfo* strokeForRow (int row, bool showRare)
    {
        int r = 0;
        for (const auto& s : rgpe::strokesInRowOrder())
        {
            if (s.rareRow && ! showRare)
                continue;
            if (r++ == row)
                return &s;
        }
        return nullptr;
    }
}

MyPatEdAudioProcessorEditor::MyPatEdAudioProcessorEditor (MyPatEdAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    setLookAndFeel (&lookAndFeel);
    namespace ids = rgpe::params;

    loadButton.setTooltip ("Load a pattern (.mid) - RealGuitar's factory library or your own");
    loadButton.onClick = [this] { chooseAndLoadPattern(); };
    addAndMakeVisible (loadButton);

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

    moreRowsButton.setClickingTogglesState (true);
    moreRowsButton.setTooltip ("Show the rarely used strokes: muted top strums and the 'semitones lower' slide strums");
    moreRowsButton.onClick = [this] { resized(); repaint (patternArea); };
    addAndMakeVisible (moreRowsButton);

    setResizable (true, true);
    setResizeLimits (minWidth, minHeight, 2400, 1600);

    const auto saved = processor.getEditorSize();
    setSize (saved.x >= minWidth ? saved.x : defaultWidth, saved.y >= minHeight ? saved.y : defaultHeight);

    startTimerHz (30);
}

MyPatEdAudioProcessorEditor::~MyPatEdAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

//==============================================================================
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
            const auto& r = processor.getRiff();
            message = "Loaded " + r.name + ":  " + juce::String (r.timeSigNumerator) + "/" + juce::String (r.timeSigDenominator)
                    + ",  " + barText (r.numBars()) + ",  " + juce::String ((int) r.strokes.size()) + " strokes";
            if (! result.warnings.isEmpty())
                message << ".  " << result.warnings.joinIntoString ("  ");
            messageIsError = false;
        }
        else
        {
            message = file.getFileName() + ": " + result.error;
            messageIsError = true;
        }

        repaint();
    });
}

void MyPatEdAudioProcessorEditor::updateMoreRowsButton()
{
    int hidden = 0;
    for (const auto& s : processor.getRiff().strokes)
        if (const auto* info = rgpe::findStroke (s.note); info != nullptr && info->rareRow)
            ++hidden;

    moreRowsButton.setButtonText (hidden > 0 ? "More rows (" + juce::String (hidden) + ")" : juce::String ("More rows"));
}

void MyPatEdAudioProcessorEditor::timerCallback()
{
    if (processor.getRiffVersion() != lastRiffVersion)
    {
        lastRiffVersion = processor.getRiffVersion();
        updateMoreRowsButton();
        repaint();
    }

    if (playButton.getToggleState() != processor.isOwnPlayOn())
        playButton.setToggleState (processor.isOwnPlayOn(), juce::dontSendNotification);

    const auto& player = processor.getPlayer();
    const auto& d = processor.getDisplayState();
    const bool running = player.isRunning();
    const double tick = player.getPatternTick();
    const int out = d.notesOut.load(), in = d.notesIn.load();
    const auto held = player.getHeldChord();

    if (running != lastRunning || out != lastNotesOut || in != lastNotesIn || held != lastHeld
        || (running && std::abs (tick - lastTick) > rgpe::ticksPerQuarter / 8))
        repaint (statusArea);

    if (running != lastRunning || (running && tick != lastTick))
        repaint (gridArea.expanded (2));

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
    const auto& riff = processor.getRiff();
    g.setColour (riff.strokes.empty() ? palette::textDim : palette::text);
    g.drawText (riff.name.isNotEmpty() ? riff.name : (riff.strokes.empty() ? juce::String ("No pattern loaded") : juce::String ("Untitled")),
                presetBox.reduced (10, 0), juce::Justification::centred, true);

    drawPanel (g, toolbarArea.toFloat());
    paintStatus (g, statusArea);

    drawPanel (g, libraryArea.toFloat());
    drawPanelTitle (g, libraryArea.toFloat(), "LIBRARY");
    drawPlaceholder (g, libraryArea.reduced (12, 30), juce::String::fromUTF8 ("Factory and user patterns\n(phase 4)\n\nUse Load\xe2\x80\xa6 for now"));

    drawPanel (g, patternArea.toFloat());
    drawPanelTitle (g, patternArea.toFloat(), "PATTERN");

    if (message.isNotEmpty())
    {
        g.setFont (juce::FontOptions (12.0f));
        g.setColour (messageIsError ? palette::strokeMuted : palette::textDim);
        g.drawText (message, patternArea.reduced (14, 0).withTop (patternArea.getY() + 6).withHeight (16).withTrimmedLeft (80)
                                 .withTrimmedRight (moreRowsButton.getWidth() + 12),
                    juce::Justification::centredLeft, true);
    }

    paintPattern (g, gridArea);
}

void MyPatEdAudioProcessorEditor::paintStatus (juce::Graphics& g, juce::Rectangle<int> area)
{
    const auto& d = processor.getDisplayState();
    const auto& player = processor.getPlayer();
    const auto& riff = processor.getRiff();
    const bool running = player.isRunning();
    const bool own = running && ! (d.hostPlaying.load() && processor.getState().getRawParameterValue (rgpe::params::sync)->load() > 0.5f);

    auto r = area;
    g.setFont (juce::FontOptions (13.0f));
    g.setColour (running ? palette::accent : palette::textDim);
    g.drawText (running ? juce::String::fromUTF8 (own ? "\xe2\x96\xb6 Own" : "\xe2\x96\xb6 Host") : juce::String ("Stopped"),
                r.removeFromLeft (64), juce::Justification::centredLeft, false);

    // Position in the pattern: bar.beat of the pattern's own time signature
    const double tick = player.getPatternTick();
    const int beatTicks = rgpe::ticksPerQuarter * 4 / juce::jmax (1, riff.timeSigDenominator);
    const int bar = (int) (tick / riff.barLengthTicks()) + 1;
    const int beat = (int) (std::fmod (tick, (double) riff.barLengthTicks()) / beatTicks) + 1;
    const double bpm = d.bpm.load();

    g.setColour (palette::text);
    juce::String pos = (bpm > 0.0 ? juce::String (bpm, 1) + " BPM" : juce::String ("-- BPM"))
                     + "    Bar " + juce::String (bar) + "." + juce::String (beat) + " / " + juce::String (riff.numBars());
    g.drawText (pos, r.removeFromLeft (190), juce::Justification::centredLeft, false);

    // The chord RealGuitar is holding (incoming, plus latched)
    const auto held = player.getHeldChord();
    juce::StringArray names;
    for (int n = 0; n < 128; ++n)
        if ((held[(size_t) (n / 64)] >> (n % 64)) & 1u)
            names.add (rgpe::noteName (n));

    g.setColour (names.isEmpty() ? palette::textDim : palette::strokeBass);
    g.drawText ("Chord: " + (names.isEmpty() ? juce::String ("none") : names.joinIntoString (" ")),
                r.removeFromLeft (juce::jmax (140, r.getWidth() - 150)), juce::Justification::centredLeft, true);

    g.setColour (palette::textDim);
    g.drawText ("In " + juce::String (d.notesIn.load()) + "  Out " + juce::String (d.notesOut.load()),
                r, juce::Justification::centredRight, false);
}

void MyPatEdAudioProcessorEditor::paintPattern (juce::Graphics& g, juce::Rectangle<int> area)
{
    if (area.isEmpty())
        return;

    const auto& riff = processor.getRiff();
    const bool showRare = moreRowsButton.getToggleState();
    const int rows = rgpe::numRows (showRare);
    const auto grid = area.toFloat();
    const double L = juce::jmax (1, riff.lengthTicks);
    auto xFor = [&] (double tick) { return grid.getX() + (float) (tick / L) * grid.getWidth(); };

    g.setColour (palette::well);
    g.fillRoundedRectangle (grid, 4.0f);

    for (int row = 1; row < rows; row += 2)
    {
        g.setColour (juce::Colours::white.withAlpha (0.025f));
        g.fillRect (grid.getX(), grid.getY() + rowHeight * (float) row, grid.getWidth(), rowHeight);
    }

    // Grid lines: 16ths (when there's room), beats, bars with numbers
    const int sixteenth = rgpe::ticksPerQuarter / 4;
    const int beatTicks = rgpe::ticksPerQuarter * 4 / juce::jmax (1, riff.timeSigDenominator);
    const int barTicks = riff.barLengthTicks();
    const bool show16 = grid.getWidth() * (float) sixteenth / (float) L > 6.0f;

    for (int t = sixteenth; t < riff.lengthTicks; t += sixteenth)
    {
        const bool isBar = t % barTicks == 0, isBeat = t % beatTicks == 0;
        if (! isBar && ! isBeat && ! show16)
            continue;

        g.setColour (isBar ? palette::textDim.withAlpha (0.7f)
                           : (isBeat ? palette::outline.brighter (0.25f) : palette::outline.withAlpha (0.5f)));
        g.drawVerticalLine ((int) xFor (t), grid.getY(), grid.getBottom());
    }

    g.setFont (juce::FontOptions (11.0f));
    for (int bar = 0; bar < riff.numBars(); ++bar)
    {
        g.setColour (palette::textDim);
        g.drawText (juce::String (bar + 1), juce::Rectangle<float> (xFor (bar * barTicks) + 3.0f, grid.getY() - 15.0f, 30.0f, 14.0f),
                    juce::Justification::centredLeft, false);
    }

    // Line between the strum rows and the string/bass rows
    g.setColour (palette::textDim.withAlpha (0.5f));
    g.drawHorizontalLine ((int) (grid.getY() + rowHeight * (float) rgpe::rowForNote (13, showRare)), grid.getX(), grid.getRight());

    // Row labels
    for (int row = 0; row < rows; ++row)
    {
        const auto* stroke = strokeForRow (row, showRare);
        const float y = (float) gridLabels.getY() + rowHeight * (float) row;
        const auto labelArea = juce::Rectangle<float> ((float) gridLabels.getX(), y, (float) gridLabels.getWidth() - 6.0f, rowHeight);

        g.setColour (colourFor (stroke->group));
        g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ labelArea.getX() + 5.0f, labelArea.getCentreY() }));
        g.setFont (juce::FontOptions (juce::jmin (13.0f, rowHeight - 3.0f)));
        g.drawText (juce::String::fromUTF8 (stroke->rowLabel), labelArea.withTrimmedLeft (14.0f), juce::Justification::centredLeft, false);
    }

    // The strokes (brightness follows velocity)
    for (const auto& s : riff.strokes)
    {
        const int row = rgpe::rowForNote (s.note, showRare);
        const auto* info = rgpe::findStroke (s.note);
        if (row < 0 || info == nullptr)
            continue;

        const float x0 = xFor (s.tick);
        const float x1 = xFor (juce::jmin (s.end(), riff.lengthTicks));
        const auto r = juce::Rectangle<float> (x0 + 1.0f, grid.getY() + rowHeight * (float) row + 2.0f,
                                               juce::jmax (3.0f, x1 - x0 - 2.0f), rowHeight - 4.0f);
        const auto c = colourFor (info->group);
        g.setColour (c.withAlpha (0.45f + 0.55f * (float) s.velocity / 127.0f));
        g.fillRoundedRectangle (r, 2.5f);
        g.setColour (c.brighter (0.3f));
        g.drawRoundedRectangle (r, 2.5f, 0.8f);
    }

    if (riff.strokes.empty())
        drawPlaceholder (g, area, juce::String::fromUTF8 ("Load a pattern with Load\xe2\x80\xa6 (top right).\nEditing comes in phase 3."));

    // Playhead
    if (processor.getPlayer().isRunning())
    {
        const float x = xFor (processor.getPlayer().getPatternTick());
        g.setColour (palette::accent);
        g.fillRect (x - 0.75f, grid.getY(), 1.5f, grid.getHeight());
    }
}

//==============================================================================
void MyPatEdAudioProcessorEditor::mouseDown (const juce::MouseEvent& e)
{
    // Click a row label or a row of the grid: play that stroke (RealGuitar needs a chord held)
    const auto pos = e.getPosition();
    if (! gridLabels.contains (pos) && ! gridArea.contains (pos))
        return;

    const int row = (int) ((float) (pos.y - gridArea.getY()) / rowHeight);
    if (const auto* stroke = strokeForRow (row, moreRowsButton.getToggleState()))
        processor.previewStroke (stroke->note);
}

void MyPatEdAudioProcessorEditor::resized()
{
    auto r = getLocalBounds().reduced (8);

    headerArea = r.removeFromTop (40);
    r.removeFromTop (6);
    toolbarArea = r.removeFromTop (40);
    r.removeFromTop (6);
    libraryArea = r.removeFromLeft (juce::jlimit (180, 280, getWidth() / 5));
    r.removeFromLeft (6);
    patternArea = r;

    // Header: pattern name in the middle, Load on the right
    presetBox = juce::Rectangle<int> (juce::jlimit (220, 360, getWidth() / 3), 24).withCentre (headerArea.getCentre());
    loadButton.setBounds (headerArea.reduced (8, 5).removeFromRight (90));

    // Toolbar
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

    // Pattern area: title + message line, then labels and grid
    moreRowsButton.setBounds (patternArea.getRight() - 140, patternArea.getY() + 3, 132, 26);
    auto inner = patternArea.reduced (12, 0).withTrimmedTop (48).withTrimmedBottom (12);
    const int rows = rgpe::numRows (moreRowsButton.getToggleState());
    rowHeight = juce::jlimit (12.0f, 26.0f, (float) inner.getHeight() / (float) rows);
    inner = inner.withHeight ((int) (rowHeight * (float) rows));
    gridLabels = inner.removeFromLeft (100);
    gridArea = inner;

    processor.setEditorSize ({ getWidth(), getHeight() });
}
