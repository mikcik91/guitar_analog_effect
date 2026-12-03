#pragma once

#include <atomic>
#include <vector>

#include <juce_dsp/juce_dsp.h>

#include "dsp/dk_wrapper.hpp"
#include "dsp/envelope_sag.hpp"

namespace dk {

/** Full signal chain of the effect.

    Base-rate path:  input -> Drive -> envelope/Sag -> (oversampling) -> Tone -> Output
    Oversampled path: input -> DK-Method circuit (double precision) -> DC blocker

    All allocations happen in prepare(). Parameter changes are either
    smoothed (gains, tone) or lock-free index swaps (oversampling), so
    process() is real-time safe.
*/
class EffectChain {
  public:
    /** Unity-gain defaults: juce::dsp::Gain's internal smoother starts at
        zero, so both gains must get an explicit target before processing. */
    EffectChain() {
        driveGain.setGainLinear(1.0f);
        outputGain.setGainLinear(1.0f);
    }

    void prepare(const juce::dsp::ProcessSpec& spec);
    void reset();

    void setDriveDecibels(float newDriveDecibels);
    void setSagAmount(float newAmount);
    void setTone(float newTone);
    void setOutputDecibels(float newOutputDecibels);

    /** 0 = off, 1 = 2x, 2 = 4x. All oversamplers are prepared upfront,
        so switching is a lock-free index swap. */
    void setOversamplingIndex(int newIndex);

    /** Mono processing: operates on channel 0 of the buffer. */
    void process(juce::AudioBuffer<float>& buffer);

  private:
    /** Runs input through the DK circuit at whatever rate the block is at
        (base rate or oversampled). oversamplingFactor maps base-rate sag
        multipliers onto the (possibly upsampled) block. */
    void processNonlinear(juce::dsp::AudioBlock<float> block, int oversamplingFactor);

    DkWrapper   wrapper;
    EnvelopeSag sag;

    juce::dsp::Gain<float>     driveGain, outputGain;
    juce::SmoothedValue<float> amountSmoothed;
    juce::SmoothedValue<float> toneSmoothed;

    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling2x, oversampling4x;
    std::atomic<int>                                oversamplingIndex{0};

    // Pre-allocated work buffers (sized for 4x oversampling in prepare()).
    juce::AudioBuffer<double> modelBuffer;
    std::vector<float>        sagMultiplier;

    // One-pole states.
    float  toneState = 0.0f;
    double dcPrevIn = 0.0, dcPrevOut = 0.0, dcCoeff = 0.0;

    double sampleRate   = 48000.0;
    int    maxBlockSize = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EffectChain)
};

} // namespace dk
