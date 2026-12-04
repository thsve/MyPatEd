#include "ui/ChordBankEditor.h"

#include "model/StrokeMap.h"
#include "ui/PatLookAndFeel.h"

using namespace rgpe;

namespace
{
    juce::String utf8 (const char* s) { return juce::String::fromUTF8 (s); }
    const juce::Colour amber { 0xfff59e0b };

    juce::File backupFolder()
    {
        return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                   .getChildFile ("MyPatEd").getChildFile ("UserChord backups");
    }

    // A text field with an Import button, in a call-out next to "Import from text..."
    class ImportPanel final : public juce::Component
    {
    public:
        ImportPanel (const juce::String& bankName, std::function<juce::String (const juce::String&)> import)
            : doImport (std::move (import))
        {
            text.setMultiLine (true, false);
            text.setReturnKeyStartsNewLine (true);
            text.setFont (juce::FontOptions (14.0f));
            text.setTextToShowWhenEmpty ("One chord per line: chord, position, shape (string 6 first)\n"
                                         "A pos1 5 7 7 6 5 5\nF#m pos2 x 9 7 6 7 x\nD pos3 x 12 12 11 10 10\n"
                                         "E 1 x76450        # comments after a #", palette::textDim);
            addAndMakeVisible (text);

            importButton.setButtonText ("Import into \"" + bankName + "\"");
            importButton.onClick = [this] { result.setText (doImport (text.getText()), juce::dontSendNotification); };
            addAndMakeVisible (importButton);

            result.setJustificationType (juce::Justification::topLeft);
            result.setColour (juce::Label::textColourId, palette::textDim);
            addAndMakeVisible (result);
            setSize (520, 380);
        }

        void resized() override
        {
            auto r = getLocalBounds().reduced (8);
            result.setBounds (r.removeFromBottom (70));
            r.removeFromBottom (6);
            importButton.setBounds (r.removeFromBottom (28).removeFromLeft (260));
            r.removeFromBottom (6);
            text.setBounds (r);
        }

    private:
        std::function<juce::String (const juce::String&)> doImport;
        juce::TextEditor text;
        juce::TextButton importButton;
        juce::Label result;
    };

    void askAsync (juce::Component* near, const juce::String& title, const juce::String& message,
                   const juce::String& okText, std::function<void()> onOk)
    {
        juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                                          .withIconType (juce::MessageBoxIconType::QuestionIcon)
                                          .withTitle (title)
                                          .withMessage (message)
                                          .withButton (okText, 1)
                                          .withButton ("Cancel", 0)
                                          .withAssociatedComponent (near),
                                      [onOk] (int result) { if (result == 1 && onOk) onOk(); });
    }

    void askName (juce::Component* near, const juce::String& title, const juce::String& initial,
                  std::function<void (const juce::String&)> onName)
    {
        auto* w = new juce::AlertWindow (title, "Bank name:", juce::MessageBoxIconType::NoIcon, near);
        w->addTextEditor ("name", initial);
        w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        w->enterModalState (true, juce::ModalCallbackFunction::create ([w, onName] (int result)
        {
            if (result == 1)
                onName (w->getTextEditorContents ("name").trim());
        }), true);
    }
}

//==============================================================================
class ChordBankEditor::ListModel final : public juce::ListBoxModel
{
public:
    std::function<int()> rows;
    std::function<juce::String (int)> text;
    std::function<bool (int)> warn;            // amber text
    std::function<void (int)> selected;

    int getNumRows() override { return rows ? rows() : 0; }

    void paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool isSelected) override
    {
        if (isSelected)
        {
            g.setColour (palette::accent.withAlpha (0.25f));
            g.fillRect (0, 0, width, height);
        }
        g.setColour (warn && warn (row) ? amber : palette::text);
        g.setFont (juce::FontOptions (14.0f));
        g.drawText (text ? text (row) : juce::String(), 8, 0, width - 12, height, juce::Justification::centredLeft, true);
    }

    void selectedRowsChanged (int lastRowSelected) override
    {
        if (selected)
            selected (lastRowSelected);
    }
};

//==============================================================================
// Six strings (string 1 at the top), the nut and 15 frets. Click a fret to put the finger there,
// click it again to mute the string; click the nut column for open / muted.
class ChordBankEditor::Fretboard final : public juce::Component
{
public:
    std::array<int, 6> fret { -1, -1, -1, -1, -1, -1 };
    std::function<void()> onChange;
    static constexpr int frets = 15;

    // The chord the fingers are checked against: chord notes teal with their degree, others red,
    // the lowest note ringed (Bass I); faint dots where the chord's notes are, stronger for the
    // notes the fingering still needs
    Chord chord;
    bool chordKnown = false;
    std::vector<int> missingRequired;

    void paint (juce::Graphics& g) override
    {
        const auto a = board();
        g.setColour (palette::well);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);

        const float colW = columnWidth(), rowH = a.getHeight() / 6.0f;
        const float dotSize = juce::jmin (rowH - 3.0f, colW + 6.0f);

        // Inlays
        g.setColour (palette::panelLight);
        for (int f : { 3, 5, 7, 9, 12, 15 })
        {
            const float cx = a.getX() + nutWidth + (f - 0.5f) * colW;
            if (f == 12)
            {
                g.fillEllipse (cx - 5.0f, a.getY() + rowH * 2.0f - 5.0f, 10.0f, 10.0f);
                g.fillEllipse (cx - 5.0f, a.getY() + rowH * 4.0f - 5.0f, 10.0f, 10.0f);
            }
            else
                g.fillEllipse (cx - 5.0f, a.getCentreY() - 5.0f, 10.0f, 10.0f);
        }

        // Frets and fret numbers
        for (int f = 0; f <= frets; ++f)
        {
            const float x = a.getX() + nutWidth + f * colW;
            g.setColour (f == 0 ? palette::text.withAlpha (0.8f) : palette::outline.brighter (0.4f));
            g.fillRect (x - (f == 0 ? 2.0f : 0.5f), a.getY(), f == 0 ? 4.0f : 1.0f, a.getHeight());
            if (f > 0)
            {
                g.setColour (palette::textDim);
                g.setFont (juce::FontOptions (12.0f));
                g.drawText (juce::String (f), juce::Rectangle<float> (x - colW, a.getBottom() + 2.0f, colW, 15.0f),
                            juce::Justification::centred);
            }
        }

        // Strings
        for (int s = 1; s <= 6; ++s)
        {
            const float y = a.getY() + (s - 0.5f) * rowH;
            g.setColour (palette::strokeString.withAlpha (0.8f));
            g.fillRect (a.getX() + nutWidth, y - 0.5f - (s - 1) * 0.25f, a.getWidth() - nutWidth, 1.0f + (s - 1) * 0.5f);
        }

        auto centreOf = [&] (int s, int f)
        {
            const float y = a.getY() + (s - 0.5f) * rowH;
            const float x = f == 0 ? a.getX() + (nutWidth - 4.0f) / 2.0f : a.getX() + nutWidth + (f - 0.5f) * colW;
            return juce::Point<float> (x, y);
        };

        // Where the chord's notes are: amber (filled) for notes still needed, green rings for notes that
        // may be left out but could be added (e.g. the 5th), faint dots for notes already played
        std::array<bool, 12> played {};
        for (int s = 1; s <= 6; ++s)
            if (fret[(size_t) s - 1] >= 0)
                played[(size_t) ((GuitarVoicing::openStringPitch (s) + fret[(size_t) s - 1]) % 12)] = true;

        if (chordKnown)
            for (int s = 1; s <= 6; ++s)
                for (int f = 0; f <= frets; ++f)
                {
                    const int pc = (GuitarVoicing::openStringPitch (s) + f) % 12;
                    const auto label = degreeLabel (chord, pc);
                    if (label.isEmpty() || fret[(size_t) s - 1] == f || (f == 0 && fret[(size_t) s - 1] < 0))
                        continue;   // the finger itself, or the nut of a muted string (its x)
                    const bool needed = std::find (missingRequired.begin(), missingRequired.end(), pc) != missingRequired.end();
                    const auto c = centreOf (s, f);
                    const bool optional = ! needed && ! played[(size_t) pc];
                    {
                        const float d = dotSize - 4.0f;
                        const auto dot = juce::Rectangle<float> (d, d).withCentre (c);
                        const auto name = juce::String (noteName (GuitarVoicing::openStringPitch (s) + f));
                        if (needed)
                        {
                            g.setColour (amber);
                            g.fillEllipse (dot);
                            g.setColour (palette::well);
                        }
                        else
                        {
                            // Green: may be left out but isn't played; grey: played on another string
                            g.setColour (palette::well);
                            g.fillEllipse (dot);
                            g.setColour (optional ? palette::strokeFull : palette::textDim.withAlpha (0.75f));
                            g.drawEllipse (dot.reduced (1.0f), optional ? 2.0f : 1.5f);
                        }
                        const auto top = dot.withTrimmedBottom (dot.getHeight() * 0.42f).expanded (6.0f, 0.0f);
                        const auto bottom = dot.withTrimmedTop (dot.getHeight() * 0.55f).expanded (6.0f, 0.0f);
                        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
                        g.drawText (label, top.translated (0.0f, 2.0f), juce::Justification::centred);
                        g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
                        g.drawText (name, bottom.translated (0.0f, -2.0f), juce::Justification::centred);
                    }
                }

        // The lowest played string: Bass I
        int lowestString = -1;
        for (int s = 6; s >= 1 && lowestString < 0; --s)
            if (fret[(size_t) s - 1] >= 0)
                lowestString = s;

        // Fingers: the degree on top, the note name below; red with only the note when it isn't in the chord
        for (int s = 1; s <= 6; ++s)
        {
            const int f = fret[(size_t) s - 1];
            const auto c = centreOf (s, juce::jmax (0, f));
            if (f < 0)
            {
                g.setColour (palette::strokeMuted);
                g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
                g.drawText ("x", juce::Rectangle<float> (24.0f, 24.0f).withCentre (c), juce::Justification::centred);
                continue;
            }

            const int pitch = GuitarVoicing::openStringPitch (s) + f;
            const auto name = juce::String (noteName (pitch));
            const auto degree = chordKnown ? degreeLabel (chord, pitch % 12) : juce::String();
            const bool fits = ! chordKnown || degree.isNotEmpty();
            const auto colour = fits ? palette::accent : palette::strokeMuted;
            const auto dot = juce::Rectangle<float> (dotSize, dotSize).withCentre (c);

            if (f == 0)
            {
                g.setColour (palette::well);
                g.fillEllipse (dot);
                g.setColour (colour);
                g.drawEllipse (dot.reduced (1.0f), 2.0f);
            }
            else
            {
                g.setColour (colour);
                g.fillEllipse (dot);
            }

            if (s == lowestString)
            {
                g.setColour (palette::text);
                g.drawEllipse (dot.expanded (2.5f), 2.0f);
            }

            const auto textColour = f == 0 ? colour : palette::well;
            const auto top = dot.withTrimmedBottom (dot.getHeight() * 0.42f).expanded (6.0f, 0.0f);
            const auto bottom = dot.withTrimmedTop (dot.getHeight() * 0.55f).expanded (6.0f, 0.0f);
            g.setColour (textColour);
            if (degree.isNotEmpty())
            {
                g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
                g.drawText (degree, top.translated (0.0f, 2.0f), juce::Justification::centred);
                g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
                g.drawText (name, bottom.translated (0.0f, -2.0f), juce::Justification::centred);
            }
            else
            {
                g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
                g.drawText (name, dot.expanded (6.0f, 0.0f), juce::Justification::centred);
            }
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (auto* parent = getParentComponent())
            parent->grabKeyboardFocus();   // Ctrl+Z after a click

        const auto a = board();
        if (! a.contains (e.position))
            return;

        const int s = juce::jlimit (1, 6, 1 + (int) ((e.position.y - a.getY()) / (a.getHeight() / 6.0f)));
        auto& f = fret[(size_t) s - 1];
        if (e.position.x < a.getX() + nutWidth)
            f = f == 0 ? -1 : 0;
        else
        {
            const int col = juce::jlimit (1, frets, 1 + (int) ((e.position.x - a.getX() - nutWidth) / columnWidth()));
            f = f == col ? -1 : col;
        }
        repaint();
        if (onChange)
            onChange();
    }

private:
    static constexpr float nutWidth = 34.0f;
    juce::Rectangle<float> board() const { return getLocalBounds().toFloat().reduced (6.0f, 6.0f).withTrimmedBottom (14.0f); }
    float columnWidth() const { return (board().getWidth() - nutWidth) / frets; }
};

//==============================================================================
ChordBankEditor::ChordBankEditor (MyPatEdAudioProcessor& p, std::function<void()> savedChanges)
    : processor (p), onSaved (std::move (savedChanges))
{
    for (int e = 0; e < numEditions; ++e)
        editionBox.addItem (editionName (e), e + 1);
    editionBox.onChange = [this]
    {
        if (updating)
            return;
        const int wanted = editionBox.getSelectedId() - 1;
        auto go = [this, wanted] { loadEdition (wanted); };
        if (dirty)
        {
            const juce::ScopedValueSetter<bool> guard (updating, true);
            editionBox.setSelectedId (edition + 1, juce::dontSendNotification);
            askAsync (this, "Unsaved changes", "Forget the changes to this edition's banks?", "Forget them", go);
        }
        else
            go();
    };
    addAndMakeVisible (editionBox);

    bankModel = std::make_unique<ListModel>();
    bankModel->rows = [this] { return (int) lib.banks.size(); };
    bankModel->text = [this] (int i)
    {
        const auto& b = lib.banks[(size_t) i];
        return b.name + "   (" + juce::String ((int) b.chords.size()) + ")" + (b.name == lib.defaultBank ? "   default" : "");
    };
    bankModel->selected = [this] (int i) { if (! updating) selectBank (i); };
    bankList.setModel (bankModel.get());
    bankList.setRowHeight (24);
    bankList.setColour (juce::ListBox::backgroundColourId, palette::well);
    addAndMakeVisible (bankList);

    chordModel = std::make_unique<ListModel>();
    chordModel->rows = [this] { return bank() != nullptr ? (int) bank()->chords.size() : 0; };
    chordModel->text = [this] (int i) { return chordLine (bank()->chords[(size_t) i]); };
    chordModel->warn = [this] (int i)
    {
        const auto& u = bank()->chords[(size_t) i];
        return ! u.known() || ! checkFingering (u.chord, u.position, u.fret).ok;
    };
    chordModel->selected = [this] (int i) { if (! updating) selectChord (i); };
    chordList.setModel (chordModel.get());
    chordList.setRowHeight (24);
    chordList.setColour (juce::ListBox::backgroundColourId, palette::well);
    addAndMakeVisible (chordList);

    newBankButton.onClick = [this] { newBank(); };
    renameBankButton.onClick = [this] { renameBank(); };
    deleteBankButton.onClick = [this] { deleteBank(); };
    defaultButton.onClick = [this] { toggleDefault(); };
    defaultButton.setTooltip ("The bank RealGuitar loads when it starts");
    copyBankButton.onClick = [this] { copyBank(); };
    copyBankButton.setTooltip ("Copies this bank (as shown here) to another instrument and saves it there: a bank with the "
                               "same name gets the chords merged in, its other chords stay");
    addAndMakeVisible (copyBankButton);
    newChordButton.onClick = [this] { newChord(); };
    deleteChordButton.onClick = [this] { deleteChord(); };
    importButton.onClick = [this] { showImport(); };
    importButton.setTooltip ("Paste chords as text (e.g. the shapes Claude reads from a chord chart): A pos1 5 7 7 6 5 5");
    for (auto* b : { &newBankButton, &renameBankButton, &deleteBankButton, &defaultButton, &newChordButton, &deleteChordButton, &importButton })
        addAndMakeVisible (*b);

    // The chord being edited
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
    for (int pos = 1; pos <= 4; ++pos)
        positionBox.addItem ("Pos " + chordPositionName (pos), pos);

    for (auto* b : { &rootBox, &typeBox, &bassBox, &positionBox })
    {
        b->onChange = [this]
        {
            if (updating)
                return;
            pushUndo ("Change the chord");
            current.chord.root = rootBox.getSelectedId() - 1;
            current.chord.type = typeBox.getSelectedId() - 1;
            current.chord.bass = bassBox.getSelectedId() >= 2 ? bassBox.getSelectedId() - 2 : -1;
            if (current.chord.bass == current.chord.root)
                current.chord.bass = -1;
            current.position = juce::jmax (1, positionBox.getSelectedId());
            current.realGuitarType = realGuitarTypeNumber (current.chord.type);
            currentChanged();
        };
        addAndMakeVisible (*b);
    }

    fretboard = std::make_unique<Fretboard>();
    fretboard->onChange = [this]
    {
        pushUndo ("Fretboard");
        current.fret = fretboard->fret;
        currentChanged();
    };
    addAndMakeVisible (*fretboard);

    shapeEdit.setTooltip ("The shape as text, string 6 first (x = not played): x32010, or x 12 11 9 10 x. Press Enter");
    shapeEdit.onReturnKey = [this]
    {
        if (const auto shape = parseShape (shapeEdit.getText()))
        {
            if (*shape != current.fret)
                pushUndo ("Shape");
            current.fret = *shape;
            currentChanged();
        }
        else
            setStatus ("\"" + shapeEdit.getText() + "\" isn't a shape of 6 strings (e.g. x32010 or x 12 11 9 10 x).", true);
    };
    addAndMakeVisible (shapeEdit);

    checkLabel.setJustificationType (juce::Justification::topLeft);
    checkLabel.setFont (juce::FontOptions (14.0f));
    addAndMakeVisible (checkLabel);

    putButton.setTooltip ("Adds the chord to the bank, or replaces the bank's fingering for the same chord and position");
    putButton.onClick = [this] { putInBank(); };
    playButton.setTooltip ("Plays the chord with RealGuitar: its fingering as RealGuitar has it now (your edits after saving and reloading the bank in RealGuitar)");
    playButton.onClick = [this] { processor.previewStroke (17, keyboardNotes (current.chord), current.position); };
    addAndMakeVisible (putButton);
    addAndMakeVisible (playButton);

    statusLabel.setColour (juce::Label::textColourId, palette::textDim);
    addAndMakeVisible (statusLabel);
    undoButton.setTooltip ("Undo the last edit (Ctrl+Z)");
    redoButton.setTooltip ("Redo (Ctrl+Shift+Z or Ctrl+Y)");
    undoButton.onClick = [this] { undo(); };
    redoButton.onClick = [this] { redo(); };
    addAndMakeVisible (undoButton);
    addAndMakeVisible (redoButton);
    setWantsKeyboardFocus (true);
    reloadButton.setTooltip ("Reads the banks again from RealGuitar's file (forgets changes not saved)");
    reloadButton.onClick = [this] { reload(); };
    saveButton.setTooltip ("Writes the banks to RealGuitar's file; RealGuitar uses them at once. A backup of the old file goes to "
                           "Documents\\MyPatEd\\UserChord backups. Close RealGuitar's own Chord Editor first, or answer No when it "
                           "asks to save: it would write its old copy back");
    saveButton.onClick = [this] { save(); };
    addAndMakeVisible (reloadButton);
    addAndMakeVisible (saveButton);

    // Start with the edition and bank the plugin uses
    const auto id = processor.getChordBankId();
    loadEdition (editionOfBankId (id));
    const auto name = id.fromFirstOccurrenceOf (":", false, false);
    for (size_t b = 0; b < lib.banks.size(); ++b)
        if (lib.banks[b].name == name)
            selectBank ((int) b);

    setSize (defaultWidth, defaultHeight);
}

ChordBankEditor::~ChordBankEditor()
{
    bankList.setModel (nullptr);
    chordList.setModel (nullptr);
}

UserChordBank* ChordBankEditor::bank()
{
    return bankIndex >= 0 && bankIndex < (int) lib.banks.size() ? &lib.banks[(size_t) bankIndex] : nullptr;
}

juce::String ChordBankEditor::chordLine (const UserChord& u) const
{
    if (! u.known())
        return "RealGuitar type " + juce::String (u.realGuitarType) + " (not known)";
    const auto ok = checkFingering (u.chord, u.position, u.fret).ok;
    return (ok ? utf8 ("\xe2\x9c\x93  ") : utf8 ("\xe2\x9a\xa0  ")) + chordName (u.chord, false)
           + "   pos " + chordPositionName (u.position) + "   " + shapeText (u.fret);
}

//==============================================================================
void ChordBankEditor::loadEdition (int wanted)
{
    edition = juce::jlimit (0, numEditions - 1, wanted);
    saveButton.setButtonText (edition == 2 ? "Save to RealStrat" : "Save to RealGuitar");
    const auto file = userChordFile (edition);
    lib = readUserChords (file);
    readFailed = file.existsAsFile() && lib.error.isNotEmpty();

    if (! file.existsAsFile())
    {
        lib = {};
        setStatus (editionName (edition) + " has no user chords yet: make a bank, Save creates the file.");
    }
    else if (readFailed)
        setStatus (lib.error + " Nothing can be saved for this edition.", true);
    else
        setStatus (juce::String ((int) lib.banks.size()) + " banks read from " + file.getFullPathName());

    dirty = false;
    savedBytes = writeUserChords (lib);
    undoStack.clear();
    redoStack.clear();
    updateUndoButtons();
    {
        const juce::ScopedValueSetter<bool> guard (updating, true);
        editionBox.setSelectedId (edition + 1, juce::dontSendNotification);
    }
    bankList.updateContent();
    selectBank (lib.banks.empty() ? -1 : 0);
}

void ChordBankEditor::selectBank (int index)
{
    bankIndex = index;
    {
        const juce::ScopedValueSetter<bool> guard (updating, true);
        if (index >= 0)
            bankList.selectRow (index);
        else
            bankList.deselectAllRows();
    }
    bankList.repaint();
    chordList.updateContent();
    chordList.repaint();
    defaultButton.setToggleState (bank() != nullptr && bank()->name == lib.defaultBank, juce::dontSendNotification);
    for (auto* b : { &renameBankButton, &deleteBankButton, &defaultButton, &newChordButton, &importButton, &putButton, &copyBankButton })
        b->setEnabled (bank() != nullptr);
    selectChord (bank() != nullptr && ! bank()->chords.empty() ? 0 : -1);
}

void ChordBankEditor::selectChord (int index)
{
    chordIndex = index;
    {
        const juce::ScopedValueSetter<bool> guard (updating, true);
        if (index >= 0)
            chordList.selectRow (index);
        else
            chordList.deselectAllRows();
    }
    deleteChordButton.setEnabled (index >= 0);

    if (auto* b = bank(); b != nullptr && index >= 0 && index < (int) b->chords.size())
        current = b->chords[(size_t) index];
    else
    {
        current = {};
        current.chord = *parseChord ("C");
        current.position = 1;
        current.fret = guitarVoicing (current.chord, 1).fret;
        current.realGuitarType = 0;
    }
    showCurrent();
}

void ChordBankEditor::showCurrent()
{
    {
        const juce::ScopedValueSetter<bool> guard (updating, true);
        rootBox.setSelectedId (current.chord.root + 1, juce::dontSendNotification);
        typeBox.setSelectedId (current.chord.type + 1, juce::dontSendNotification);   // 0: none (unknown type)
        bassBox.setSelectedId (current.chord.bass >= 0 ? current.chord.bass + 2 : 1, juce::dontSendNotification);
        positionBox.setSelectedId (current.position, juce::dontSendNotification);
    }
    currentChanged();
}

void ChordBankEditor::currentChanged()
{
    fretboard->fret = current.fret;
    fretboard->chord = current.chord;
    fretboard->chordKnown = current.known();
    fretboard->missingRequired = current.known() ? checkFingering (current.chord, current.position, current.fret).missingRequired
                                                 : std::vector<int> {};
    fretboard->repaint();
    shapeEdit.setText (shapeText (current.fret), false);

    if (! current.known())
    {
        checkLabel.setText ("RealGuitar type " + juce::String (current.realGuitarType) + " isn't one of the 30 types.", juce::dontSendNotification);
        checkLabel.setColour (juce::Label::textColourId, amber);
        return;
    }

    const auto check = checkFingering (current.chord, current.position, current.fret);
    const auto name = chordName (current.chord, false);
    juce::String text = check.ok ? utf8 ("\xe2\x9c\x93  A valid ") + name + " fingering."
                                 : utf8 ("\xe2\x9a\xa0  Not a valid ") + name + " fingering:";
    for (const auto& p : check.problems)
        text << "\n" << utf8 ("\xe2\x80\xa2  ") << p;
    for (const auto& r : check.remarks)
        text << "\n" << utf8 ("\xc2\xb7  ") << r;
    text << "\nThe notes form: " << (check.soundsLike.isNotEmpty() ? check.soundsLike : juce::String ("none of the 30 chord types"));

    checkLabel.setText (text, juce::dontSendNotification);
    checkLabel.setColour (juce::Label::textColourId, check.ok ? palette::text : amber);
}

//==============================================================================
void ChordBankEditor::putInBank()
{
    auto* b = bank();
    if (b == nullptr || ! current.known())
        return;
    const bool replacing = b->find (current.chord, current.position) != nullptr;
    pushUndo ("Put in bank");
    b = bank();
    current.realGuitarType = realGuitarTypeNumber (current.chord.type);
    b->set (current);

    int index = -1;
    for (size_t i = 0; i < b->chords.size(); ++i)
        if (b->chords[i].chord == current.chord && b->chords[i].position == current.position)
            index = (int) i;

    chordList.updateContent();
    bankList.repaint();
    selectChord (index);
    setDirty ((replacing ? "Replaced " : "Added ") + chordName (current.chord, false) + " pos " + chordPositionName (current.position)
              + " in \"" + b->name + "\".");
}

void ChordBankEditor::deleteChord()
{
    auto* b = bank();
    if (b == nullptr || chordIndex < 0 || chordIndex >= (int) b->chords.size())
        return;
    const auto removed = b->chords[(size_t) chordIndex];
    pushUndo ("Delete chord");
    b = bank();
    b->chords.erase (b->chords.begin() + chordIndex);
    chordList.updateContent();
    bankList.repaint();
    selectChord (juce::jmin (chordIndex, (int) b->chords.size() - 1));
    setDirty ("Deleted " + chordName (removed.chord, false) + " pos " + chordPositionName (removed.position) + ".");
}

void ChordBankEditor::newChord()
{
    pushUndo ("New chord");
    {
        const juce::ScopedValueSetter<bool> guard (updating, true);
        chordList.deselectAllRows();
    }
    chordIndex = -1;
    deleteChordButton.setEnabled (false);
    // Start from the plugin's own shape for the chord in the boxes
    current.fret = guitarVoicing (current.chord, current.position).fret;
    currentChanged();
    setStatus ("A new chord: set it and its fingering, then Put in bank.");
}

void ChordBankEditor::newBank()
{
    askName (this, "New bank", "My bank", [this] (const juce::String& name)
    {
        if (name.isEmpty() || lib.bank (name) != nullptr)
        {
            setStatus (name.isEmpty() ? "A bank needs a name." : "There is a bank \"" + name + "\" already.", true);
            return;
        }
        pushUndo ("New bank");
        lib.banks.push_back ({ name, 1, {} });
        bankList.updateContent();
        selectBank ((int) lib.banks.size() - 1);
        setDirty ("New bank \"" + name + "\".");
    });
}

void ChordBankEditor::renameBank()
{
    auto* b = bank();
    if (b == nullptr)
        return;
    const auto old = b->name;
    askName (this, "Rename bank", old, [this, old] (const juce::String& name)
    {
        auto* target = lib.bank (old);
        if (target == nullptr || name.isEmpty() || name == old)
            return;
        if (lib.bank (name) != nullptr)
        {
            setStatus ("There is a bank \"" + name + "\" already.", true);
            return;
        }
        pushUndo ("Rename bank");
        target = lib.bank (old);
        target->name = name;
        if (lib.defaultBank == old)
            lib.defaultBank = name;
        renamedFrom = old;
        renamedTo = name;
        bankList.repaint();
        setDirty ("Renamed \"" + old + "\" to \"" + name + "\".");
    });
}

void ChordBankEditor::deleteBank()
{
    auto* b = bank();
    if (b == nullptr)
        return;
    const auto name = b->name;
    askAsync (this, "Delete bank", "Delete the bank \"" + name + "\" with its " + juce::String ((int) b->chords.size())
                  + " chords? (Only when you save; the old file is kept as a backup.)", "Delete", [this, name]
    {
        pushUndo ("Delete bank");
        lib.banks.erase (std::remove_if (lib.banks.begin(), lib.banks.end(), [&] (const UserChordBank& x) { return x.name == name; }),
                         lib.banks.end());
        if (lib.defaultBank == name)
            lib.defaultBank = {};
        bankList.updateContent();
        selectBank (lib.banks.empty() ? -1 : 0);
        setDirty ("Deleted the bank \"" + name + "\".");
    });
}

void ChordBankEditor::toggleDefault()
{
    auto* b = bank();
    if (b == nullptr)
        return;
    pushUndo ("Default bank");
    b = bank();
    lib.defaultBank = lib.defaultBank == b->name ? juce::String() : b->name;
    defaultButton.setToggleState (lib.defaultBank == b->name, juce::dontSendNotification);
    bankList.repaint();
    setDirty (lib.defaultBank.isEmpty() ? juce::String ("No default bank.") : "\"" + b->name + "\" is the default bank.");
}

void ChordBankEditor::copyBank()
{
    const auto* b = bank();
    if (b == nullptr)
        return;

    juce::PopupMenu m;
    for (int e = 0; e < numEditions; ++e)
        if (e != edition)
            m.addItem (e + 1, editionName (e));
    m.addSeparator();
    m.addItem (100, "All other instruments");

    const auto source = *b;   // as shown here, saved or not
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&copyBankButton),
                     [this, source, safe = juce::Component::SafePointer<ChordBankEditor> (this)] (int id)
    {
        if (safe == nullptr || id == 0)
            return;

        juce::StringArray done, failed;
        bool touchedPluginBank = false;
        for (int e = 0; e < numEditions; ++e)
        {
            if (e == edition || (id != 100 && id != e + 1))
                continue;

            const auto file = userChordFile (e);
            auto target = readUserChords (file);
            if (file.existsAsFile() && target.error.isNotEmpty())
            {
                failed.add (editionName (e) + ": its file couldn't be read, so it isn't overwritten");
                continue;
            }
            if (! file.existsAsFile())
                target = {};

            const auto merge = mergeBank (target, source);
            const auto error = saveUserChords (target, file, backupFolder());
            if (error.isNotEmpty())
            {
                failed.add (editionName (e) + ": " + error);
                continue;
            }

            done.add (editionName (e) + (merge.newBank ? " (new bank, " + juce::String (merge.added) + " chords)"
                                                       : " (" + juce::String (merge.added) + " added, " + juce::String (merge.replaced) + " replaced)"));
            touchedPluginBank = touchedPluginBank || editionOfBankId (processor.getChordBankId()) == e;
        }

        if (touchedPluginBank)
        {
            processor.reloadUserChords();
            if (onSaved)
                onSaved();
        }

        juce::String msg;
        if (! done.isEmpty())
            msg << "Copied \"" << source.name << "\" to " << done.joinIntoString (", ") << ", saved (backups in Documents\\MyPatEd\\UserChord backups).";
        if (! failed.isEmpty())
            msg << (msg.isEmpty() ? "" : " ") << "Not copied: " << failed.joinIntoString ("; ") << ".";
        setStatus (msg, ! failed.isEmpty());
    });
}

void ChordBankEditor::showImport()
{
    auto* b = bank();
    if (b == nullptr)
        return;
    const auto name = b->name;
    auto panel = std::make_unique<ImportPanel> (name, [this, name] (const juce::String& text) -> juce::String
    {
        auto* target = lib.bank (name);
        if (target == nullptr)
            return "The bank is gone.";

        const auto result = parseChordList (text);
        if (! result.chords.empty())
        {
            pushUndo ("Import");
            target = lib.bank (name);
        }
        int added = 0, replaced = 0, invalid = 0;
        for (const auto& u : result.chords)
        {
            (target->find (u.chord, u.position) != nullptr ? replaced : added)++;
            if (! checkFingering (u.chord, u.position, u.fret).ok)
                ++invalid;
            target->set (u);
        }

        chordList.updateContent();
        chordList.repaint();
        bankList.repaint();
        if (! result.chords.empty())
        {
            selectChord (chordIndex);
            setDirty ("Imported " + juce::String ((int) result.chords.size()) + " chords into \"" + name + "\".");
        }

        juce::String msg = "Imported " + juce::String (added) + " new, replaced " + juce::String (replaced) + ".";
        if (invalid > 0)
            msg << " " << invalid << " don't pass the checks (marked in the list).";
        if (! result.errors.isEmpty())
            msg << "\nNot read: " << result.errors.joinIntoString ("\n");
        return msg;
    });

    juce::CallOutBox::launchAsynchronously (std::move (panel), importButton.getScreenBounds(), nullptr);
}

void ChordBankEditor::save()
{
    if (readFailed)
    {
        setStatus ("RealGuitar's file couldn't be read, so it isn't overwritten.", true);
        return;
    }

    const auto error = saveUserChords (lib, userChordFile (edition), backupFolder());
    if (error.isNotEmpty())
    {
        setStatus (error, true);
        return;
    }

    // The plugin's own bank choice follows a rename
    const auto prefix = editionPrefix (edition) + ":";
    if (renamedFrom.isNotEmpty() && processor.getChordBankId() == prefix + renamedFrom)
        processor.setChordBankId (prefix + renamedTo);
    renamedFrom = renamedTo = {};

    dirty = false;
    savedBytes = writeUserChords (lib);
    processor.reloadUserChords();
    if (onSaved)
        onSaved();
    setStatus ("Saved; RealGuitar uses it at once (old file in Documents\\MyPatEd\\UserChord backups). If RealGuitar's Chord Editor "
               "is open on this bank, answer No when it asks to save.");
    repaint();
}

void ChordBankEditor::reload()
{
    auto go = [this]
    {
        const auto name = bank() != nullptr ? bank()->name : juce::String();
        loadEdition (edition);
        for (size_t b = 0; b < lib.banks.size(); ++b)
            if (lib.banks[b].name == name)
                selectBank ((int) b);
    };
    if (dirty)
        askAsync (this, "Reload", "Forget the changes and read RealGuitar's file again?", "Reload", go);
    else
        go();
}

ChordBankEditor::State ChordBankEditor::stateNow (const juce::String& what) const
{
    return { lib, bankIndex, chordIndex, current, what };
}

void ChordBankEditor::pushUndo (const juce::String& what)
{
    undoStack.push_back (stateNow (what));
    if (undoStack.size() > 200)
        undoStack.erase (undoStack.begin());
    redoStack.clear();
    updateUndoButtons();
}

void ChordBankEditor::undo()
{
    if (undoStack.empty())
        return;
    auto st = std::move (undoStack.back());
    undoStack.pop_back();
    redoStack.push_back (stateNow (st.what));
    restore (st);
    setStatus ("Undone: " + st.what + (dirty ? juce::String ("  Not saved yet.") : juce::String()));
}

void ChordBankEditor::redo()
{
    if (redoStack.empty())
        return;
    auto st = std::move (redoStack.back());
    redoStack.pop_back();
    undoStack.push_back (stateNow (st.what));
    restore (st);
    setStatus ("Redone: " + st.what + (dirty ? juce::String ("  Not saved yet.") : juce::String()));
}

void ChordBankEditor::restore (const State& st)
{
    lib = st.lib;
    bankIndex = st.bank < (int) lib.banks.size() ? st.bank : -1;
    {
        const juce::ScopedValueSetter<bool> guard (updating, true);
        bankList.updateContent();
        if (bankIndex >= 0) bankList.selectRow (bankIndex); else bankList.deselectAllRows();
        chordList.updateContent();
        chordIndex = bank() != nullptr && st.chord < (int) bank()->chords.size() ? st.chord : -1;
        if (chordIndex >= 0) chordList.selectRow (chordIndex); else chordList.deselectAllRows();
    }
    bankList.repaint();
    chordList.repaint();
    defaultButton.setToggleState (bank() != nullptr && bank()->name == lib.defaultBank, juce::dontSendNotification);
    for (auto* b : { &renameBankButton, &deleteBankButton, &defaultButton, &newChordButton, &importButton, &putButton, &copyBankButton })
        b->setEnabled (bank() != nullptr);
    deleteChordButton.setEnabled (chordIndex >= 0);

    current = st.current;
    showCurrent();
    dirty = writeUserChords (lib) != savedBytes;
    updateUndoButtons();
    repaint();
}

void ChordBankEditor::updateUndoButtons()
{
    undoButton.setEnabled (! undoStack.empty());
    redoButton.setEnabled (! redoStack.empty());
}

bool ChordBankEditor::keyPressed (const juce::KeyPress& key)
{
    const auto mods = key.getModifiers();
    if (mods.isCommandDown() && key.getKeyCode() == 'Z')
    {
        mods.isShiftDown() ? redo() : undo();
        return true;
    }
    if (mods.isCommandDown() && key.getKeyCode() == 'Y')
    {
        redo();
        return true;
    }
    return false;
}

void ChordBankEditor::setDirty (const juce::String& what)
{
    dirty = true;
    setStatus (what + "  Not saved yet.");
    repaint();
}

void ChordBankEditor::setStatus (const juce::String& text, bool error)
{
    statusLabel.setText (text, juce::dontSendNotification);
    statusLabel.setColour (juce::Label::textColourId, error ? palette::strokeMuted : palette::textDim);
}

//==============================================================================
void ChordBankEditor::paint (juce::Graphics& g)
{
    g.fillAll (palette::background);
    g.setColour (palette::textDim);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    for (const auto& [text, area] : { std::pair<const char*, juce::Rectangle<int>> { "BANKS", banksTitle },
                                      { "CHORDS IN THE BANK", chordsTitle }, { "CHORD", chordTitle } })
        g.drawText (text, area, juce::Justification::centredLeft);

    if (dirty)
    {
        g.setColour (amber);
        g.fillEllipse (saveButton.getBounds().toFloat().withWidth (8.0f).withHeight (8.0f).translated (-14.0f, 10.0f));
    }
}

void ChordBankEditor::resized()
{
    auto r = getLocalBounds().reduced (10);

    auto bottom = r.removeFromBottom (30);
    saveButton.setBounds (bottom.removeFromRight (160));
    bottom.removeFromRight (24);
    reloadButton.setBounds (bottom.removeFromRight (80));
    bottom.removeFromRight (16);
    redoButton.setBounds (bottom.removeFromRight (64));
    bottom.removeFromRight (4);
    undoButton.setBounds (bottom.removeFromRight (64));
    bottom.removeFromRight (8);
    statusLabel.setBounds (bottom);
    r.removeFromBottom (8);

    // Banks
    auto left = r.removeFromLeft (230);
    banksTitle = left.removeFromTop (18);
    editionBox.setBounds (left.removeFromTop (26));
    left.removeFromTop (6);
    auto row3 = left.removeFromBottom (26);
    auto row2 = left.removeFromBottom (26);
    auto row1 = left.removeFromBottom (26);
    left.removeFromBottom (6);
    copyBankButton.setBounds (row3.reduced (2, 0).withTrimmedTop (2));
    newBankButton.setBounds (row1.removeFromLeft (row1.getWidth() / 2).reduced (2, 0));
    renameBankButton.setBounds (row1.reduced (2, 0));
    deleteBankButton.setBounds (row2.removeFromLeft (row2.getWidth() / 2).reduced (2, 0).withTrimmedTop (2));
    defaultButton.setBounds (row2.reduced (2, 0).withTrimmedTop (2));
    bankList.setBounds (left);
    r.removeFromLeft (12);

    // Chords
    auto middle = r.removeFromLeft (310);
    chordsTitle = middle.removeFromTop (18);
    auto importRow = middle.removeFromBottom (26);
    auto buttons = middle.removeFromBottom (28);
    middle.removeFromBottom (6);
    importButton.setBounds (importRow.reduced (2, 0));
    newChordButton.setBounds (buttons.removeFromLeft (buttons.getWidth() / 2).reduced (2, 2));
    deleteChordButton.setBounds (buttons.reduced (2, 2));
    chordList.setBounds (middle);
    r.removeFromLeft (12);

    // The chord
    chordTitle = r.removeFromTop (18);
    auto boxes = r.removeFromTop (26);
    rootBox.setBounds (boxes.removeFromLeft (84));
    boxes.removeFromLeft (4);
    positionBox.setBounds (boxes.removeFromRight (84));
    boxes.removeFromRight (4);
    bassBox.setBounds (boxes.removeFromRight (84));
    boxes.removeFromRight (4);
    typeBox.setBounds (boxes);
    r.removeFromTop (8);
    fretboard->setBounds (r.removeFromTop (260));
    r.removeFromTop (8);
    shapeEdit.setBounds (r.removeFromTop (26));
    r.removeFromTop (8);
    auto actions = r.removeFromBottom (28);
    putButton.setBounds (actions.removeFromLeft (140));
    actions.removeFromLeft (8);
    playButton.setBounds (actions.removeFromLeft (80));
    r.removeFromBottom (6);
    checkLabel.setBounds (r);
}

//==============================================================================
ChordBankWindow::ChordBankWindow (MyPatEdAudioProcessor& p, juce::LookAndFeel& laf, std::function<void()> savedChanges,
                                  std::function<void()> closed)
    : juce::DocumentWindow ("Chord bank editor (RealGuitar, RealStrat)", palette::background, juce::DocumentWindow::closeButton),
      onClosed (std::move (closed))
{
    setLookAndFeel (&laf);
    setUsingNativeTitleBar (true);
    editor = new ChordBankEditor (p, std::move (savedChanges));
    setContentOwned (editor, true);
    setResizable (true, false);
    setResizeLimits (1000, 640, 2400, 1600);
    centreWithSize (getWidth(), getHeight());
    setAlwaysOnTop (true);
    setVisible (true);
}

ChordBankWindow::~ChordBankWindow()
{
    setLookAndFeel (nullptr);
}

void ChordBankWindow::closeButtonPressed()
{
    auto close = [this] { if (onClosed) onClosed(); };
    if (editor != nullptr && editor->hasUnsavedChanges())
        askAsync (this, "Unsaved changes", "Close the chord bank editor and forget the changes?", "Close", close);
    else
        close();
}
