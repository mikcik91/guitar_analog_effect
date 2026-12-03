#include "dsp/effect_chain.hpp"

namespace dk {

void EffectChain::prepare(const juce::dsp::ProcessSpec& spec) {
    sampleRate   = spec.sampleRate;
    maxBlockSize = (int)spec.maximumBlockSize;

    wrapper.prepare(spec);
    sag.prepare(spec.sampleRate);

    driveGain.prepare(spec);
    driveGain.setRampDurationSeconds(0.05);
    outputGain.prepare(spec);
    outputGain.setRampDurationSeconds(0.05);

    amountSmoothed.reset(spec.sampleRate, 0.05);
    toneSmoothed.reset(spec.sampleRate, 0.05);

    // NOTE: for the half-band filter types the constructor argument is the
    // NUMBER OF 2x STAGES, so the effective ratios are 2^1 = 2x and 2^2 = 4x.
    oversampling2x = std::make_unique<juce::dsp::Oversampling<float>>(
        1, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true);
    oversampling2x->initProcessing(spec.maximumBlockSize);

    oversampling4x = std::make_unique<juce::dsp::Oversampling<float>>(
        1, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true);
    oversampling4x->initProcessing(spec.maximumBlockSize);

    modelBuffer.setSize(2, maxBlockSize * 4);
    sagMultiplier.resize((size_t)maxBlockSize);

    // First-order DC blocker, ~10 Hz cutoff.
    dcCoeff = 1.0 - (juce::MathConstants<double>::twoPi * 10.0 / spec.sampleRate);

    reset();
}

void EffectChain::reset() {
    wrapper.reset();
    sag.reset();
    driveGain.reset();
    outputGain.reset();
    toneState = 0.0f;
    dcPrevIn = dcPrevOut = 0.0;
}

void EffectChain::setDriveDecibels(float newDriveDecibels) {
    driveGain.setGainDecibels(newDriveDecibels);
}

void EffectChain::setSagAmount(float newAmount) {
    amountSmoothed.setTargetValue(juce::jlimit(0.0f, 1.0f, newAmount));
}

void EffectChain::setTone(float newTone) {
    toneSmoothed.setTargetValue(juce::jlimit(0.0f, 1.0f, newTone));
}

void EffectChain::setOutputDecibels(float newOutputDecibels) {
    outputGain.setGainDecibels(newOutputDecibels);
}

void EffectChain::setOversamplingIndex(int newIndex) {
    oversamplingIndex.store(juce::jlimit(0, 2, newIndex), std::memory_order_relaxed);
}

void EffectChain::process(juce::AudioBuffer<float>& buffer) {
    juce::ScopedNoDenormals noDenormals;

    const int                    numSamples = buffer.getNumSamples();
    auto*                        samples    = buffer.getWritePointer(0);
    juce::dsp::AudioBlock<float> baseBlock(buffer);

    // Base rate: drive, then envelope tracks the driven signal.
    driveGain.process(juce::dsp::ProcessContextReplacing<float>(baseBlock));

    for (int n = 0; n < numSamples; ++n) {
        sag.setAmount(amountSmoothed.getNextValue());
        sagMultiplier[(size_t)n] = sag.processSample(samples[n]);
    }

    // Nonlinear stage, possibly oversampled.
    const int index = oversamplingIndex.load(std::memory_order_relaxed);

    if (index == 0) {
        processNonlinear(baseBlock, 1);
    } else {
        auto&     oversampler = index == 1 ? *oversampling2x : *oversampling4x;
        const int factor      = index == 1 ? 2 : 4;

        auto upBlock = oversampler.processSamplesUp(baseBlock);
        processNonlinear(upBlock, factor);
        oversampler.processSamplesDown(baseBlock);
    }

    // Base rate: passive-style tone (one-pole low-pass), then output level.
    const float tone   = toneSmoothed.getNextValue();
    const float cutoff = juce::jmap(tone, 1000.0f, 9000.0f);
    const float toneCoeff =
        std::exp(-juce::MathConstants<float>::twoPi * cutoff / (float)sampleRate);

    for (int n = 0; n < numSamples; ++n) {
        toneState += toneCoeff * (samples[n] - toneState);
        samples[n] = outputGain.processSample(toneState);
    }
}

void EffectChain::processNonlinear(juce::dsp::AudioBlock<float> block, int oversamplingFactor) {
    const auto   numSamples = (int)block.getNumSamples();
    const double supply     = wrapper.getSupplyVoltage();
    const double scale      = wrapper.getOutputScale();

    auto modelBlock = juce::dsp::AudioBlock<double>(modelBuffer).getSubBlock(0, (size_t)numSamples);
    auto* circuitIn = modelBlock.getChannelPointer(0);
    auto* vps       = modelBlock.getChannelPointer(1);

    for (int n = 0; n < numSamples; ++n) {
        circuitIn[n] = (double)block.getSample(0, n);

        // Sample-and-hold: the sag multiplier changes at base rate.
        const float multiplier = sagMultiplier[(size_t)(n / oversamplingFactor)];
        vps[n]                 = supply * multiplier;
    }

    wrapper.process(juce::dsp::ProcessContextReplacing<double>(modelBlock));

    // DC blocker removes the offset created by asymmetric clipping. The
    // clamp is a hard real-time safety guard: a non-converged solver step
    // can emit very large finite node voltages, and casting those to float
    // would overflow to Inf and poison the downsampling filter state.
    for (int n = 0; n < numSamples; ++n) {
        const double x = std::clamp(circuitIn[n] * scale, -20.0, 20.0);
        const double y = x - dcPrevIn + dcCoeff * dcPrevOut;
        dcPrevIn       = x;
        dcPrevOut      = y;

        block.setSample(0, n, (float)y);
    }
}

} // namespace dk
