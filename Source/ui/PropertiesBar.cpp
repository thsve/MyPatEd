#include "ui/PropertiesBar.h"

#include "model/StrokeMap.h"
#include "model/TimeFormat.h"
#include "ui/PatLookAndFeel.h"

using namespace rgpe;

namespace
{
    // "Start 1.2.1" -> "1.2.1": the caption is part of the text, so it's dropped when parsing
    juce::String withoutCaption (const juce::String& text)
    {
        return text.trim().trimCharactersAtStart ("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz :");
    }
}

PropertiesBar::PropertiesBar (EditContext& c) : ctx (c)
{
    for (const auto& s : strokesInRowOrder())
        strokeBox.addItem (juce::String (s.name) + "  (" + juce::String (s.note) + ")", s.note);

    strokeBox.setTooltip ("Stroke type of the selected strokes (RealGuitar Stroke Map note in brackets)");
    strokeBox.onChange = [this]
    {
        if (updating)
            return;

        const int note = strokeBox.getSelectedId();
        if (note > 0)
            ctx.apply ("Change stroke", [note] (EditableRiff& e) { edit::setNote (e, note); });
    };
    addAndMakeVisible (strokeBox);

    setupNumberBox (startBox, "Start (bar.beat.16th). Type a value, or drag up/down. Moves all selected strokes");
    startBox.textFromValueFunction = [this] (double v) { return "Start " + timefmt::position ((int) v, ctx.working.riff); };
    startBox.valueFromTextFunction = [this] (const juce::String& t)
    {
        const auto v = timefmt::parsePosition (withoutCaption (t), ctx.working.riff);
        return v ? (double) *v : startBox.getValue();
    };
    startBox.onDragEnd = [this] { dragEnded ("Move"); };

    setupNumberBox (lengthBox, "Length: 1/8, 1/8. (dotted), 1/8T (triplet), 3/16, or ticks (1920 per quarter)");
    lengthBox.textFromValueFunction = [] (double v) { return "Len " + timefmt::length ((int) v); };
    lengthBox.valueFromTextFunction = [this] (const juce::String& t)
    {
        const auto v = timefmt::parseLength (withoutCaption (t));
        return v ? (double) *v : lengthBox.getValue();
    };
    lengthBox.onDragEnd = [this] { dragEnded ("Resize"); };

    setupNumberBox (velocityBox, "Velocity 1-127. Ctrl+Up/Down: +-1, Ctrl+Shift+Up/Down: +-10");
    velocityBox.setRange (1.0, 127.0, 1.0);
    velocityBox.textFromValueFunction = [] (double v) { return "Vel " + juce::String ((int) v); };
    velocityBox.valueFromTextFunction = [] (const juce::String& t) { return (double) withoutCaption (t).getIntValue(); };
    velocityBox.onDragEnd = [this] { dragEnded ("Velocity"); };

    update();
}

void PropertiesBar::setupNumberBox (juce::Slider& slider, const juce::String& tooltip)
{
    slider.setSliderStyle (juce::Slider::LinearBarVertical);
    slider.setTextBoxStyle (juce::Slider::TextBoxAbove, false, 100, 20);
    slider.setVelocityBasedMode (false);
    slider.setMouseDragSensitivity (400);
    slider.setTooltip (tooltip);
    slider.onDragStart = [this] { dragStarted(); };
    slider.onValueChange = [this, &slider] { valueChanged (slider); };
    addAndMakeVisible (slider);
}

void PropertiesBar::setMessage (const juce::String& text, bool isError)
{
    message = text;
    messageIsError = isError;
    repaint();
}

//==============================================================================
void PropertiesBar::dragStarted()
{
    dragging = true;
    dragStartRiff = ctx.working;
}

void PropertiesBar::dragEnded (const juce::String& actionName)
{
    if (! dragging)
        return;

    dragging = false;
    ctx.commit (actionName, dragStartRiff.riff);
    update();
}

void PropertiesBar::valueChanged (juce::Slider& slider)
{
    if (updating)
        return;

    const auto start = dragging ? dragStartRiff : ctx.working;
    const auto sel = start.selectedIndices();
    if (sel.empty())
        return;

    const auto& s = ctx.settings;
    int v = (int) std::llround (slider.getValue());
    auto next = start;
    juce::String name;

    if (&slider == &velocityBox)
    {
        edit::setVelocity (next, v);
        name = "Velocity";
    }
    else if (&slider == &lengthBox)
    {
        if (dragging)
            v = juce::jmax (s.minLength(), edit::snapTick (v, s.grid()));

        edit::setLength (next, v);
        name = "Resize";
    }
    else if (&slider == &startBox)
    {
        if (dragging)
            v = edit::snapTick (v, s.grid());

        const int first = sel.front();
        next = edit::moved (start, first, v - start.riff.strokes[(size_t) first].tick, 0, 1, s.showRareRows);
        name = "Move";
    }

    ctx.working = next;

    if (dragging)
        ctx.live();
    else
        ctx.commit (name, start.riff);
}

//==============================================================================
void PropertiesBar::update()
{
    if (dragging)
        return;

    const juce::ScopedValueSetter<bool> guard (updating, true);
    const auto sel = ctx.working.selectedIndices();
    const bool has = ! sel.empty();

    for (auto* c : std::initializer_list<juce::Component*> { &strokeBox, &startBox, &lengthBox, &velocityBox })
        c->setVisible (has);

    if (has)
    {
        const auto& riff = ctx.working.riff;
        const auto& first = riff.strokes[(size_t) sel.front()];

        bool sameNote = true;
        for (auto i : sel)
            sameNote = sameNote && riff.strokes[(size_t) i].note == first.note;

        if (sameNote)
            strokeBox.setSelectedId (first.note, juce::dontSendNotification);
        else
            strokeBox.setText ("Mixed strokes", juce::dontSendNotification);

        const int L = juce::jmax (2, riff.lengthTicks);
        startBox.setRange (0.0, (double) (L - 1), 1.0);
        startBox.setValue (first.tick, juce::dontSendNotification);
        lengthBox.setRange (1.0, (double) L, 1.0);
        lengthBox.setValue (first.length, juce::dontSendNotification);
        velocityBox.setValue (first.velocity, juce::dontSendNotification);
    }

    repaint();
}

void PropertiesBar::paint (juce::Graphics& g)
{
    const int n = ctx.working.numSelected();
    auto area = getLocalBounds();

    if (n > 0)
        area.removeFromLeft (velocityBox.getRight() + 10);

    juce::String text;
    if (n == 1)
    {
        // What a String or Bass stroke plays with the chord lane's chord
        const auto& riff = ctx.working.riff;
        const auto& st = riff.strokes[(size_t) ctx.working.selectedIndices().front()];
        if (const auto* chord = riff.chordAt (st.tick))
        {
            const bool flats = riff.hasKey && keyUsesFlats (riff.keySharpsOrFlats);
            if (const auto p = strokePitch (st.note, guitarVoicing (chord->chord, namingPosition (riff.positionOf (*chord)))))
                text = juce::String (noteName (p->pitch, ctx.settings.middleCOctave)) + "  string " + juce::String (p->string)
                     + " fret " + juce::String (p->fret) + "  (" + chordName (chord->chord, flats) + ")";
            else
                text = "With " + chordName (chord->chord, flats);
        }
    }
    else if (n > 1)
        text = juce::String (n) + " strokes selected";
    else if (n == 0)
        text = message.isNotEmpty() ? message
                                    : juce::String ("Click a stroke to see its properties.   Tools: 1 Select, 6 Draw, 5 Erase.   "
                                                    "Ctrl+Z undo.");

    g.setFont (juce::FontOptions (12.0f));
    g.setColour (n == 0 && messageIsError ? palette::strokeMuted : palette::textDim);
    g.drawText (text, area.reduced (4, 0), juce::Justification::centredLeft, true);
}

void PropertiesBar::resized()
{
    auto r = getLocalBounds().reduced (0, 2);
    strokeBox.setBounds (r.removeFromLeft (176));
    r.removeFromLeft (6);
    startBox.setBounds (r.removeFromLeft (112));
    r.removeFromLeft (6);
    lengthBox.setBounds (r.removeFromLeft (88));
    r.removeFromLeft (6);
    velocityBox.setBounds (r.removeFromLeft (74));
}
