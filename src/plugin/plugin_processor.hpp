#pragma once

#include <JuceHeader.h>

#include "dsp/effect_chain.hpp"

class DkEffectAudioProcessor : public juce::AudioProcessor {
  public:
    DkEffectAudioProcessor();

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    //==============================================================================
    juce::AudioProcessorEditor* createEditor() override {
        return nullptr;
    }
    bool hasEditor() const override {
        return false;
    }
    const juce::String getName() const override {
        return JucePlugin_Name;
    }
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    bool acceptsMidi() const override {
        return false;
    }
    bool producesMidi() const override {
        return false;
    }
    bool isMidiEffect() const override {
        return false;
    }
    double getTailLengthSeconds() const override {
        return 0.0;
    }
    int getNumPrograms() override {
        return 1;
    }
    int getCurrentProgram() override {
        return 0;
    }
    void               setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override {
        return {};
    }
    void changeProgramName(int, const juce::String&) override {}
    void releaseResources() override {}
    //==============================================================================

  private:
    dk::EffectChain chain;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DkEffectAudioProcessor)
};
