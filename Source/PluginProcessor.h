#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "engine/TestStrummer.h"

// My RG Pattern Editor. Loads as an instrument with a silent stereo output and sends its pattern
// as MIDI to RealGuitar (see PLAN.md). Phase 0: incoming MIDI passes through, plus a test strum.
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

    // Phase 0 routing test (saved with the project)
    bool isTestStrumOn() const noexcept { return testStrumOn.load(); }
    void setTestStrumOn (bool on);

    // Editor window size, saved with the project (message thread)
    juce::Point<int> getEditorSize() const;
    void setEditorSize (juce::Point<int> size);

    // Written by the audio thread after each block, read by the editor's timer
    struct DisplayState
    {
        std::atomic<bool>   playing { false };
        std::atomic<double> ppq { 0.0 };
        std::atomic<double> bpm { 120.0 };
        std::atomic<int>    timeSigNumerator { 4 };
        std::atomic<int>    timeSigDenominator { 4 };
        std::atomic<int>    notesOut { 0 };      // note-ons sent since load (activity display)
        std::atomic<int>    notesIn { 0 };       // note-ons received since load
    };

    const DisplayState& getDisplayState() const noexcept { return display; }

    static constexpr int outputChannel = 1;     // phase 0: fixed; becomes a parameter later

private:
    rgpe::TransportInfo readTransport();

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<bool> testStrumOn { true };

    rgpe::TestStrummer strummer;
    double currentSampleRate = 44100.0;
    DisplayState display;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MyPatEdAudioProcessor)
};
