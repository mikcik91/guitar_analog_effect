#pragma once

#include <atomic>
#include <vector>

#include <juce_dsp/juce_dsp.h>

#include "dsp/dk_wrapper.hpp"
#include "dsp/envelope_sag.hpp"

namespace dk {

/** Full signal chain of the effect.

    Base-rate path:  input -> Gate -> Drive -> envelope/Sag -> (oversampling) -> +Sub -> Tone ->
   Output

    The Gate ducks the input below a threshold amplitude (0 disables it).
    The Sub control mixes a filtered sub-octave square, tracked from the
    driven signal's zero crossings, in front of the tone stage.
    Oversampled path: input -> Morph blend of two DK circuits -> DC blockers

    The Morph parameter blends the warm (12AX7) and gritty (NPN) circuit
    outputs sample by sample; a skipped circuit (blend fully on one side)
    costs no CPU.

    All allocations happen in prepare(); parameter changes are smoothed or
    lock-free, so process() is real-time safe.
*/
class EffectChain {
  public:
    /** Gain smoother starts at zero, so both gains need an explicit unity
        target before the first block. */
    EffectChain() {
        grittyWrapper.setCharacter(Character::gritty);
        driveGain.setGainLinear(1.0f);
        outputGain.setGainLinear(1.0f);
    }

    void prepare(const juce::dsp::ProcessSpec& spec);
    void reset();

    void setDriveDecibels(float newDriveDecibels);
    void setSagAmount(float newAmount);
    void setMorph(float newMorph);
    void setSubMix(float newSubMix);
    void setGateThreshold(float newThreshold);
    void setTone(float newTone);
    void setOutputDecibels(float newOutputDecibels);

    /** 0 = off, 1 = 2x, 2 = 4x (lock-free index swap). */
    void setOversamplingIndex(int newIndex);

    /** Latency of the active oversampling mode in samples at the base rate
        (0 when oversampling is off); report to the host via
        AudioProcessor::setLatencySamples. */
    double getLatencySamples() const;

    /** Mono processing: operates on channel 0. */
    void process(juce::AudioBuffer<float>& buffer);

  private:
    /** First-order DC blocker state, one per circuit path. */
    struct DcState {
        double prevIn = 0.0, prevOut = 0.0;
    };

    /** Runs both DK circuits at the block's rate and writes the morph
        blend into the block; maps base-rate parameter values onto it via
        oversamplingFactor. */
    void processNonlinear(juce::dsp::AudioBlock<float> block, int oversamplingFactor);

    DkWrapper   warmWrapper, grittyWrapper;
    EnvelopeSag sag;

    juce::dsp::Gain<float>     driveGain, outputGain;
    juce::SmoothedValue<float> amountSmoothed;
    juce::SmoothedValue<float> morphSmoothed;
    juce::SmoothedValue<float> subMixSmoothed;
    juce::SmoothedValue<float> toneSmoothed;

    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling2x, oversampling4x;
    std::atomic<int>                                oversamplingIndex{0};

    // Sized for 4x oversampling in prepare().
    juce::AudioBuffer<double> warmModelBuffer, grittyModelBuffer;
    std::vector<float>        sagMultiplier;
    std::vector<float>        morphValues;
    std::vector<float>        warmOutput, grittyOutput;
    std::vector<float>        subSignal;

    // Sub-octave flip-flop: toggles on positive-going zero crossings.
    float subPrevInput    = 0.0f;
    float subSquareState  = 1.0f;
    float subLowpassState = 0.0f;
    float subLowpassCoeff = 0.0f;

    // Noise gate: peak envelope, soft-knee target gain, smoothed reduction.
    float gateEnvAttackCoeff  = 0.0f;
    float gateEnvReleaseCoeff = 0.0f;
    float gateOpenCoeff       = 0.0f;
    float gateCloseCoeff      = 0.0f;
    float gateEnvelope        = 0.0f;
    float gateGain            = 1.0f;
    float gateThresholdAmp    = 0.0f;

    DcState warmDc, grittyDc;

    float  toneState = 0.0f;
    double dcCoeff   = 0.0;

    double sampleRate   = 48000.0;
    int    maxBlockSize = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EffectChain)
};

} // namespace dk
