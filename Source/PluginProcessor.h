#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "engine/PatternPlayer.h"
#include "model/PatternFile.h"
#include "model/Riff.h"
#include "model/UserChords.h"

#include <optional>

// My RG Pattern Editor. Loads as an instrument with a silent stereo output and plays its pattern
// as MIDI into RealGuitar (see PLAN.md). Incoming MIDI (the chords) passes through.
class MyPatEdAudioProcessor final : public juce::AudioProcessor
{
public:
    MyPatEdAudioProcessor();
    ~MyPatEdAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    using AudioProcessor::processBlockBypassed;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getState() noexcept { return apvts; }

    // ---- The riff (message thread). Saved with the project.
    const rgpe::Riff& getRiff() const noexcept { return riff; }
    void setRiff (const rgpe::Riff& newRiff);                            // no undo step (live edits while dragging)
    // One undo step from `before` to `after` (after is usually already set live)
    void commitEdit (const juce::String& actionName, const rgpe::Riff& before, const rgpe::Riff& after);
    rgpe::PatternReadResult loadPatternFile (const juce::File& file);   // sets the riff when it reads (undoable)
    bool savePatternFile (const juce::File& file);                      // writes the riff; renames it after the file
    int getRiffVersion() const noexcept { return riffVersion; }          // changes on every setRiff

    // Undo history of riff edits (kept while the plugin is loaded; cleared when a project loads)
    juce::UndoManager& getUndoManager() noexcept { return undoManager; }

    // RealGuitar's user chord bank the plugin assumes RealGuitar uses (message thread; read-only,
    // the files are RealGuitar's / RealStrat's). Id: "classic:<bank>", "steel:<bank>", "strat:<bank>" or "" (none). Saved with
    // the plugin state, not in patterns.
    juce::String getChordBankId() const;
    void setChordBankId (const juce::String&);
    const rgpe::UserChordBank* getChordBank();
    const rgpe::UserChordLibrary& getUserChords (int edition);   // see rgpe::editionName
    void reloadUserChords();                                  // after editing chords in RealGuitar
    int getChordBankVersion() const noexcept { return chordBankVersion; }   // changes with bank or files

    // Where "Save As" starts: Documents\MyPatEd\Patterns (created when needed)
    static juce::File userPatternFolder();

    // Folder of the last loaded pattern (for the file chooser)
    juce::File getLastFolder() const;

    // The file the pattern was last loaded from or saved to (empty after New). Saved with the project.
    juce::File getCurrentPatternFile() const;
    void setCurrentPatternFile (const juce::File&);

    // ---- Own transport (the Play button; not saved)
    bool isOwnPlayOn() const noexcept { return ownPlay.load(); }
    void setOwnPlay (bool on) noexcept { ownPlay.store (on); }

    // Plays one stroke now (the "feedback" click), at the default velocity
    // With the chord held (if given), after setting RealGuitar's chord position (1..5; 0 = leave it)
    void previewStroke (int note, const std::vector<int>& chordNotes = {}, int chordPosition = 0);

    // Editor window size, saved with the project (message thread)
    juce::Point<int> getEditorSize() const;
    void setEditorSize (juce::Point<int> size);

    // Written by the audio thread after each block, read by the editor's timer
    struct DisplayState
    {
        std::atomic<bool>   hostPlaying { false };
        std::atomic<double> bpm { 120.0 };
        std::atomic<int>    notesOut { 0 };      // note-ons sent since load (activity display)
        std::atomic<int>    notesIn { 0 };       // note-ons received since load
    };

    const DisplayState& getDisplayState() const noexcept { return display; }
    const rgpe::PatternPlayer& getPlayer() const noexcept { return player; }

    static constexpr int previewVelocity = 100;

private:
    std::optional<rgpe::UserChordLibrary> userChords[rgpe::numEditions];   // read when first needed
    int chordBankVersion = 0;
    rgpe::TransportInfo readTransport();
    void restoreRiffFromState();

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float>* pOutChannel = nullptr;
    std::atomic<float>* pSync = nullptr;
    std::atomic<float>* pLoop = nullptr;
    std::atomic<float>* pLatch = nullptr;
    std::atomic<float>* pSpeed = nullptr;

    rgpe::Riff riff;            // message thread
    int riffVersion = 0;
    juce::UndoManager undoManager;
    std::atomic<bool> ownPlay { false };

    rgpe::PatternPlayer player;
    DisplayState display;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MyPatEdAudioProcessor)
};
