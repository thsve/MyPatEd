#include "PluginEditor.h"

#include <cmath>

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
}

MyPatEdAudioProcessorEditor::MyPatEdAudioProcessorEditor (MyPatEdAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    setLookAndFeel (&lookAndFeel);

    testStrumButton.setClickingTogglesState (true);
    testStrumButton.setToggleState (processor.isTestStrumOn(), juce::dontSendNotification);
    testStrumButton.setTooltip ("While the host plays: holds a C chord and strums down/up on every 8th note, "
                                "so you can check the MIDI routing to RealGuitar");
    testStrumButton.onClick = [this] { processor.setTestStrumOn (testStrumButton.getToggleState()); };
    addAndMakeVisible (testStrumButton);

    moreRowsButton.setClickingTogglesState (true);
    moreRowsButton.setTooltip ("Show the rarely used strokes: muted top strums and the 'semitones lower' slide strums");
    moreRowsButton.onClick = [this] { repaint (patternArea); };
    addAndMakeVisible (moreRowsButton);

    setResizable (true, true);
    setResizeLimits (minWidth, minHeight, 2400, 1600);

    const auto saved = processor.getEditorSize();
    setSize (saved.x >= minWidth ? saved.x : defaultWidth, saved.y >= minHeight ? saved.y : defaultHeight);

    startTimerHz (15);
}

MyPatEdAudioProcessorEditor::~MyPatEdAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void MyPatEdAudioProcessorEditor::timerCallback()
{
    const auto& d = processor.getDisplayState();
    const bool playing = d.playing.load();
    const int out = d.notesOut.load(), in = d.notesIn.load();
    const double ppq = d.ppq.load();

    if (playing != lastPlaying || out != lastNotesOut || in != lastNotesIn || (playing && std::abs (ppq - lastPpq) > 0.05))
    {
        lastPlaying = playing;
        lastNotesOut = out;
        lastNotesIn = in;
        lastPpq = ppq;
        repaint (toolbarArea);
    }
}

void MyPatEdAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (palette::background);

    // Header: product name, preset placeholder
    drawPanel (g, headerArea.toFloat());
    g.setColour (palette::text);
    g.setFont (juce::FontOptions (15.0f, juce::Font::bold).withKerningFactor (0.12f));
    g.drawText ("MY RG PATTERN EDITOR", headerArea.reduced (14, 0), juce::Justification::centredLeft, false);

    auto presetBox = juce::Rectangle<int> (240, 22).withCentre (headerArea.getCentre());
    g.setColour (palette::well);
    g.fillRoundedRectangle (presetBox.toFloat(), 5.0f);
    g.setColour (palette::outline);
    g.drawRoundedRectangle (presetBox.toFloat().reduced (0.5f), 5.0f, 1.0f);
    g.setFont (juce::FontOptions (13.0f));
    g.setColour (palette::accent);
    g.drawText ("<", presetBox.reduced (8, 0), juce::Justification::centredLeft, false);
    g.drawText (">", presetBox.reduced (8, 0), juce::Justification::centredRight, false);
    g.setColour (palette::text);
    g.drawText ("Init", presetBox, juce::Justification::centred, false);

    drawPanel (g, toolbarArea.toFloat());
    paintStatus (g, toolbarArea);

    drawPanel (g, libraryArea.toFloat());
    drawPanelTitle (g, libraryArea.toFloat(), "LIBRARY");
    drawPlaceholder (g, libraryArea.reduced (12, 30), "Factory and user patterns\n(phase 4)");

    drawPanel (g, patternArea.toFloat());
    drawPanelTitle (g, patternArea.toFloat(), "PATTERN");
    paintStrokeRows (g, patternArea.reduced (12, 0).withTrimmedTop (28).withTrimmedBottom (12));
}

void MyPatEdAudioProcessorEditor::paintStatus (juce::Graphics& g, juce::Rectangle<int> area)
{
    const auto& d = processor.getDisplayState();
    const bool playing = d.playing.load();
    const double ppq = d.ppq.load();
    const int num = juce::jmax (1, d.timeSigNumerator.load());
    const int den = juce::jmax (1, d.timeSigDenominator.load());

    // Bar.beat from the ppq position (a beat follows the time signature's denominator)
    const double beatLength = 4.0 / den;
    const double beats = juce::jmax (0.0, ppq) / beatLength;
    const int bar = (int) (beats / num) + 1;
    const int beat = (int) std::fmod (beats, (double) num) + 1;

    auto r = area.reduced (14, 0);
    r.removeFromLeft (testStrumButton.getRight() - area.getX());

    g.setFont (juce::FontOptions (13.0f));
    g.setColour (playing ? palette::accent : palette::textDim);
    g.drawText (playing ? juce::String::fromUTF8 ("\xe2\x96\xb6 Playing") : juce::String ("Stopped"),
                r.removeFromLeft (100), juce::Justification::centredLeft, false);

    g.setColour (palette::text);
    const auto status = juce::String (d.bpm.load(), 1) + " BPM    " + juce::String (num) + "/" + juce::String (den)
                      + "    Bar " + juce::String (bar) + "." + juce::String (beat);
    g.drawText (status, r.removeFromLeft (260), juce::Justification::centredLeft, false);

    g.setColour (palette::textDim);
    g.drawText ("MIDI in " + juce::String (d.notesIn.load()) + "   out " + juce::String (d.notesOut.load())
                    + "   (channel " + juce::String (MyPatEdAudioProcessor::outputChannel) + ")",
                r, juce::Justification::centredRight, false);
}

void MyPatEdAudioProcessorEditor::paintStrokeRows (juce::Graphics& g, juce::Rectangle<int> area)
{
    const bool showRare = moreRowsButton.getToggleState();
    const int rows = rgpe::numRows (showRare);
    const float rowH = juce::jlimit (12.0f, 24.0f, (float) area.getHeight() / (float) rows);
    const int labelW = 96;

    auto grid = area.withTrimmedLeft (labelW).toFloat().withHeight (rowH * (float) rows);
    g.setColour (palette::well);
    g.fillRoundedRectangle (grid, 4.0f);

    // Two bars of 16ths as a preview of the grid
    const int steps = 32;
    const float stepW = grid.getWidth() / (float) steps;
    for (int s = 1; s < steps; ++s)
    {
        g.setColour (s % 16 == 0 ? palette::textDim.withAlpha (0.6f)
                                 : (s % 4 == 0 ? palette::outline.brighter (0.15f) : palette::outline.withAlpha (0.45f)));
        const float x = grid.getX() + stepW * (float) s;
        g.drawVerticalLine ((int) x, grid.getY(), grid.getBottom());
    }

    int row = 0;
    for (const auto& stroke : rgpe::strokesInRowOrder())
    {
        if (stroke.rareRow && ! showRare)
            continue;

        const float y = grid.getY() + rowH * (float) row;

        if (row % 2 == 1)
        {
            g.setColour (juce::Colours::white.withAlpha (0.025f));
            g.fillRect (grid.getX(), y, grid.getWidth(), rowH);
        }

        const auto colour = colourFor (stroke.group);
        const auto labelArea = juce::Rectangle<float> ((float) area.getX(), y, (float) labelW - 6.0f, rowH);
        g.setColour (colour);
        g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ labelArea.getX() + 5.0f, labelArea.getCentreY() }));
        g.setFont (juce::FontOptions (juce::jmin (13.0f, rowH - 2.0f)));
        g.drawText (juce::String::fromUTF8 (stroke.rowLabel), labelArea.withTrimmedLeft (14.0f),
                    juce::Justification::centredLeft, false);
        ++row;
    }

    // A line between the strum rows and the string/bass rows
    const int firstStringRow = rgpe::rowForNote (13, showRare);
    g.setColour (palette::textDim.withAlpha (0.5f));
    g.drawHorizontalLine ((int) (grid.getY() + rowH * (float) firstStringRow), grid.getX(), grid.getRight());

    const auto below = area.withTop ((int) grid.getBottom() + 4).withTrimmedLeft (labelW);
    if (below.getHeight() >= 18)
        drawPlaceholder (g, below.withHeight (24), "Stroke grid editing comes in phase 3");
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

    testStrumButton.setBounds (toolbarArea.reduced (8, 5).removeFromLeft (130));
    moreRowsButton.setBounds (patternArea.getRight() - 128, patternArea.getY() + 4, 120, 26);

    processor.setEditorSize ({ getWidth(), getHeight() });
}
