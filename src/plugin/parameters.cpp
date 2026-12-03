#include "parameters.hpp"

namespace dkparams {

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout() {
    using Parameter = juce::AudioParameterFloat;

    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add(std::make_unique<Parameter>(juce::ParameterID{ids::drive, 1}, "Drive",
                                           juce::NormalisableRange<float>{-36.0f, 36.0f, 0.1f},
                                           Defaults::driveDecibels));
    layout.add(std::make_unique<Parameter>(juce::ParameterID{ids::sag, 1}, "Sag",
                                           juce::NormalisableRange<float>{0.0f, 1.0f},
                                           Defaults::sag));
    layout.add(std::make_unique<Parameter>(juce::ParameterID{ids::morph, 1}, "Morph",
                                           juce::NormalisableRange<float>{0.0f, 1.0f},
                                           Defaults::morph));
    layout.add(std::make_unique<Parameter>(juce::ParameterID{ids::sub, 1}, "Sub",
                                           juce::NormalisableRange<float>{0.0f, 1.0f},
                                           Defaults::sub));
    layout.add(std::make_unique<Parameter>(juce::ParameterID{ids::gate, 1}, "Gate",
                                           juce::NormalisableRange<float>{0.0f, 1.0f},
                                           Defaults::gate));
    layout.add(std::make_unique<Parameter>(juce::ParameterID{ids::tone, 1}, "Tone",
                                           juce::NormalisableRange<float>{0.0f, 1.0f},
                                           Defaults::tone));
    layout.add(std::make_unique<Parameter>(juce::ParameterID{ids::output, 1}, "Output",
                                           juce::NormalisableRange<float>{-36.0f, 6.0f, 0.1f},
                                           Defaults::outputDecibels));

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ids::oversampling, 1}, "Oversampling",
        juce::StringArray{"Off", "2x", "4x"}, Defaults::oversampling));

    return layout;
}

} // namespace dkparams
