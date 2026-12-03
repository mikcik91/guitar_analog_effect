#include "plugin_processor.hpp"

#include "parameters.hpp"
#include "plugin_editor.hpp"

juce::AudioProcessorValueTreeState::ParameterLayout
DkEffectAudioProcessor::createParameterLayout() {
    return dkparams::createParameterLayout();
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
