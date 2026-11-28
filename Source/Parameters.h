#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace rgpe::params
{
    // Parameter IDs are saved in DAW projects. Never rename them; add new ones instead.
    // Version 1 (phase 2)
    inline constexpr auto outChannel = "outChannel";   // 1..16: every stroke is sent on this channel
    inline constexpr auto sync       = "sync";         // follow the host's transport
    inline constexpr auto loop       = "loop";         // repeat the pattern (off: play it once)
    inline constexpr auto latch      = "latch";        // keep the last chord after its keys are released
    inline constexpr auto speed      = "speed";        // half / normal / double time

    inline const juce::StringArray offOnNames { "Off", "On" };

    // Order must match speedFactor()
    inline const juce::StringArray speedNames { juce::String::fromUTF8 ("\xc2\xbd\xc3\x97"),    // ½×
                                                juce::String::fromUTF8 ("1\xc3\x97"),
                                                juce::String::fromUTF8 ("2\xc3\x97") };

    inline double speedFactor (int index) noexcept
    {
        return index == 0 ? 0.5 : (index == 2 ? 2.0 : 1.0);
    }

    juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
}
