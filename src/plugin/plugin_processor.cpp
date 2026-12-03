#include "plugin_processor.hpp"

#include "plugin_editor.hpp"

namespace {
// Ranges and defaults shared by the parameter layout and the editor.
constexpr float driveDefaultDecibels  = 12.0f;
constexpr float sagDefault            = 0.5f;
constexpr float morphDefault          = 0.0f;
constexpr float subDefault            = 0.0f;
constexpr float gateDefault           = 0.0f;
constexpr float toneDefault           = 0.7f;
constexpr float outputDefaultDecibels = -6.0f;
constexpr int   oversamplingDefault   = 0;
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout
DkEffectAudioProcessor::createParameterLayout() {
    using Parameter = juce::AudioParameterFloat;

    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add(std::make_unique<Parameter>(juce::ParameterID{"drive", 1}, "Drive",
                                           juce::NormalisableRange<float>{-36.0f, 36.0f, 0.1f},
                                           driveDefaultDecibels));
    layout.add(std::make_unique<Parameter>(juce::ParameterID{"sag", 1}, "Sag",
                                           juce::NormalisableRange<float>{0.0f, 1.0f}, sagDefault));
    layout.add(std::make_unique<Parameter>(juce::ParameterID{"morph", 1}, "Morph",
                                           juce::NormalisableRange<float>{0.0f, 1.0f},
                                           morphDefault));
    layout.add(std::make_unique<Parameter>(juce::ParameterID{"sub", 1}, "Sub",
                                           juce::NormalisableRange<float>{0.0f, 1.0f}, subDefault));
    layout.add(std::make_unique<Parameter>(juce::ParameterID{"gate", 1}, "Gate",
                                           juce::NormalisableRange<float>{0.0f, 1.0f},
                                           gateDefault));
    layout.add(std::make_unique<Parameter>(juce::ParameterID{"tone", 1}, "Tone",
                                           juce::NormalisableRange<float>{0.0f, 1.0f},
                                           toneDefault));
    layout.add(std::make_unique<Parameter>(juce::ParameterID{"output", 1}, "Output",
                                           juce::NormalisableRange<float>{-36.0f, 6.0f, 0.1f},
                                           outputDefaultDecibels));

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"oversampling", 1}, "Oversampling", juce::StringArray{"Off", "2x", "4x"},
        oversamplingDefault));

    return layout;
}

DkEffectAudioProcessor::DkEffectAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::mono(), true)
                         .withOutput("Output", juce::AudioChannelSet::mono(), true)),
      apvts(*this, nullptr, "PARAMS", createParameterLayout()) {
    driveParam      = apvts.getRawParameterValue("drive");
    sagParam        = apvts.getRawParameterValue("sag");
    morphParam      = apvts.getRawParameterValue("morph");
    subParam        = apvts.getRawParameterValue("sub");
    gateParam       = apvts.getRawParameterValue("gate");
    toneParam       = apvts.getRawParameterValue("tone");
    outputParam     = apvts.getRawParameterValue("output");
    oversampleParam = apvts.getRawParameterValue("oversampling");

    // Push the restored (or default) parameter values into the chain so the
    // first block is correct even before processBlock runs.
    chain.setDriveDecibels(driveParam->load(std::memory_order_relaxed));
    chain.setSagAmount(sagParam->load(std::memory_order_relaxed));
    chain.setMorph(morphParam->load(std::memory_order_relaxed));
    chain.setSubMix(subParam->load(std::memory_order_relaxed));
    chain.setGateThreshold(gateParam->load(std::memory_order_relaxed));
    chain.setTone(toneParam->load(std::memory_order_relaxed));
    chain.setOutputDecibels(outputParam->load(std::memory_order_relaxed));
    chain.setOversamplingIndex((int)oversampleParam->load(std::memory_order_relaxed));
}

void DkEffectAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    const juce::dsp::ProcessSpec spec{sampleRate, (juce::uint32)samplesPerBlock, 1};
    chain.prepare(spec);
    lastPeak.store(0.0f, std::memory_order_relaxed);
    updateReportedLatency();
}

void DkEffectAudioProcessor::updateReportedLatency() {
    const double latency = chain.getLatencySamples();
    if (std::abs(latency - reportedLatencySamples) > 0.5) {
        reportedLatencySamples = latency;
        setLatencySamples((int)std::lround(latency));
    }
}

void DkEffectAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) {
    juce::ScopedNoDenormals noDenormals;

    // Atomic handoff: raw parameter values are plain atomics owned by the
    // APVTS, so the audio thread never locks. Choice parameters (oversampling)
    // and the gate jump instantly; the chain smooths the rest internally.
    chain.setDriveDecibels(driveParam->load(std::memory_order_relaxed));
    chain.setSagAmount(sagParam->load(std::memory_order_relaxed));
    chain.setMorph(morphParam->load(std::memory_order_relaxed));
    chain.setSubMix(subParam->load(std::memory_order_relaxed));
    chain.setGateThreshold(gateParam->load(std::memory_order_relaxed));
    chain.setTone(toneParam->load(std::memory_order_relaxed));
    chain.setOutputDecibels(outputParam->load(std::memory_order_relaxed));
    chain.setOversamplingIndex((int)oversampleParam->load(std::memory_order_relaxed));
    updateReportedLatency();

    jassert(buffer.getNumChannels() == 1);
    chain.process(buffer);

    float peak = 0.0f;
    for (int n = 0; n < buffer.getNumSamples(); ++n)
        peak = juce::jmax(peak, std::abs(buffer.getSample(0, n)));
    lastPeak.store(peak, std::memory_order_relaxed);
}

void DkEffectAudioProcessor::getStateInformation(juce::MemoryBlock& destData) {
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary(*xml, destData);
}

void DkEffectAudioProcessor::setStateInformation(const void* data, int sizeInBytes) {
    if (auto xml = getXmlFromBinary(data, sizeInBytes);
        xml != nullptr && xml->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

bool DkEffectAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    return layouts.getMainInputChannelSet() == juce::AudioChannelSet::mono() &&
           layouts.getMainOutputChannelSet() == juce::AudioChannelSet::mono();
}

juce::AudioProcessorEditor* DkEffectAudioProcessor::createEditor() {
    return new DkEffectAudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new DkEffectAudioProcessor();
}
