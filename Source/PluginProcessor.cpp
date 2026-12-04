#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Parameters.h"

namespace
{
    const juce::Identifier stateType  { "MyPatEd" };
    const juce::Identifier editorWId  { "editorWidth" };
    const juce::Identifier editorHId  { "editorHeight" };
    const juce::Identifier lastDirId  { "lastFolder" };
    const juce::Identifier fileId     { "patternFile" };
}

MyPatEdAudioProcessor::MyPatEdAudioProcessor()
    // Silent stereo output: needed so Cubase/Bitwig treat this as an instrument.
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, stateType, rgpe::params::createLayout())
{
    namespace ids = rgpe::params;
    pOutChannel = apvts.getRawParameterValue (ids::outChannel);
    pSync       = apvts.getRawParameterValue (ids::sync);
    pLoop       = apvts.getRawParameterValue (ids::loop);
    pLatch      = apvts.getRawParameterValue (ids::latch);
    pSpeed      = apvts.getRawParameterValue (ids::speed);

    setRiff ({});   // an empty one-bar riff until a pattern is loaded
}

void MyPatEdAudioProcessor::prepareToPlay (double sampleRate, int)
{
    player.prepare (sampleRate);
}

bool MyPatEdAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

rgpe::TransportInfo MyPatEdAudioProcessor::readTransport()
{
    rgpe::TransportInfo t;
    t.bpm = 0.0;   // unknown unless the host says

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
        }
    }

    return t;
}

void MyPatEdAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    int incoming = 0;
    for (const auto m : midi)
        if (m.getMessage().isNoteOn())
            ++incoming;

    const auto transport = readTransport();

    rgpe::PlayerSettings s;
    s.outChannel = (int) pOutChannel->load();
    s.sync       = pSync->load() > 0.5f;
    s.loop       = pLoop->load() > 0.5f;
    s.latch      = pLatch->load() > 0.5f;
    s.speed      = rgpe::params::speedFactor ((int) pSpeed->load());
    s.ownPlay    = ownPlay.load();

    player.process (transport, s, buffer.getNumSamples(), midi);

    // Own transport with Loop off: the Play button switches itself off at the end
    if (s.ownPlay && ! s.loop && player.hasFinished() && ! (s.sync && transport.isPlaying))
        ownPlay.store (false);

    int outgoing = 0;
    for (const auto m : midi)
        if (m.getMessage().isNoteOn())
            ++outgoing;

    display.hostPlaying.store (transport.isPlaying);
    display.bpm.store (transport.bpm > 0.0 ? transport.bpm : 0.0);
    display.notesIn.fetch_add (incoming);
    display.notesOut.fetch_add (juce::jmax (0, outgoing - incoming));
}

void MyPatEdAudioProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    // MIDI passes through untouched, but nothing of ours may keep sounding in RealGuitar
    buffer.clear();
    juce::MidiBuffer releases;
    player.releaseAll (releases, (int) pOutChannel->load());
    midi.addEvents (releases, 0, -1, 0);
}

//==============================================================================
void MyPatEdAudioProcessor::setRiff (const rgpe::Riff& newRiff)
{
    riff = newRiff;
    riff.sortEvents();
    ++riffVersion;

    if (auto old = apvts.state.getChildWithName (rgpe::riffstate::type); old.isValid())
        apvts.state.removeChild (old, nullptr);

    apvts.state.appendChild (rgpe::riffToValueTree (riff), nullptr);
    player.setRiff (riff);
}

namespace
{
    // One undo step: the whole riff before and after (riffs are small)
    class RiffChange final : public juce::UndoableAction
    {
    public:
        RiffChange (MyPatEdAudioProcessor& p, rgpe::Riff b, rgpe::Riff a)
            : processor (p), before (std::move (b)), after (std::move (a)) {}

        bool perform() override { processor.setRiff (after); return true; }
        bool undo() override    { processor.setRiff (before); return true; }
        int getSizeInUnits() override { return 1 + (int) (before.strokes.size() + after.strokes.size()) / 16; }

    private:
        MyPatEdAudioProcessor& processor;
        rgpe::Riff before, after;
    };
}

void MyPatEdAudioProcessor::commitEdit (const juce::String& actionName, const rgpe::Riff& before, const rgpe::Riff& after)
{
    if (before == after)
    {
        if (! (riff == after))
            setRiff (after);
        return;
    }

    undoManager.beginNewTransaction (actionName);
    undoManager.perform (new RiffChange (*this, before, after), actionName);
}

rgpe::PatternReadResult MyPatEdAudioProcessor::loadPatternFile (const juce::File& file)
{
    auto result = rgpe::readPattern (file);

    if (result.ok)
    {
        // The chord lane (with key, scale and Pos) stays; a short pattern repeats under it
        const int passes = rgpe::edit::keepChordLane (result.riff, riff);
        if (passes > 1)
            result.warnings.add ("Repeated " + juce::String (passes) + " times to cover the chords.");
        commitEdit ("Load " + result.riff.name, riff, result.riff);
        apvts.state.setProperty (lastDirId, file.getParentDirectory().getFullPathName(), nullptr);
        setCurrentPatternFile (file);
    }

    return result;
}

bool MyPatEdAudioProcessor::savePatternFile (const juce::File& file)
{
    auto named = riff;
    named.name = file.getFileNameWithoutExtension();

    if (! rgpe::writePattern (named, file))
        return false;

    if (! (named == riff))
        commitEdit ("Rename to " + named.name, riff, named);

    apvts.state.setProperty (lastDirId, file.getParentDirectory().getFullPathName(), nullptr);
    setCurrentPatternFile (file);
    return true;
}

juce::File MyPatEdAudioProcessor::userPatternFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("MyPatEd").getChildFile ("Patterns");
}

juce::File MyPatEdAudioProcessor::getLastFolder() const
{
    return juce::File (apvts.state.getProperty (lastDirId, {}).toString());
}

juce::File MyPatEdAudioProcessor::getCurrentPatternFile() const
{
    const auto path = apvts.state.getProperty (fileId, {}).toString();
    return path.isEmpty() ? juce::File() : juce::File (path);
}

void MyPatEdAudioProcessor::setCurrentPatternFile (const juce::File& file)
{
    apvts.state.setProperty (fileId, file == juce::File() ? juce::String() : file.getFullPathName(), nullptr);
}

void MyPatEdAudioProcessor::restoreRiffFromState()
{
    const auto child = apvts.state.getChildWithName (rgpe::riffstate::type);
    setRiff (child.isValid() ? rgpe::riffFromValueTree (child) : rgpe::Riff {});
}

void MyPatEdAudioProcessor::previewStroke (int note, const std::vector<int>& chordNotes, int chordPosition)
{
    player.queuePreview (note, previewVelocity, chordNotes, chordPosition);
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

//==============================================================================
namespace { const juce::Identifier chordBankId { "chordBank" }; }

juce::String MyPatEdAudioProcessor::getChordBankId() const
{
    return apvts.state.getProperty (chordBankId).toString();
}

void MyPatEdAudioProcessor::setChordBankId (const juce::String& id)
{
    apvts.state.setProperty (chordBankId, id, nullptr);
    ++chordBankVersion;
}

const rgpe::UserChordLibrary& MyPatEdAudioProcessor::getUserChords (int edition)
{
    edition = juce::jlimit (0, rgpe::numEditions - 1, edition);
    auto& lib = userChords[edition];
    if (! lib.has_value())
        lib = rgpe::readUserChords (rgpe::userChordFile (edition));
    return *lib;
}

void MyPatEdAudioProcessor::reloadUserChords()
{
    for (auto& lib : userChords)
        lib.reset();
    ++chordBankVersion;
}

const rgpe::UserChordBank* MyPatEdAudioProcessor::getChordBank()
{
    const auto id = getChordBankId();
    if (id.isEmpty())
        return nullptr;
    return getUserChords (rgpe::editionOfBankId (id)).bank (id.fromFirstOccurrenceOf (":", false, false));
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
            restoreRiffFromState();
            undoManager.clearUndoHistory();
            ++chordBankVersion;   // the bank choice comes with the state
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
