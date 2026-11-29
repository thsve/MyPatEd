#include "ui/ToolsPanel.h"

#include "model/PatternFile.h"
#include "ui/PatLookAndFeel.h"

using namespace rgpe;

//==============================================================================
ToolsPanel::ToolsPanel (EditContext& c, std::function<int()> bar, std::function<void (bool)> exporter)
    : ctx (c), currentBar (std::move (bar)), exportMidi (std::move (exporter)),
      random (juce::Time::currentTimeMillis())
{
    auto& s = ctx.settings;

    // ---- Dice
    diceStyle.addItemList (tools::diceStyleNames(), 1);
    diceStyle.setSelectedId ((int) s.dice.style + 1, juce::dontSendNotification);
    diceStyle.setTooltip ("What Dice writes: strums, picking (strings and basses), bass and chord, or funk (16ths, mostly muted)");
    diceStyle.onChange = [this] { ctx.settings.dice.style = (tools::DiceSettings::Style) (diceStyle.getSelectedId() - 1); };
    addAndMakeVisible (diceStyle);

    numberBox (diceDensity, 1, 16, [] (double v) { return "Density " + juce::String ((int) v); },
               [this] (int v) { ctx.settings.dice.density = v; }, s.dice.density)
        .setTooltip ("Strokes per bar (in 4/4; other meters keep the same density per beat)");
    numberBox (diceVelocityRange, 0, 40, [] (double v) { return juce::String::fromUTF8 ("Vel \xc2\xb1") + juce::String ((int) v); },
               [this] (int v) { ctx.settings.dice.velocityRange = v; }, s.dice.velocityRange)
        .setTooltip ("Random velocity range around New vel");

    diceButton.setTooltip ("New strokes for one bar (at the playhead, or where you last clicked). Press again for another idea; Ctrl+Z goes back");
    diceButton.onClick = [this]
    {
        auto d = ctx.settings.dice;
        d.bar = currentBar ? currentBar() : 0;
        d.velocity = ctx.settings.defaultVelocity;
        ctx.apply ("Dice", [this, d] (EditableRiff& e) { tools::dice (e, random, d); });
        diceButton.setButtonText ("Dice bar " + juce::String (d.bar + 1) + " again");
    };
    addAndMakeVisible (diceButton);
    diceButton.setButtonText ("Dice bar " + juce::String ((currentBar ? currentBar() : 0) + 1));

    // ---- Humanize
    numberBox (humanizeTiming, 0, 50, [] (double v) { return "Timing " + juce::String ((int) v) + "%"; },
               [this] (int v) { ctx.settings.humanizeTiming = v; }, s.humanizeTiming)
        .setTooltip ("Random start offset, in % of a 1/16");
    numberBox (humanizeVelocity, 0, 40, [] (double v) { return juce::String::fromUTF8 ("Vel \xc2\xb1") + juce::String ((int) v); },
               [this] (int v) { ctx.settings.humanizeVelocity = v; }, s.humanizeVelocity)
        .setTooltip ("Random velocity change");
    humanizeButton.setTooltip ("Humanize the selected strokes (or all)");
    humanizeButton.onClick = [this]
    {
        const int t = ctx.settings.humanizeTiming * (ticksPerQuarter / 4) / 100;
        const int v = ctx.settings.humanizeVelocity;
        ctx.apply ("Humanize", [this, t, v] (EditableRiff& e) { tools::humanize (e, random, t, v); });
    };
    addAndMakeVisible (humanizeButton);

    // ---- Swing
    numberBox (swingAmount, 0, 100, [] (double v) { return "Swing " + juce::String ((int) v); },
               [this] (int v) { ctx.settings.swingAmount = v; }, s.swingAmount)
        .setTooltip ("0 = straight, 100 = triplet feel");
    swingGrid.addItem ("1/8", 1);
    swingGrid.addItem ("1/16", 2);
    swingGrid.setSelectedId (s.swingGrid == ticksPerQuarter / 4 ? 2 : 1, juce::dontSendNotification);
    swingGrid.onChange = [this] { ctx.settings.swingGrid = swingGrid.getSelectedId() == 2 ? ticksPerQuarter / 4 : ticksPerQuarter / 2; };
    addAndMakeVisible (swingGrid);
    swingButton.setTooltip ("Move the selected strokes (or all) to the nearest swung grid line");
    swingButton.onClick = [this]
    {
        const int g = ctx.settings.swingGrid, a = ctx.settings.swingAmount;
        ctx.apply ("Quantize swing", [g, a] (EditableRiff& e) { tools::quantizeSwing (e, g, a); });
    };
    addAndMakeVisible (swingButton);

    // ---- Time stretch
    stretchDouble.setTooltip ("Twice as long: strokes, chords and the loop area (the bar count doubles)");
    stretchHalf.setTooltip ("Half as long (rounded up to whole bars)");
    stretchDouble.onClick = [this] { ctx.apply ("Time stretch", [] (EditableRiff& e) { tools::timeStretch (e, 2.0); }); };
    stretchHalf.onClick   = [this] { ctx.apply ("Time stretch", [] (EditableRiff& e) { tools::timeStretch (e, 0.5); }); };
    addAndMakeVisible (stretchDouble);
    addAndMakeVisible (stretchHalf);

    // ---- Export
    withChords.setToggleState (s.dragWithChords, juce::dontSendNotification);
    withChords.setTooltip ("Export and Drag MIDI also write the chord lane as notes, so the clip plays RealGuitar on its own "
                           "(put it on a RealGuitar track, not on this plugin's track)");
    withChords.setColour (juce::ToggleButton::textColourId, palette::text);
    withChords.setColour (juce::ToggleButton::tickColourId, palette::accent);
    withChords.onClick = [this] { ctx.settings.dragWithChords = withChords.getToggleState(); };
    addAndMakeVisible (withChords);
    exportButton.setTooltip ("Save a .mid copy anywhere, e.g. for a DAW track (the pattern keeps its name)");
    exportButton.onClick = [this] { if (exportMidi) exportMidi (withChords.getToggleState()); };
    addAndMakeVisible (exportButton);

    setSize (340, 316);
}

juce::Slider& ToolsPanel::numberBox (juce::Slider& slider, double min, double max, std::function<juce::String (double)> text,
                                     std::function<void (int)> changed, int value)
{
    slider.setSliderStyle (juce::Slider::LinearBarVertical);
    slider.setTextBoxStyle (juce::Slider::TextBoxAbove, false, 100, 20);
    slider.setRange (min, max, 1.0);
    slider.setValue (value, juce::dontSendNotification);
    slider.setMouseDragSensitivity (300);
    slider.textFromValueFunction = std::move (text);
    slider.valueFromTextFunction = [] (const juce::String& t) { return (double) t.retainCharacters ("0123456789").getIntValue(); };
    slider.onValueChange = [&slider, changed] { changed ((int) slider.getValue()); };
    slider.updateText();
    addAndMakeVisible (slider);
    return slider;
}

void ToolsPanel::paint (juce::Graphics& g)
{
    static const char* const titles[] = { "DICE", "HUMANIZE", "SWING", "TIME STRETCH", "EXPORT" };

    g.setFont (juce::FontOptions (11.0f, juce::Font::bold).withKerningFactor (0.12f));
    for (size_t i = 0; i < sections.size(); ++i)
    {
        g.setColour (palette::textDim);
        g.drawText (titles[i], sections[i].withHeight (14), juce::Justification::centredLeft, false);
    }
}

void ToolsPanel::resized()
{
    auto r = getLocalBounds().reduced (10, 8);
    auto section = [&r] (int rows)
    {
        auto s = r.removeFromTop (16 + rows * 28);
        r.removeFromTop (6);
        return s;
    };

    auto threeOnRow = [] (juce::Rectangle<int> row, juce::Component& a, juce::Component& b, juce::Component& c)
    {
        const int w = (row.getWidth() - 8) / 3;
        a.setBounds (row.removeFromLeft (w));
        row.removeFromLeft (4);
        b.setBounds (row.removeFromLeft (w));
        row.removeFromLeft (4);
        c.setBounds (row);
    };

    sections[0] = section (2);
    auto s = sections[0].withTrimmedTop (16);
    threeOnRow (s.removeFromTop (26), diceStyle, diceDensity, diceVelocityRange);
    s.removeFromTop (2);
    diceButton.setBounds (s.removeFromTop (26));

    sections[1] = section (1);
    threeOnRow (sections[1].withTrimmedTop (16).withHeight (26), humanizeTiming, humanizeVelocity, humanizeButton);

    sections[2] = section (1);
    threeOnRow (sections[2].withTrimmedTop (16).withHeight (26), swingAmount, swingGrid, swingButton);

    sections[3] = section (1);
    auto row = sections[3].withTrimmedTop (16).withHeight (26);
    stretchDouble.setBounds (row.removeFromLeft (row.getWidth() / 2 - 2));
    stretchHalf.setBounds (row.withTrimmedLeft (4));

    sections[4] = section (2);
    s = sections[4].withTrimmedTop (16);
    withChords.setBounds (s.removeFromTop (24));
    s.removeFromTop (4);
    exportButton.setBounds (s.removeFromTop (26).removeFromLeft (150));
}

//==============================================================================
DragMidiHandle::DragMidiHandle (EditContext& c) : ctx (c)
{
    setTooltip ("Drag the pattern onto a DAW track. With 'Include the chord lane as notes' (Tools) the clip plays RealGuitar on its own");
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}

void DragMidiHandle::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (3.0f);
    g.setColour (isMouseOver() ? palette::accent.darker (0.2f) : palette::accent.darker (0.45f));
    g.fillRoundedRectangle (r, 7.0f);
    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawText (juce::String::fromUTF8 ("\xe2\x87\xb2 Drag MIDI"), r, juce::Justification::centred, false);
}

void DragMidiHandle::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 6)
        return;

    const auto& riff = ctx.working.riff;
    auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("MyPatEd");
    folder.createDirectory();
    const auto name = juce::File::createLegalFileName (riff.name.isNotEmpty() ? riff.name : juce::String ("Pattern"));
    const auto file = folder.getChildFile (name + ".mid");

    if (! writePattern (riff, file, 0, ctx.settings.dragWithChords))
        return;

    dragging = true;
    juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this,
                                                                [safe = juce::Component::SafePointer (this)]
                                                                {
                                                                    if (safe != nullptr)
                                                                        safe->dragging = false;
                                                                });
}

void DragMidiHandle::mouseUp (const juce::MouseEvent&)
{
    dragging = false;
}
