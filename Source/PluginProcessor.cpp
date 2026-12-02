#include "PluginProcessor.h"
#include "PluginEditor.h"

GuitarAnalogEffectAudioProcessor::GuitarAnalogEffectAudioProcessor() :
    AudioProcessor (BusesProperties().withInput  ("Input",  AudioChannelSet::mono(), true)
                                     .withOutput ("Output", AudioChannelSet::mono(), true)),
    parameters (*this, nullptr, Identifier ("params"), createParameterLayout())
{
    // Resistors
    model.addComponent (dkm::ComponentFactory::makeResistor (68000.0,   "R1", 2, 3));
    model.addComponent (dkm::ComponentFactory::makeResistor (1000000.0, "R2", 3, 0));
    model.addComponent (dkm::ComponentFactory::makeResistor (2700.0,    "R3", 4, 0));

    model.addComponent (dkm::ComponentFactory::makeResistor (100000.0,  "R4", 5, 6));
    model.addComponent (dkm::ComponentFactory::makeResistor (1000000.0, "R5", 7, 0));

    // Capacitors
    model.addComponent (dkm::ComponentFactory::makeCapacitor (0.00000002,     "C1", 1, 2));
    model.addComponent (dkm::ComponentFactory::makeCapacitor (0.00002,        "C2", 4, 0));
    model.addComponent (dkm::ComponentFactory::makeCapacitor (0.00000002,     "C3", 5, 7));
    model.addComponent (dkm::ComponentFactory::makeCapacitor (0.000000000002, "C4", 3, 5));

    // Triode
    model.addComponent (dkm::ComponentFactory::makeTriode ("T1", 3, 5, 4));

    // Input and Output
    model.addComponent (dkm::ComponentFactory::makeInput ("In", 1, 0));
    model.addComponent (dkm::ComponentFactory::makeInput ("Vps", 6, 0));
    model.addComponent (dkm::ComponentFactory::makeOutput ("Out", 7, 0));

    driveGain.setGainLinear (1.0);
    driveGain.setRampDurationSeconds (0.1);
    outputGain.setGainLinear (1.0 / 125.0);
    volumeGain.setGainLinear (1.0);
    volumeGain.setRampDurationSeconds (0.1);

    parameters.addParameterListener ("drive", this);
    parameters.addParameterListener ("volume", this);
}

AudioProcessorValueTreeState::ParameterLayout GuitarAnalogEffectAudioProcessor::createParameterLayout()
{
    AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<AudioParameterFloat> ("drive",  "Drive",  NormalisableRange<float> (-36.0f, 36.0f, 0.1f), 0.0f));
    layout.add (std::make_unique<AudioParameterFloat> ("volume", "Volume", NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f));

    return layout;
}

void GuitarAnalogEffectAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    dsp::ProcessSpec spec = { sampleRate, (uint32) samplesPerBlock, 1 };

    model.prepare (spec);
    driveGain.prepare (spec);
    outputGain.prepare (spec);
    volumeGain.prepare (spec);

    modelBuffer.setSize (2, samplesPerBlock);

    forceSteadyState (samplesPerBlock);
}

void GuitarAnalogEffectAudioProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;

    update();

    for (int n = 0; n < buffer.getNumSamples(); ++n)
        modelBuffer.setSample (0, n, (double) buffer.getSample (0, n));

    // In and Vps
    dsp::AudioBlock<double> modelBlock (modelBuffer);
    dsp::ProcessContextReplacing<double> modelContext (modelBlock);

    // Only In
    dsp::AudioBlock<double> signalBlock = modelBlock.getSubsetChannelBlock (0, 1);
    dsp::ProcessContextReplacing<double> signalContext (signalBlock);

    driveGain.process (signalContext);

    model.process (modelContext);

    outputGain.process (signalContext);
    volumeGain.process (signalContext);

    for (int n = 0; n < buffer.getNumSamples(); ++n)
        buffer.setSample (0, n, (float) modelBuffer.getSample (0, n));
}

void GuitarAnalogEffectAudioProcessor::update()
{
    int expected = 1;
    if (shouldUpdate.compare_exchange_strong (expected, 0))
    {
        driveGain.setGainDecibels (newDrive.load());
        volumeGain.setGainDecibels (newVolume.load());
    }
}

void GuitarAnalogEffectAudioProcessor::parameterChanged (const String& parameterID, float newValue)
{
    if (parameterID == "drive")
        newDrive.store ((double) newValue);
    if (parameterID == "volume")
        newVolume.store ((double) newValue);

    shouldUpdate.store (1);
}

void GuitarAnalogEffectAudioProcessor::forceSteadyState (int blockSize)
{
    dsp::AudioBlock<double> block (modelBuffer);
    dsp::ProcessContextReplacing<double> context (block);

    auto vpsBlock = block.getSubsetChannelBlock (1, 1);
    vpsBlock.fill (300.0);

    for (int i = 0; i < 20; ++i)
    {
        modelBuffer.clear (0, 0, blockSize);
        model.process (context);
    }
}

void GuitarAnalogEffectAudioProcessor::getStateInformation (MemoryBlock& destData)
{
    if (auto xml = parameters.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void GuitarAnalogEffectAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (parameters.state.getType()))
            parameters.replaceState (ValueTree::fromXml (*xml));
}

//==============================================================================
bool GuitarAnalogEffectAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != AudioChannelSet::mono()
        || layouts.getMainInputChannelSet() != AudioChannelSet::mono())
        return false;
    return true;
}

AudioProcessorEditor* GuitarAnalogEffectAudioProcessor::createEditor()
{
    return new GuitarAnalogEffectAudioProcessorEditor (*this);
}

//==============================================================================
// This creates new instances of the plugin..
AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new GuitarAnalogEffectAudioProcessor();
}
