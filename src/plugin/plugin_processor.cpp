#include "plugin_processor.hpp"

DkEffectAudioProcessor::DkEffectAudioProcessor() :
    AudioProcessor (BusesProperties().withInput  ("Input",  juce::AudioChannelSet::mono(), true)
                                     .withOutput ("Output", juce::AudioChannelSet::mono(), true))
{
}

void DkEffectAudioProcessor::prepareToPlay (double, int)
{
}

void DkEffectAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        juce::FloatVectorOperations::clear (buffer.getWritePointer (channel), buffer.getNumSamples());
}

void DkEffectAudioProcessor::getStateInformation (juce::MemoryBlock&)
{
}

bool DkEffectAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainInputChannelSet()  == juce::AudioChannelSet::mono()
        && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::mono();
}

void DkEffectAudioProcessor::setStateInformation (const void*, int)
{
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DkEffectAudioProcessor();
}
