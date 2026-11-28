#include "Parameters.h"

namespace rgpe::params
{
    juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
    {
        using namespace juce;
        AudioProcessorValueTreeState::ParameterLayout layout;
        const int v1 = 1;

        layout.add (std::make_unique<AudioParameterInt> (ParameterID { outChannel, v1 }, "Output Channel", 1, 16, 1));
        // On/off settings are Off/On choices, not AudioParameterBool: a bool keeps an in-between
        // normalised value set by a host, but saves and restores it as 0 or 1 (pluginval flags
        // that; MyLFO hit the same with Tempo Sync).
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { sync, v1 }, "Sync to Host", offOnNames, 1));
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { loop, v1 }, "Loop", offOnNames, 1));
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { latch, v1 }, "Latch Chord", offOnNames, 0));
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { speed, v1 }, "Speed", speedNames, 1));

        return layout;
    }
}
