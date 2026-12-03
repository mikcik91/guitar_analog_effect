#include "dsp/effect_chain.hpp"

namespace dk {

void EffectChain::prepare(const juce::dsp::ProcessSpec& spec) {
    sampleRate   = spec.sampleRate;
    maxBlockSize = (int)spec.maximumBlockSize;

    warmWrapper.prepare(spec);
    grittyWrapper.prepare(spec);
    sag.prepare(spec.sampleRate);

    driveGain.prepare(spec);
    driveGain.setRampDurationSeconds(0.05);
    outputGain.prepare(spec);
    outputGain.setRampDurationSeconds(0.05);

    amountSmoothed.reset(spec.sampleRate, 0.05);
    morphSmoothed.reset(spec.sampleRate, 0.05);
    subMixSmoothed.reset(spec.sampleRate, 0.05);
    toneSmoothed.reset(spec.sampleRate, 0.05);

    // NOTE: for the half-band filter types the constructor argument is the
    // NUMBER OF 2x STAGES, so the effective ratios are 2^1 = 2x and 2^2 = 4x.
    oversampling2x = std::make_unique<juce::dsp::Oversampling<float>>(
        1, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true);
    oversampling2x->initProcessing(spec.maximumBlockSize);

    oversampling4x = std::make_unique<juce::dsp::Oversampling<float>>(
        1, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true);
    oversampling4x->initProcessing(spec.maximumBlockSize);

    warmModelBuffer.setSize(2, maxBlockSize * 4);
    grittyModelBuffer.setSize(2, maxBlockSize * 4);
    sagMultiplier.resize((size_t)maxBlockSize);
    morphValues.resize((size_t)maxBlockSize);
    warmOutput.resize((size_t)maxBlockSize * 4);
    grittyOutput.resize((size_t)maxBlockSize * 4);
    subSignal.resize((size_t)maxBlockSize);

    // First-order DC blocker, ~10 Hz cutoff.
    dcCoeff = 1.0 - (juce::MathConstants<double>::twoPi * 10.0 / spec.sampleRate);

    // Sub-octave lowpass tames the flip-flop square.
    subLowpassCoeff =
        std::exp(-juce::MathConstants<float>::twoPi * 250.0f / (float)spec.sampleRate);

    // Gate time constants: 1 ms / 50 ms envelope, 2 ms / 80 ms gain smoothing.
    gateEnvAttackCoeff  = std::exp(-1.0f / (0.001f * (float)spec.sampleRate));
    gateEnvReleaseCoeff = std::exp(-1.0f / (0.050f * (float)spec.sampleRate));
    gateOpenCoeff       = std::exp(-1.0f / (0.002f * (float)spec.sampleRate));
    gateCloseCoeff      = std::exp(-1.0f / (0.080f * (float)spec.sampleRate));

    reset();
}

void EffectChain::reset() {
    warmWrapper.reset();
    grittyWrapper.reset();
    sag.reset();
    driveGain.reset();
    outputGain.reset();
    toneState = 0.0f;
    warmDc = grittyDc = DcState{};
    subPrevInput      = 0.0f;
    subSquareState    = 1.0f;
    subLowpassState   = 0.0f;
    gateEnvelope      = 0.0f;
    gateGain          = 1.0f;
}

void EffectChain::setDriveDecibels(float newDriveDecibels) {
    driveGain.setGainDecibels(newDriveDecibels);
}

void EffectChain::setSagAmount(float newAmount) {
    amountSmoothed.setTargetValue(juce::jlimit(0.0f, 1.0f, newAmount));
}

void EffectChain::setMorph(float newMorph) {
    morphSmoothed.setTargetValue(juce::jlimit(0.0f, 1.0f, newMorph));
}

void EffectChain::setSubMix(float newSubMix) {
    subMixSmoothed.setTargetValue(juce::jlimit(0.0f, 1.0f, newSubMix));
}

void EffectChain::setGateThreshold(float newThreshold) {
    // Threshold amplitude in [0, 1] scaled to a guitar-useful 0..0.3;
    // 0 disables the gate.
    gateThresholdAmp = juce::jlimit(0.0f, 1.0f, newThreshold) * 0.3f;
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

double EffectChain::getLatencySamples() const {
    switch (oversamplingIndex.load(std::memory_order_relaxed)) {
    case 1:
        return oversampling2x != nullptr ? oversampling2x->getLatencyInSamples() : 0.0;
    case 2:
        return oversampling4x != nullptr ? oversampling4x->getLatencyInSamples() : 0.0;
    default:
        return 0.0;
    }
}

void EffectChain::process(juce::AudioBuffer<float>& buffer) {
    juce::ScopedNoDenormals noDenormals;

    const int                    numSamples = buffer.getNumSamples();
    auto*                        samples    = buffer.getWritePointer(0);
    juce::dsp::AudioBlock<float> baseBlock(buffer);

    // Noise gate: peak envelope with soft-knee ducking below the threshold.
    for (int n = 0; n < numSamples; ++n) {
        const float mag      = std::abs(samples[n]);
        const float envCoeff = mag > gateEnvelope ? gateEnvAttackCoeff : gateEnvReleaseCoeff;
        gateEnvelope         = envCoeff * gateEnvelope + (1.0f - envCoeff) * mag;

        float targetGain = 1.0f;
        if (gateThresholdAmp > 0.0f && gateEnvelope < gateThresholdAmp)
            targetGain = (gateEnvelope / gateThresholdAmp) * (gateEnvelope / gateThresholdAmp);

        const float gainCoeff = targetGain > gateGain ? gateOpenCoeff : gateCloseCoeff;
        gateGain += gainCoeff * (targetGain - gateGain);
        samples[n] *= gateGain;
    }

    driveGain.process(juce::dsp::ProcessContextReplacing<float>(baseBlock));

    for (int n = 0; n < numSamples; ++n) {
        sag.setAmount(amountSmoothed.getNextValue());
        sagMultiplier[(size_t)n] = sag.processSample(samples[n]);
        morphValues[(size_t)n]   = morphSmoothed.getNextValue();

        // Sub-octave: toggle the flip-flop on positive-going zero crossings
        // of the driven signal, then lowpass the square.
        if (samples[n] > 0.0f && subPrevInput <= 0.0f)
            subSquareState = -subSquareState;
        subPrevInput = samples[n];
        subLowpassState += subLowpassCoeff * (0.5f * subSquareState - subLowpassState);
        subSignal[(size_t)n] = subLowpassState;
    }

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

    const float tone   = toneSmoothed.getNextValue();
    const float cutoff = juce::jmap(tone, 1000.0f, 9000.0f);
    const float toneCoeff =
        std::exp(-juce::MathConstants<float>::twoPi * cutoff / (float)sampleRate);

    for (int n = 0; n < numSamples; ++n) {
        toneState += toneCoeff * (samples[n] - toneState);
        const float sub = subMixSmoothed.getNextValue() * subSignal[(size_t)n];
        samples[n]      = outputGain.processSample(toneState + sub);
    }
}

void EffectChain::processNonlinear(juce::dsp::AudioBlock<float> block, int oversamplingFactor) {
    const auto numSamples = (int)block.getNumSamples();

    const bool needWarm = morphValues[(size_t)0] < 0.999f ||
                          morphValues[(size_t)(numSamples / oversamplingFactor - 1)] < 0.999f;
    const bool needGritty = morphValues[(size_t)0] > 0.001f ||
                            morphValues[(size_t)(numSamples / oversamplingFactor - 1)] > 0.001f;

    if (needWarm) {
        const double supply = warmWrapper.getSupplyVoltage();
        auto         modelBlock =
            juce::dsp::AudioBlock<double>(warmModelBuffer).getSubBlock(0, (size_t)numSamples);
        auto* circuitIn = modelBlock.getChannelPointer(0);
        auto* vps       = modelBlock.getChannelPointer(1);

        for (int n = 0; n < numSamples; ++n) {
            circuitIn[n] = (double)block.getSample(0, n);
            // Sample-and-hold: base-rate parameters onto the (possibly
            // upsampled) block.
            vps[n] = supply * sagMultiplier[(size_t)(n / oversamplingFactor)];
        }

        warmWrapper.process(juce::dsp::ProcessContextReplacing<double>(modelBlock));

        for (int n = 0; n < numSamples; ++n) {
            const double x = std::clamp(circuitIn[n] * warmWrapper.getOutputScale(), -20.0, 20.0);
            const double y = x - warmDc.prevIn + dcCoeff * warmDc.prevOut;
            warmDc.prevIn  = x;
            warmDc.prevOut = y;
            warmOutput[(size_t)n] = (float)y;
        }
    }

    if (needGritty) {
        const double supply = grittyWrapper.getSupplyVoltage();
        auto         modelBlock =
            juce::dsp::AudioBlock<double>(grittyModelBuffer).getSubBlock(0, (size_t)numSamples);
        auto* circuitIn = modelBlock.getChannelPointer(0);
        auto* vps       = modelBlock.getChannelPointer(1);

        for (int n = 0; n < numSamples; ++n) {
            circuitIn[n] = (double)block.getSample(0, n);
            vps[n]       = supply * sagMultiplier[(size_t)(n / oversamplingFactor)];
        }

        grittyWrapper.process(juce::dsp::ProcessContextReplacing<double>(modelBlock));

        for (int n = 0; n < numSamples; ++n) {
            const double x = std::clamp(circuitIn[n] * grittyWrapper.getOutputScale(), -20.0, 20.0);
            const double y = x - grittyDc.prevIn + dcCoeff * grittyDc.prevOut;
            grittyDc.prevIn         = x;
            grittyDc.prevOut        = y;
            grittyOutput[(size_t)n] = (float)y;
        }
    }

    for (int n = 0; n < numSamples; ++n) {
        const float morph = morphValues[(size_t)(n / oversamplingFactor)];

        // Fully-skipped paths contribute nothing; both active -> blend.
        float out = 0.0f;
        if (needWarm)
            out += (1.0f - morph) * warmOutput[(size_t)n];
        if (needGritty)
            out += morph * grittyOutput[(size_t)n];
        block.setSample(0, n, out);
    }
}

} // namespace dk
