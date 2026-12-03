#include "plugin_processor.hpp"

namespace {
// Default parameter values; APVTS wiring arrives in the plugin-apvts-ui stage.
constexpr float defaultDriveDecibels  = 12.0f;
constexpr float defaultSagAmount      = 0.5f;
constexpr float defaultMorph          = 0.0f;
constexpr float defaultSubMix         = 0.0f;
constexpr float defaultGateThreshold  = 0.0f;
constexpr float defaultTone           = 0.7f;
constexpr float defaultOutputDecibels = -6.0f;
} // namespace

DkEffectAudioProcessor::DkEffectAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::mono(), true)
                         .withOutput("Output", juce::AudioChannelSet::mono(), true)) {
    chain.setDriveDecibels(defaultDriveDecibels);
    chain.setSagAmount(defaultSagAmount);
    chain.setMorph(defaultMorph);
    chain.setSubMix(defaultSubMix);
    chain.setGateThreshold(defaultGateThreshold);
    chain.setTone(defaultTone);
    chain.setOutputDecibels(defaultOutputDecibels);
    chain.setOversamplingIndex(0);
}

void DkEffectAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    const juce::dsp::ProcessSpec spec{sampleRate, (juce::uint32)samplesPerBlock, 1};
    chain.prepare(spec);
}

void DkEffectAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) {
    juce::ScopedNoDenormals noDenormals;

    jassert(buffer.getNumChannels() == 1);
    chain.process(buffer);
}

void DkEffectAudioProcessor::getStateInformation(juce::MemoryBlock&) {}

bool DkEffectAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    return layouts.getMainInputChannelSet() == juce::AudioChannelSet::mono() &&
           layouts.getMainOutputChannelSet() == juce::AudioChannelSet::mono();
}

void DkEffectAudioProcessor::setStateInformation(const void*, int) {}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new DkEffectAudioProcessor();
}
