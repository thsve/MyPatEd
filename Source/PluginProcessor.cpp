#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    const juce::Identifier stateType   { "MyPatEd" };
    const juce::Identifier testStrumId { "testStrum" };
    const juce::Identifier editorWId   { "editorWidth" };
    const juce::Identifier editorHId   { "editorHeight" };
}

MyPatEdAudioProcessor::MyPatEdAudioProcessor()
    // Silent stereo output: needed so Cubase/Bitwig treat this as an instrument.
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, stateType, {})
{
    apvts.state.setProperty (testStrumId, true, nullptr);
}

void MyPatEdAudioProcessor::prepareToPlay (double sampleRate, int)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
}

bool MyPatEdAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

rgpe::TransportInfo MyPatEdAudioProcessor::readTransport()
{
    rgpe::TransportInfo t;

    if (auto* ph = getPlayHead())
    {
        if (const auto pos = ph->getPosition())
        {
            t.isPlaying = pos->getIsPlaying();

            if (const auto ppq = pos->getPpqPosition())
                t.ppqPosition = *ppq;
            else
                t.isPlaying = false;   // no musical position: can't sync

            if (const auto bpm = pos->getBpm())
                t.bpm = *bpm;

            if (const auto sig = pos->getTimeSignature())
            {
                display.timeSigNumerator.store (sig->numerator);
                display.timeSigDenominator.store (sig->denominator);
            }
        }
    }

    return t;
}

void MyPatEdAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    // Incoming MIDI passes through (DAW chords go on to RealGuitar)
    int incoming = 0;
    for (const auto m : midi)
        if (m.getMessage().isNoteOn())
            ++incoming;

    const auto transport = readTransport();

    juce::MidiBuffer generated;
    strummer.process (testStrumOn.load(), transport, buffer.getNumSamples(), currentSampleRate, outputChannel, generated);

    int outgoing = 0;
    for (const auto m : generated)
        if (m.getMessage().isNoteOn())
            ++outgoing;

    midi.addEvents (generated, 0, -1, 0);

    display.playing.store (transport.isPlaying);
    display.ppq.store (transport.ppqPosition);
    display.bpm.store (transport.bpm);
    display.notesIn.fetch_add (incoming);
    display.notesOut.fetch_add (outgoing);
}

void MyPatEdAudioProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    // Pass MIDI through, but never leave a stroke or the test chord hanging in RealGuitar
    buffer.clear();
    strummer.releaseAll (outputChannel, midi);
}

void MyPatEdAudioProcessor::setTestStrumOn (bool on)
{
    testStrumOn.store (on);
    apvts.state.setProperty (testStrumId, on, nullptr);
}

juce::Point<int> MyPatEdAudioProcessor::getEditorSize() const
{
    return { (int) apvts.state.getProperty (editorWId, 0), (int) apvts.state.getProperty (editorHId, 0) };
}

void MyPatEdAudioProcessor::setEditorSize (juce::Point<int> size)
{
    apvts.state.setProperty (editorWId, size.x, nullptr);
    apvts.state.setProperty (editorHId, size.y, nullptr);
}

void MyPatEdAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void MyPatEdAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            testStrumOn.store ((bool) apvts.state.getProperty (testStrumId, true));
        }
    }
}

juce::AudioProcessorEditor* MyPatEdAudioProcessor::createEditor()
{
    return new MyPatEdAudioProcessorEditor (*this);
}

// This creates new instances of the plugin
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MyPatEdAudioProcessor();
}
