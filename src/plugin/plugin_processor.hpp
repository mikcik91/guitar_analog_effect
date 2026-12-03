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
    juce::AudioProcessorEditor* createEditor() override;
    bool                        hasEditor() const override {
        return true;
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

    /** APVTS owns every automatable parameter and the plugin state. */
    juce::AudioProcessorValueTreeState apvts;

    /** Peak absolute sample of the last processed block, for the editor's
        telemetry label (written on the audio thread, read on the timer). */
    std::atomic<float> lastPeak{0.0f};

  private:
    /** Parameter layout: id, name, range, default; Oversampling is a choice. */
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    /** Cached raw-parameter atomics; read on the audio thread, no locks. */
    std::atomic<float>* driveParam      = nullptr;
    std::atomic<float>* sagParam        = nullptr;
    std::atomic<float>* morphParam      = nullptr;
    std::atomic<float>* subParam        = nullptr;
    std::atomic<float>* gateParam       = nullptr;
    std::atomic<float>* toneParam       = nullptr;
    std::atomic<float>* outputParam     = nullptr;
    std::atomic<float>* oversampleParam = nullptr;

    /** Last latency value reported to the host, to avoid redundant
        updateHostDisplay calls when the oversampling parameter is steady. */
    double reportedLatencySamples = -1.0;

    /** Pushes the chain's current oversampling latency to the host when it
        differs from the reported one. */
    void updateReportedLatency();

    dk::EffectChain chain;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DkEffectAudioProcessor)
};
