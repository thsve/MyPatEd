// Renders the plugin window offscreen to a PNG, for checking the layout without a host.
// MyPatEdSnapshot <out.png> [pattern.mid] [width height] [right]
// "right" presses the Right arrow once (selects the first stroke), to show the properties bar
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <iostream>

#include "PluginProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI gui;

    if (argc < 2)
    {
        std::cout << "MyPatEdSnapshot <out.png> [pattern.mid] [width height]" << std::endl;
        return 1;
    }

    std::unique_ptr<juce::AudioProcessor> proc (createPluginFilter());
    auto* p = dynamic_cast<MyPatEdAudioProcessor*> (proc.get());
    p->prepareToPlay (48000.0, 512);

    if (argc >= 3)
    {
        const auto r = p->loadPatternFile (juce::File (juce::String::fromUTF8 (argv[2])));
        std::cout << (r.ok ? "loaded " : "load failed ") << r.error << std::endl;
    }

    std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
    if (argc >= 5)
        ed->setSize (juce::String (argv[3]).getIntValue(), juce::String (argv[4]).getIntValue());

    if (argc >= 6 && juce::String (argv[5]) == "right")
        ed->keyPressed (juce::KeyPress (juce::KeyPress::rightKey));


    const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
    juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (juce::String::fromUTF8 (argv[1])));
    out.deleteFile();
    juce::FileOutputStream os (out);
    juce::PNGImageFormat png;
    const bool ok = os.openedOk() && png.writeImageToStream (img, os);
    std::cout << (ok ? "wrote " : "failed ") << out.getFullPathName() << std::endl;
    ed.reset();
    return ok ? 0 : 1;
}
