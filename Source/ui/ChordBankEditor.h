#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "PluginProcessor.h"
#include "model/ChordRules.h"

// The Chord bank editor: RealGuitar's user chord banks, edited on a fretboard with the Chord Map's
// checks, imported from text, and saved back to RealGuitar's file (with a backup first).
//  - left: the instrument (RealGuitar Classic / Steel String, RealStrat) and its banks (new, rename, delete, default)
//  - middle: the bank's chords with a check mark; New chord, Delete, Import from text
//  - right: the chord (root, type, bass, position), the fretboard, the shape as text and the checks;
//    "Put in bank" adds it or replaces the one for the same chord and position
//  - bottom: what changed, Reload, Save to RealGuitar
// Changes stay here until saved. The plugin re-reads the banks after saving. Ctrl+Z / Ctrl+Shift+Z
// (or Ctrl+Y) and the Undo / Redo buttons step through the edits.
class ChordBankEditor final : public juce::Component
{
public:
    ChordBankEditor (MyPatEdAudioProcessor&, std::function<void()> savedChanges);
    ~ChordBankEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    bool hasUnsavedChanges() const noexcept { return dirty; }
    static constexpr int defaultWidth = 1120, defaultHeight = 700;

    class Fretboard;

private:
    class ListModel;

    void loadEdition (int edition);
    void selectBank (int index);
    void selectChord (int index);
    void showCurrent();               // the edited chord into the boxes, fretboard, shape and checks
    void currentChanged();            // after an edit of the chord: checks again
    void putInBank();
    void deleteChord();
    void newChord();
    void newBank();
    void renameBank();
    void deleteBank();
    void toggleDefault();
    void copyBank();                  // Copy bank to...: another instrument's file, merged, saved
    void showImport();
    void save();
    void reload();
    void setDirty (const juce::String& what);

    // Edit history: the banks, the selection and the chord being edited, before each edit
    struct State
    {
        rgpe::UserChordLibrary lib;
        int bank = -1, chord = -1;
        rgpe::UserChord current;
        juce::String what;
    };
    std::vector<State> undoStack, redoStack;
    juce::MemoryBlock savedBytes;     // the file as read or last saved: undoing back to it is "no changes"
    State stateNow (const juce::String& what) const;
    void pushUndo (const juce::String& what);
    void undo();
    void redo();
    void restore (const State&);
    void updateUndoButtons();
    void setStatus (const juce::String&, bool error = false);
    rgpe::UserChordBank* bank();
    juce::String chordLine (const rgpe::UserChord&) const;

    MyPatEdAudioProcessor& processor;
    std::function<void()> onSaved;

    int edition = 0;                  // rgpe::editionName
    rgpe::UserChordLibrary lib;       // the working copy
    int bankIndex = -1, chordIndex = -1;
    rgpe::UserChord current;
    bool dirty = false, updating = false;
    bool readFailed = false;          // RealGuitar's file exists but couldn't be read: never overwritten
    juce::String renamedFrom, renamedTo;
    juce::Rectangle<int> banksTitle, chordsTitle, chordTitle;

    juce::ComboBox editionBox;
    std::unique_ptr<ListModel> bankModel, chordModel;
    juce::ListBox bankList, chordList;
    juce::TextButton newBankButton { "New" }, renameBankButton { "Rename" }, deleteBankButton { "Delete" },
                     defaultButton { "Default" }, copyBankButton { "Copy bank to..." };
    juce::TextButton newChordButton { "New chord" }, deleteChordButton { "Delete" }, importButton { "Import from text..." };

    juce::ComboBox rootBox, typeBox, bassBox, positionBox;
    std::unique_ptr<Fretboard> fretboard;
    juce::TextEditor shapeEdit;
    juce::Label checkLabel;
    juce::TextButton putButton { "Put in bank" }, playButton { "Play" };

    juce::Label statusLabel;
    juce::TextButton undoButton { "Undo" }, redoButton { "Redo" };
    juce::TextButton reloadButton { "Reload" }, saveButton { "Save to RealGuitar" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChordBankEditor)
};

// The editor in its own window (owned by the plugin window, closed with it)
class ChordBankWindow final : public juce::DocumentWindow
{
public:
    ChordBankWindow (MyPatEdAudioProcessor&, juce::LookAndFeel&, std::function<void()> savedChanges,
                     std::function<void()> closed);
    ~ChordBankWindow() override;
    void closeButtonPressed() override;

private:
    ChordBankEditor* editor = nullptr;
    std::function<void()> onClosed;
};
