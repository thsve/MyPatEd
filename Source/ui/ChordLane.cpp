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
        ChordPicker (Chord initial, int initialPosition, bool flatNames, int keyIndex,
                     MyPatEdAudioProcessor& proc, int patternPosition, std::function<void()> bankChanged,
                     std::function<void()> editBanks,
                     std::function<void (const Chord&, int)> changed,
                     std::function<void (const Chord&, int)> play,
                     std::function<void()> remove)
            : chord (initial), position (initialPosition), flats (flatNames), key (keyIndex),
              processor (proc), patternPos (patternPosition), onBankChanged (std::move (bankChanged)),
              onEditBanks (std::move (editBanks)),
              onChanged (std::move (changed)), onPlay (std::move (play)), onDelete (std::move (remove))
        {
            // RealGuitar's user chord banks: which one (as selected in RealGuitar), and its chords
            processor.reloadUserChords();   // read fresh, in case chords were edited in RealGuitar
            bankChoice.setTooltip ("The RealGuitar user chord bank selected in RealGuitar (its Chord Editor). "
                                   "Chords in it are played with your fingerings; they are marked * in the chord lane");
            bankChoice.addItem ("No user chord bank", 1);
            for (int edition = 0; edition < 2; ++edition)
            {
                const bool steel = edition == 1;
                const auto& lib = processor.getUserChords (steel);
                if (lib.banks.empty())
                    continue;
                bankChoice.addSectionHeading (steel ? "RealGuitar Steel String" : "RealGuitar Classic");
                for (size_t b = 0; b < lib.banks.size() && b < 99; ++b)
                    bankChoice.addItem (lib.banks[b].name, 100 + edition * 100 + (int) b);
            }
            bankChoice.onChange = [this]
            {
                if (updating)
                    return;
                const int id = bankChoice.getSelectedId();
                juce::String bankId;
                if (id >= 100)
                {
                    const bool steel = id >= 200;
                    const auto& lib = processor.getUserChords (steel);
                    const auto b = (size_t) (id - (steel ? 200 : 100));
                    if (b < lib.banks.size())
                        bankId = juce::String (steel ? "steel:" : "classic:") + lib.banks[b].name;
                }
                processor.setChordBankId (bankId);
                fillBankChords();
                if (onBankChanged) onBankChanged();
            };
            addAndMakeVisible (bankChoice);

            bankBox.setTooltip ("Your RealGuitar user chords in this bank: picks the chord and its position");
            bankBox.onChange = [this]
            {
                const int i = bankBox.getSelectedId() - 1;
                const auto* bank = processor.getChordBank();
                if (updating || i < 0 || bank == nullptr || i >= (int) bank->chords.size())
                    return;
                const auto& u = bank->chords[(size_t) i];
                chord = u.chord;
                position = u.position == patternPos ? 0 : u.position;
                show();
                if (onChanged) onChanged (chord, position);
            };
            addAndMakeVisible (bankBox);
            fillBankChords();

            editBanksButton.setTooltip ("Opens the chord bank editor: edit RealGuitar's user chords on a fretboard, import them from text");
            editBanksButton.onClick = [this]
            {
                if (onEditBanks) onEditBanks();
                if (auto* box = findParentComponentOfClass<juce::CallOutBox>())
                    box->dismiss();
            };
            addAndMakeVisible (editBanksButton);

            // The key's own chords, one click each
            if (key >= 0)
                for (const auto& c : keyChords (key))
                {
                    auto* b = keyButtons.add (std::make_unique<juce::TextButton> (chordName (c, flats).replace ("m7(b5)", "m7b5")));
                    b->setTooltip (chordDegree (c, key) + " in " + keyFullName (key));
                    b->setClickingTogglesState (false);
                    b->onClick = [this, c]
                    {
                        chord = c;
                        show();
                        if (onChanged) onChanged (chord, position);
                    };
                    addAndMakeVisible (b);
                }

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
            setSize (400, 134 + (key >= 0 ? 30 : 0));
        }

        void resized() override
        {
            auto r = getLocalBounds().reduced (6);
            if (! keyButtons.isEmpty())
            {
                auto keyRow = r.removeFromTop (24);
                const int w = keyRow.getWidth() / keyButtons.size();
                for (auto* b : keyButtons)
                    b->setBounds (keyRow.removeFromLeft (w).reduced (1, 0));
                r.removeFromTop (6);
            }
            {
                auto bankRow = r.removeFromTop (24);
                bankChoice.setBounds (bankRow.removeFromLeft (150));
                bankRow.removeFromLeft (4);
                editBanksButton.setBounds (bankRow.removeFromRight (50));
                bankRow.removeFromRight (4);
                bankBox.setBounds (bankRow);
                r.removeFromTop (6);
            }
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

            const auto chords = key >= 0 ? keyChords (key) : std::vector<Chord> {};
            for (int i = 0; i < keyButtons.size(); ++i)
                keyButtons[i]->setToggleState (chords[(size_t) i] == chord, juce::dontSendNotification);
        }

        // The selected bank in the left box, its chords in the right one
        void fillBankChords()
        {
            const juce::ScopedValueSetter<bool> guard (updating, true);
            const auto id = processor.getChordBankId();
            int selectedId = 1;
            for (int edition = 0; edition < 2; ++edition)
            {
                const bool steel = edition == 1;
                const auto& lib = processor.getUserChords (steel);
                for (size_t b = 0; b < lib.banks.size() && b < 99; ++b)
                    if (juce::String (steel ? "steel:" : "classic:") + lib.banks[b].name == id)
                        selectedId = 100 + edition * 100 + (int) b;
            }
            bankChoice.setSelectedId (selectedId, juce::dontSendNotification);

            bankBox.clear (juce::dontSendNotification);
            const auto* bank = processor.getChordBank();
            if (bank == nullptr || bank->chords.empty())
            {
                bankBox.setTextWhenNothingSelected (bank == nullptr ? "(no bank chosen)" : "(this bank is empty)");
                bankBox.setEnabled (false);
                return;
            }

            bankBox.setEnabled (true);
            bankBox.setTextWhenNothingSelected ("Pick one of its " + juce::String ((int) bank->chords.size()) + " chords");
            for (size_t i = 0; i < bank->chords.size(); ++i)
            {
                const auto& u = bank->chords[i];
                const auto text = u.known() ? chordName (u.chord, flats) + "   pos " + chordPositionName (u.position) + "   " + voicingOf (u).shape()
                                            : "RealGuitar type " + juce::String (u.realGuitarType) + " (not known)";
                bankBox.addItem (text, (int) i + 1);
                bankBox.setItemEnabled ((int) i + 1, u.known());
            }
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
        int key = -1;   // -1: no key, no key chords
        MyPatEdAudioProcessor& processor;
        int patternPos = 1;
        std::function<void()> onBankChanged, onEditBanks;
        juce::TextButton editBanksButton { "Edit..." };
        juce::OwnedArray<juce::TextButton> keyButtons;
        bool updating = false;
        std::function<void (const Chord&, int)> onChanged, onPlay;
        std::function<void()> onDelete;

        juce::TextEditor symbol;
        juce::ComboBox rootBox, typeBox, bassBox, positionBox, bankChoice, bankBox;
        juce::TextButton playButton { "Play" }, deleteButton { "Delete" };
    };
}

//==============================================================================
ChordLane::ChordLane (EditContext& c, StrokeGrid& g) : ctx (c), grid (g), selected (c.selectedChord)
{
    setWantsKeyboardFocus (true);
    setTooltip ("Chords sent to RealGuitar while the pattern plays. Double-click to add, double-click a chord to edit. "
                "RealGuitar Steel String in Multi mode: set Layout > Strum to Silent, so the chord keys don't sound themselves");

    keyBox.getMenu = [this] { return keyMenu(); };
    keyBox.onResult = [this] (int id)
    {
        const int k = id - 2;
        if (k >= 0 && k != ctx.working.riff.keyIndex())
            ctx.apply ("Key", [k] (EditableRiff& e) { edit::setKey (e, k); });
    };
    keyBox.setTooltip ("Key and scale of the pattern: pick the tonic, then the scale (major, minor, modes). "
                       "Changing the tonic transposes the chords. The chord picker offers the scale's chords");
    addAndMakeVisible (keyBox);


    update();
}

juce::PopupMenu ChordLane::keyMenu() const
{
    // Tonic first, then the scale. Item ids: keyIndex + 2
    const int current = ctx.working.riff.keyIndex();
    juce::PopupMenu menu;
    static const char* const tonics[] = { "C", "C#/Db", "D", "D#/Eb", "E", "F", "F#/Gb", "G", "G#/Ab", "A", "A#/Bb", "B" };
    for (int t = 0; t < 12; ++t)
    {
        juce::PopupMenu scales;
        for (int s = 0; s < numScales; ++s)
        {
            if (s == 2 || s == 4)
                scales.addSeparator();
            const int k = s * 12 + t;
            scales.addItem (k + 2, keyFullName (k), true, k == current);
        }
        menu.addSubMenu (tonics[t], scales, true, nullptr, current >= 0 && current % 12 == t);
    }
    return menu;
}

int ChordLane::keyIndex() const
{
    return ctx.working.riff.keyIndex();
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
    if (r.hasKey)   // the short name ("Am", "D dor"); the menu holds the full names
    {
        keyBox.setText (keyName (r.keyIndex()), juce::dontSendNotification);
        keyBox.setTooltip (keyFullName (r.keyIndex()) + ". Click to change the tonic or the scale; a new tonic transposes the chords");
    }
    else
        keyBox.setText ("Key", juce::dontSendNotification);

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
    const int key = keyIndex();
    const juce::Colour outOfKey { 0xfff59e0b };   // amber: a chord outside the key
    const auto* bank = ctx.processor.getChordBank();

    for (size_t i = 0; i < riff.chords.size(); ++i)
    {
        const auto& c = riff.chords[i];
        const auto r = chordRect (c);
        const bool sel = (int) i == selected;
        const bool inKey = key < 0 || chordInKey (c.chord, key);

        g.setColour (sel ? palette::accent.withAlpha (0.35f) : palette::panelLight);
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (sel ? palette::accent : inKey ? palette::outline.brighter (0.3f) : outOfKey.withAlpha (0.8f));
        g.drawRoundedRectangle (r, 3.0f, sel || ! inKey ? 1.5f : 1.0f);

        auto text = r.reduced (6.0f, 0.0f);
        const juce::Font nameFont (juce::FontOptions (12.5f, juce::Font::bold));
        // With a key, chromatic chords are spelled from their degree: bVII in C is Bb, not A#
        const auto degree = key >= 0 ? chordDegree (c.chord, key) : juce::String();
        auto name = chordName (c.chord, inKey ? fl : degree.startsWithChar ('b') ? true : degree.startsWithChar ('#') ? false : fl);
        if (bank != nullptr && bank->find (c.chord, namingPosition (riff.positionOf (c))) != nullptr)
            name << "*";   // a RealGuitar user chord, marked as RealGuitar marks it
        if (c.position > 0)
            name << "  (" << chordPositionName (c.position) << ")";   // its own position
        g.setColour (palette::text);
        g.setFont (nameFont);
        g.drawText (name, text, juce::Justification::centredLeft, true);

        if (key >= 0)   // the degree after the name, where it fits
        {
            const float nameWidth = juce::GlyphArrangement::getStringWidth (nameFont, name);
            auto degreeArea = text.withTrimmedLeft (nameWidth + 6.0f);
            if (degreeArea.getWidth() > 14.0f)
            {
                g.setColour (inKey ? palette::textDim : outOfKey);
                g.setFont (juce::FontOptions (11.5f));
                g.drawText (degree, degreeArea, juce::Justification::centredLeft, true);
            }
        }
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

    if (riff.chords.empty() && riff.hasKey)   // or the chord on the key's tonic
        chord = keyChords (riff.keyIndex()).front();

    int index = -1;
    ctx.apply ("Add chord", [&] (EditableRiff& e) { index = edit::setChord (e, t, juce::jmax (beat, end - t), chord); });
    selected = index;
    grid.repaint();
    openPicker (index);
}

void ChordLane::openPicker (int index)
{
    auto picker = makePicker (index);
    if (picker == nullptr)
        return;

    const auto& event = ctx.working.riff.chords[(size_t) index];
    auto* top = getTopLevelComponent();
    const auto area = top->getLocalArea (this, chordRect (event).toNearestInt());
    juce::CallOutBox::launchAsynchronously (std::move (picker), area, top);
}

std::unique_ptr<juce::Component> ChordLane::makePicker (int index)
{
    if (index < 0 || index >= (int) ctx.working.riff.chords.size())
        return {};

    const auto event = ctx.working.riff.chords[(size_t) index];
    const int tick = event.tick;

    auto picker = std::make_unique<ChordPicker> (
        event.chord, event.position, flats(), keyIndex(),
        ctx.processor, ctx.working.riff.chordPosition, [this] { ctx.changed(); },
        [this] { if (onEditBanks) onEditBanks(); },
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
                    grid.repaint();
                    break;
                }
        });

    return picker;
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

    const bool any = ! ctx.working.riff.chords.empty();
    m.addSeparator();
    m.addItem (7, "Transpose all chords up a semitone", any);
    m.addItem (8, "Transpose all chords down a semitone", any);

    // RealGuitar's user chord banks: the one chosen here should be the one selected in RealGuitar
    m.addSeparator();
    juce::PopupMenu banks;
    const auto current = ctx.processor.getChordBankId();
    banks.addItem (100, "None (the plugin's own fingerings)", true, current.isEmpty());
    for (int edition = 0; edition < 2; ++edition)
    {
        const bool steel = edition == 1;
        const auto& lib = ctx.processor.getUserChords (steel);
        banks.addSectionHeader (steel ? "RealGuitar Steel String" : "RealGuitar Classic");
        if (lib.banks.empty())
            banks.addItem (-1, lib.error.isNotEmpty() && ! lib.error.startsWith ("No user chords") ? lib.error
                                                                                                    : juce::String ("(no user chord banks)"), false);
        for (size_t b = 0; b < lib.banks.size() && b < 99; ++b)
        {
            const auto& bank = lib.banks[b];
            const auto id = juce::String (steel ? "steel:" : "classic:") + bank.name;
            banks.addItem (101 + edition * 100 + (int) b, bank.name + "  (" + juce::String ((int) bank.chords.size()) + ")"
                                                              + (bank.name == lib.defaultBank ? "  default" : ""),
                           true, id == current);
        }
    }
    banks.addSeparator();
    banks.addItem (99, "Read the banks again (after editing in RealGuitar)");
    banks.addItem (97, "Edit the banks...");
    m.addSubMenu ("RealGuitar user chord bank", banks);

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

        if (id == 97)
        {
            if (onEditBanks) onEditBanks();
            return;
        }

        if (id == 99)
        {
            ctx.processor.reloadUserChords();
            ctx.changed();
            return;
        }

        if (id >= 100 && id < 400)
        {
            juce::String bankId;
            if (id > 100)
            {
                const bool steel = id >= 201;
                const auto& lib = ctx.processor.getUserChords (steel);
                const auto b = (size_t) (id - (steel ? 201 : 101));
                if (b < lib.banks.size())
                    bankId = juce::String (steel ? "steel:" : "classic:") + lib.banks[b].name;
            }
            ctx.processor.setChordBankId (bankId);
            ctx.changed();
            return;
        }

        if (id == 7 || id == 8)
        {
            const int d = id == 7 ? 1 : -1;
            ctx.apply ("Transpose", [d] (EditableRiff& e) { edit::transposeChords (e, d); });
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
                grid.repaint();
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
        grid.repaint();
        repaint();
        showMenu (i, e.position.x);
        return;
    }

    selected = i;

    grid.repaint();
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
        grid.repaint();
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
        grid.repaint();
        return true;
    }

    if (key.getKeyCode() == juce::KeyPress::escapeKey && selected >= 0)
    {
        selected = -1;
        grid.repaint();
        repaint();
        return true;
    }

    return false;   // everything else goes to the editor
}
