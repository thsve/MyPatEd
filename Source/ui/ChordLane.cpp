#include "ui/ChordLane.h"

#include <cmath>

#include "ui/PatLookAndFeel.h"

using namespace rgpe;

namespace
{
    // The chord picker in a call-out: type a symbol, or pick root, type and bass
    class ChordPicker final : public juce::Component
    {
    public:
        ChordPicker (Chord initial, int initialPosition, bool flatNames,
                     std::function<void (const Chord&, int)> changed,
                     std::function<void (const Chord&, int)> play,
                     std::function<void()> remove)
            : chord (initial), position (initialPosition), flats (flatNames),
              onChanged (std::move (changed)), onPlay (std::move (play)), onDelete (std::move (remove))
        {
            for (int p = 0; p <= 4; ++p)
                positionBox.addItem (p == 0 ? juce::String ("Pattern pos.") : "Pos " + chordPositionName (p), p + 1);
            positionBox.setTooltip ("RealGuitar chord position for this chord (sent before it). Pattern pos. = the pattern's");
            positionBox.onChange = [this]
            {
                if (updating)
                    return;
                position = positionBox.getSelectedId() - 1;
                if (onChanged) onChanged (chord, position);
            };
            addAndMakeVisible (positionBox);

            symbol.setTextToShowWhenEmpty ("Type a chord: Am7, D/F#, Bbmaj7", palette::textDim);
            symbol.setTooltip ("Type a chord symbol and press Enter");
            symbol.onReturnKey = [this] { applySymbol(); };
            symbol.onFocusLost = [this] { applySymbol(); };
            addAndMakeVisible (symbol);

            static const char* const roots[] = { "C", "C#/Db", "D", "D#/Eb", "E", "F", "F#/Gb", "G", "G#/Ab", "A", "A#/Bb", "B" };
            for (int i = 0; i < 12; ++i)
            {
                rootBox.addItem (roots[i], i + 1);
                bassBox.addItem ("/" + juce::String (roots[i]), i + 2);
            }
            bassBox.addItem ("No bass", 1);

            const auto& types = chordTypes();
            for (size_t i = 0; i < types.size(); ++i)
                typeBox.addItem (juce::String (types[i].suffix).isEmpty() ? juce::String ("major") : juce::String (types[i].suffix), (int) i + 1);

            rootBox.setTooltip ("Root");
            typeBox.setTooltip ("Chord type (the 30 types RealGuitar detects)");
            bassBox.setTooltip ("Bass note for a slash chord (RealGuitar needs its Chord/Bass option on)");

            for (auto* b : { &rootBox, &typeBox, &bassBox })
            {
                b->onChange = [this] { applyCombos(); };
                addAndMakeVisible (*b);
            }

            playButton.onClick = [this] { if (onPlay) onPlay (chord, position); };
            playButton.setTooltip ("Hear the chord (a full downstrum)");
            deleteButton.onClick = [this]
            {
                if (onDelete) onDelete();
                if (auto* box = findParentComponentOfClass<juce::CallOutBox>())
                    box->dismiss();
            };
            addAndMakeVisible (playButton);
            addAndMakeVisible (deleteButton);

            show();
            setSize (300, 104);
        }

        void resized() override
        {
            auto r = getLocalBounds().reduced (6);
            symbol.setBounds (r.removeFromTop (24));
            r.removeFromTop (6);
            auto row = r.removeFromTop (24);
            rootBox.setBounds (row.removeFromLeft (82));
            row.removeFromLeft (4);
            bassBox.setBounds (row.removeFromRight (82));
            row.removeFromRight (4);
            typeBox.setBounds (row);
            r.removeFromTop (6);
            row = r.removeFromTop (26);
            deleteButton.setBounds (row.removeFromRight (70));
            playButton.setBounds (row.removeFromLeft (60));
            positionBox.setBounds (row.reduced (6, 1));
        }

    private:
        void show()
        {
            const juce::ScopedValueSetter<bool> guard (updating, true);
            rootBox.setSelectedId (chord.root + 1, juce::dontSendNotification);
            typeBox.setSelectedId (chord.type + 1, juce::dontSendNotification);
            bassBox.setSelectedId (chord.bass >= 0 ? chord.bass + 2 : 1, juce::dontSendNotification);
            symbol.setText (chordName (chord, flats), false);
            symbol.setColour (juce::TextEditor::textColourId, palette::text);
            positionBox.setSelectedId (position + 1, juce::dontSendNotification);
        }

        void applyCombos()
        {
            if (updating)
                return;

            chord.root = rootBox.getSelectedId() - 1;
            chord.type = typeBox.getSelectedId() - 1;
            chord.bass = bassBox.getSelectedId() >= 2 ? bassBox.getSelectedId() - 2 : -1;
            if (chord.bass == chord.root)
                chord.bass = -1;
            show();
            if (onChanged) onChanged (chord, position);
        }

        void applySymbol()
        {
            if (updating)
                return;

            if (const auto c = parseChord (symbol.getText()))
            {
                chord = *c;
                show();
                if (onChanged) onChanged (chord, position);
            }
            else
            {
                symbol.setColour (juce::TextEditor::textColourId, palette::strokeMuted);   // can't read it
                symbol.repaint();
            }
        }

        Chord chord;
        int position = 0;
        bool flats;
        bool updating = false;
        std::function<void (const Chord&, int)> onChanged, onPlay;
        std::function<void()> onDelete;

        juce::TextEditor symbol;
        juce::ComboBox rootBox, typeBox, bassBox, positionBox;
        juce::TextButton playButton { "Play" }, deleteButton { "Delete" };
    };
}

//==============================================================================
ChordLane::ChordLane (EditContext& c, StrokeGrid& g) : ctx (c), grid (g)
{
    setWantsKeyboardFocus (true);
    setTooltip ("Chords sent to RealGuitar while the pattern plays. Double-click to add, double-click a chord to edit. "
                "RealGuitar Steel String in Multi mode: set Layout > Strum to Silent, so the chord keys don't sound themselves");

    keyBox.addItem ("Key", 1);   // no key yet
    for (int k = 0; k < 24; ++k)
        keyBox.addItem (keyName (k), k + 2);
    keyBox.setTooltip ("Key of the pattern. Changing it transposes the chords (patterns themselves are chord-free)");
    keyBox.onChange = [this]
    {
        if (updating || keyBox.getSelectedId() < 2)
            return;
        const int k = keyBox.getSelectedId() - 2;
        ctx.apply ("Key", [k] (EditableRiff& e) { edit::setKey (e, k); });
    };
    addAndMakeVisible (keyBox);

    downButton.setTooltip ("Transpose all chords down a semitone");
    upButton.setTooltip ("Transpose all chords up a semitone");
    downButton.onClick = [this] { ctx.apply ("Transpose", [] (EditableRiff& e) { edit::transposeChords (e, -1); }); };
    upButton.onClick   = [this] { ctx.apply ("Transpose", [] (EditableRiff& e) { edit::transposeChords (e, 1); }); };
    addAndMakeVisible (downButton);
    addAndMakeVisible (upButton);

    update();
}

bool ChordLane::flats() const
{
    const auto& r = ctx.working.riff;
    return r.hasKey && keyUsesFlats (r.keySharpsOrFlats);
}

void ChordLane::update()
{
    const juce::ScopedValueSetter<bool> guard (updating, true);
    const auto& r = ctx.working.riff;
    keyBox.setSelectedId (r.hasKey ? keyIndexFromSignature (r.keySharpsOrFlats, r.keyIsMinor) + 2 : 1, juce::dontSendNotification);

    if (selected >= (int) r.chords.size())
        selected = -1;

    repaint();
}

juce::Rectangle<float> ChordLane::laneArea() const
{
    return getLocalBounds().toFloat().withTrimmedLeft ((float) StrokeGrid::labelWidth);
}

float ChordLane::xFor (double tick) const
{
    return grid.xForTick (tick) + (float) (grid.getX() - getX());
}

double ChordLane::tickFor (float x) const
{
    return grid.tickForX (x - (float) (grid.getX() - getX()));
}

juce::Rectangle<float> ChordLane::chordRect (const ChordEvent& c) const
{
    const auto a = laneArea();
    const float x0 = xFor (c.tick), x1 = xFor (c.end());
    return { x0 + 1.0f, a.getY() + 1.0f, juce::jmax (6.0f, x1 - x0 - 2.0f), a.getHeight() - 2.0f };
}

int ChordLane::chordAt (juce::Point<float> p) const
{
    const auto& chords = ctx.working.riff.chords;
    for (int i = (int) chords.size(); --i >= 0;)
        if (chordRect (chords[(size_t) i]).contains (p))
            return i;
    return -1;
}

void ChordLane::paint (juce::Graphics& g)
{
    const auto a = laneArea();
    g.setColour (palette::well.brighter (0.03f));
    g.fillRoundedRectangle (a, 4.0f);

    juce::Graphics::ScopedSaveState save (g);
    g.reduceClipRegion (a.toNearestInt());

    const auto& riff = ctx.working.riff;
    const bool fl = flats();

    for (size_t i = 0; i < riff.chords.size(); ++i)
    {
        const auto r = chordRect (riff.chords[i]);
        const bool sel = (int) i == selected;
        g.setColour (sel ? palette::accent.withAlpha (0.35f) : palette::panelLight);
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (sel ? palette::accent : palette::outline.brighter (0.3f));
        g.drawRoundedRectangle (r, 3.0f, sel ? 1.5f : 1.0f);
        g.setColour (palette::text);
        g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
        auto name = chordName (riff.chords[i].chord, fl);
        if (riff.chords[i].position > 0)
            name << "  (" << chordPositionName (riff.chords[i].position) << ")";   // its own position
        g.drawText (name, r.reduced (6.0f, 0.0f), juce::Justification::centredLeft, true);
    }

    if (riff.chords.empty())
    {
        g.setColour (palette::textDim);
        g.setFont (juce::FontOptions (12.0f));
        g.drawText ("Double-click to add a chord (sent to RealGuitar while the pattern plays)", a.reduced (8.0f, 0.0f),
                    juce::Justification::centredLeft, true);
    }
}

void ChordLane::resized()
{
    auto r = getLocalBounds().withWidth (StrokeGrid::labelWidth - 4).reduced (0, 1);
    upButton.setBounds (r.removeFromRight (20));
    downButton.setBounds (r.removeFromRight (20));
    keyBox.setBounds (r.withTrimmedRight (2));
}

//==============================================================================
void ChordLane::addChordAt (float x)
{
    const auto& riff = ctx.working.riff;
    const int L = riff.lengthTicks;
    const int beat = ticksPerQuarter * 4 / juce::jmax (1, riff.timeSigDenominator);
    const int bar = riff.barLengthTicks();
    const int t = juce::jlimit (0, juce::jmax (0, L - 1), (int) std::floor (tickFor (x) / beat) * beat);

    // Until the next chord or the end of the bar
    int end = juce::jmin (L, (t / bar + 1) * bar);
    Chord chord;
    for (const auto& c : riff.chords)
    {
        if (c.tick > t)
        {
            end = juce::jmin (end, c.tick);
            break;
        }
        chord = c.chord;   // start from the chord before it
    }

    if (riff.chords.empty() && riff.hasKey)   // or the key's tonic
    {
        const int k = keyIndexFromSignature (riff.keySharpsOrFlats, riff.keyIsMinor);
        chord = { k % 12, k >= 12 ? findChordType ("m") : 0, -1 };
    }

    int index = -1;
    ctx.apply ("Add chord", [&] (EditableRiff& e) { index = edit::setChord (e, t, juce::jmax (beat, end - t), chord); });
    selected = index;
    openPicker (index);
}

void ChordLane::openPicker (int index)
{
    if (index < 0 || index >= (int) ctx.working.riff.chords.size())
        return;

    const auto event = ctx.working.riff.chords[(size_t) index];
    const int tick = event.tick;

    auto picker = std::make_unique<ChordPicker> (
        event.chord, event.position, flats(),
        [this, tick] (const Chord& c, int position)
        {
            for (size_t i = 0; i < ctx.working.riff.chords.size(); ++i)
                if (ctx.working.riff.chords[i].tick == tick)
                {
                    const int len = ctx.working.riff.chords[i].length;
                    ctx.apply ("Chord", [tick, len, c, position] (EditableRiff& e)
                    {
                        const int idx = edit::setChord (e, tick, len, c);
                        if (idx >= 0)
                            e.riff.chords[(size_t) idx].position = position;
                    });
                    break;
                }
        },
        [this] (const Chord& c, int position)
        {
            ctx.processor.previewStroke (17, keyboardNotes (c), position > 0 ? position : ctx.working.riff.chordPosition);
        },
        [this, tick]
        {
            for (size_t i = 0; i < ctx.working.riff.chords.size(); ++i)
                if (ctx.working.riff.chords[i].tick == tick)
                {
                    const int idx = (int) i;
                    ctx.apply ("Delete chord", [idx] (EditableRiff& e) { edit::deleteChord (e, idx); });
                    selected = -1;
                    break;
                }
        });

    auto* top = getTopLevelComponent();
    const auto area = top->getLocalArea (this, chordRect (event).toNearestInt());
    juce::CallOutBox::launchAsynchronously (std::move (picker), area, top);
}

void ChordLane::showMenu (int index, float x)
{
    juce::PopupMenu m;

    if (index >= 0)
    {
        m.addItem (1, juce::String::fromUTF8 ("Edit chord\xe2\x80\xa6"));
        m.addItem (2, "Delete");
        m.addItem (3, "Copy to the next bar");
        m.addSeparator();
        m.addItem (4, "Transpose this chord up");
        m.addItem (5, "Transpose this chord down");
    }
    else
    {
        m.addItem (6, "Add a chord here");
    }

    m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [this, index, x, safe = juce::Component::SafePointer (this)] (int id)
    {
        if (safe == nullptr || id == 0)
            return;

        const auto& chords = ctx.working.riff.chords;
        if (id == 6)
        {
            addChordAt (x);
            return;
        }

        if (index < 0 || index >= (int) chords.size())
            return;

        const auto event = chords[(size_t) index];

        switch (id)
        {
            case 1: openPicker (index); break;
            case 2:
                ctx.apply ("Delete chord", [index] (EditableRiff& e) { edit::deleteChord (e, index); });
                selected = -1;
                break;
            case 3:
            {
                const int bar = ctx.working.riff.barLengthTicks();
                const int t = (event.tick / bar + 1) * bar + event.tick % bar;
                ctx.apply ("Copy chord", [t, event] (EditableRiff& e) { edit::setChord (e, t, event.length, event.chord); });
                break;
            }
            case 4:
            case 5:
            {
                auto c = event.chord;
                const int d = id == 4 ? 1 : 11;
                c.root = (c.root + d) % 12;
                if (c.bass >= 0)
                    c.bass = (c.bass + d) % 12;
                ctx.apply ("Transpose chord", [event, c] (EditableRiff& e) { edit::setChord (e, event.tick, event.length, c); });
                break;
            }
            default: break;
        }
    });
}

//==============================================================================
void ChordLane::mouseMove (const juce::MouseEvent& e)
{
    const int i = chordAt (e.position);
    const bool edge = i >= 0 && e.position.x >= chordRect (ctx.working.riff.chords[(size_t) i]).getRight() - 6.0f;
    setMouseCursor (edge ? juce::MouseCursor::LeftRightResizeCursor
                         : (i >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor));
}

void ChordLane::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();
    drag = Drag::none;
    moved = false;

    if (! laneArea().contains (e.position))
        return;

    const int i = chordAt (e.position);

    if (e.mods.isPopupMenu())
    {
        selected = i;
        repaint();
        showMenu (i, e.position.x);
        return;
    }

    selected = i;
    repaint();

    if (i >= 0)
    {
        dragStart = ctx.working;
        downX = e.position.x;
        drag = e.position.x >= chordRect (ctx.working.riff.chords[(size_t) i]).getRight() - 6.0f ? Drag::resize : Drag::move;
    }
}

void ChordLane::mouseDrag (const juce::MouseEvent& e)
{
    if (drag == Drag::none || selected < 0 || selected >= (int) dragStart.riff.chords.size())
        return;

    if (! moved && std::abs (e.position.x - downX) < 3.0f)
        return;

    moved = true;
    const int snap = ctx.settings.grid();
    const int dt = edit::snapTick ((int) std::llround (tickFor (e.position.x) - tickFor (downX)), snap);
    const auto start = dragStart.riff.chords[(size_t) selected];

    auto next = dragStart;
    if (drag == Drag::move)
        edit::moveChord (next, selected, start.tick + dt);
    else
        edit::resizeChord (next, selected, juce::jmax (juce::jmax (1, snap), start.length + dt));

    if (! (next.riff == ctx.working.riff))
    {
        ctx.working = next;
        ctx.live();

        // Keep the dragged chord selected (its index can change)
        const int newTick = drag == Drag::move ? juce::jlimit (0, ctx.working.riff.lengthTicks - 1, start.tick + dt) : start.tick;
        for (size_t k = 0; k < ctx.working.riff.chords.size(); ++k)
            if (ctx.working.riff.chords[k].tick == newTick)
                selected = (int) k;
    }
}

void ChordLane::mouseUp (const juce::MouseEvent&)
{
    if (drag != Drag::none && moved && ! (ctx.working.riff == dragStart.riff))
        ctx.commit (drag == Drag::move ? "Move chord" : "Resize chord", dragStart.riff);

    drag = Drag::none;
}

void ChordLane::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (! laneArea().contains (e.position))
        return;

    const int i = chordAt (e.position);
    if (i >= 0)
        openPicker (i);
    else
        addChordAt (e.position.x);
}

bool ChordLane::keyPressed (const juce::KeyPress& key)
{
    if ((key.getKeyCode() == juce::KeyPress::deleteKey || key.getKeyCode() == juce::KeyPress::backspaceKey) && selected >= 0)
    {
        const int index = selected;
        ctx.apply ("Delete chord", [index] (EditableRiff& e) { edit::deleteChord (e, index); });
        selected = -1;
        return true;
    }

    if (key.getKeyCode() == juce::KeyPress::escapeKey && selected >= 0)
    {
        selected = -1;
        repaint();
        return true;
    }

    return false;   // everything else goes to the editor
}
