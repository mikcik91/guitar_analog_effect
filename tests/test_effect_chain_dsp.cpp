#include <dsp/effect_chain.hpp>

#include <gtest/gtest.h>

#include <cmath>

namespace {
juce::dsp::ProcessSpec testSpec() {
    return {48000.0, 64, 1};
}

void fillSine(juce::AudioBuffer<float>& buffer, float amplitude, double frequency) {
    const double fs = 48000.0;
    for (int n = 0; n < buffer.getNumSamples(); ++n)
        buffer.setSample(
            0, n,
            (float)(amplitude * std::sin(juce::MathConstants<double>::twoPi * frequency * n / fs)));
}

bool channelIsFinite(const juce::AudioBuffer<float>& buffer) {
    const auto* data = buffer.getReadPointer(0);
    for (int n = 0; n < buffer.getNumSamples(); ++n)
        if (!std::isfinite(data[n]))
            return false;
    return true;
}

float channelMaxAbs(const juce::AudioBuffer<float>& buffer) {
    float       maxAbs = 0.0f;
    const auto* data   = buffer.getReadPointer(0);
    for (int n = 0; n < buffer.getNumSamples(); ++n)
        maxAbs = juce::jmax(maxAbs, std::abs(data[n]));
    return maxAbs;
}
} // namespace

// The chain must never emit NaN/Inf, whatever the parameter or input extremes.
TEST(EffectChain, StaysFiniteUnderExtremes) {
    dk::EffectChain chain;
    chain.prepare(testSpec());

    juce::AudioBuffer<float> buffer(1, 64);
    fillSine(buffer, 4.0f, 1000.0); // +24 dBFS-style hot input

    const float drives[] = {-36.0f, 0.0f, 36.0f};
    const float sags[]   = {0.0f, 0.5f, 1.0f};
    const float tones[]  = {0.0f, 0.5f, 1.0f};

    for (auto drive : drives)
        for (auto sag : sags)
            for (auto tone : tones)
                for (int os = 0; os < 3; ++os) {
                    chain.setDriveDecibels(drive);
                    chain.setSagAmount(sag);
                    chain.setTone(tone);
                    chain.setOversamplingIndex(os);

                    chain.process(buffer);

                    EXPECT_TRUE(channelIsFinite(buffer))
                        << "drive=" << drive << " sag=" << sag << " tone=" << tone << " os=" << os;
                    EXPECT_LT(channelMaxAbs(buffer), 20.0f); // hard output clamp
                }
}

TEST(EffectChain, SilenceStaysSilent) {
    dk::EffectChain chain;
    chain.prepare(testSpec());
    chain.setDriveDecibels(12.0f);
    chain.setSagAmount(1.0f);

    juce::AudioBuffer<float> buffer(1, 64);

    // Warm up the circuit; the DC blocker needs a moment to settle.
    for (int i = 0; i < 100; ++i) {
        buffer.clear();
        chain.process(buffer);
    }

    EXPECT_LT(channelMaxAbs(buffer), 0.001f);
}

TEST(EffectChain, AllOversamplingModesProduceBoundedOutput) {
    dk::EffectChain chain;
    chain.prepare(testSpec());
    chain.setDriveDecibels(18.0f);
    chain.setSagAmount(0.7f);
    chain.setTone(0.5f);

    juce::AudioBuffer<float> buffer(1, 64);

    for (int os = 0; os < 3; ++os) {
        chain.setOversamplingIndex(os);
        chain.reset();

        float maxAbs = 0.0f;
        for (int block = 0; block < 50; ++block) {
            fillSine(buffer, 0.7f, 440.0);
            chain.process(buffer);
            EXPECT_TRUE(channelIsFinite(buffer));
            maxAbs = std::max(maxAbs, channelMaxAbs(buffer));
        }
        EXPECT_GT(maxAbs, 0.0f);
        EXPECT_LT(maxAbs, 10.0f);
    }
}

// Goertzel magnitude of a single bin, for spectral checks below.
static double goertzelMagnitude(const float* data, double frequency, int startSample,
                                int numSamples) {
    const double k     = juce::MathConstants<double>::twoPi * frequency / 48000.0;
    const double coeff = 2.0 * std::cos(k);
    double       s1    = 0.0;
    double       s2    = 0.0;

    for (int n = startSample; n < startSample + numSamples; ++n) {
        const double s0 = (double)data[n] + coeff * s1 - s2;
        s2              = s1;
        s1              = s0;
    }
    const double real = s1 - coeff * 0.5 * s2;
    const double imag = std::sin(k) * s2;
    return std::sqrt(real * real + imag * imag);
}

// Morph must route to the warm circuit at 0, the gritty circuit at 1, and
// stay finite in between. The characters differ spectrally: the symmetric
// triode makes almost no even harmonics, the asymmetric NPN stage makes many,
// so the 2nd harmonic (440 Hz of a 220 Hz tone) separates them.
TEST(EffectChain, MorphBlendsBothCircuitCharacters) {
    dk::EffectChain chain;
    chain.prepare(testSpec());
    chain.setDriveDecibels(12.0f);
    chain.setSagAmount(0.5f);
    chain.setTone(0.8f);
    chain.setOutputDecibels(0.0f);

    juce::AudioBuffer<float> buffer(1, 64);

    auto runMorph = [&](float morph) {
        chain.setMorph(morph);
        chain.reset();

        constexpr int      warmupSamples = 6000; // > morph ramp (2400) + circuit settling
        constexpr int      windowSamples = 4096;
        std::vector<float> collected;
        collected.reserve((size_t)(warmupSamples + windowSamples));

        float maxAbs = 0.0f;
        for (int n = 0; n < warmupSamples + windowSamples; n += 64) {
            fillSine(buffer, 0.7f, 220.0);
            chain.process(buffer);
            EXPECT_TRUE(channelIsFinite(buffer));
            maxAbs = std::max(maxAbs, channelMaxAbs(buffer));
            collected.insert(collected.end(), buffer.getReadPointer(0),
                             buffer.getReadPointer(0) + buffer.getNumSamples());
        }

        EXPECT_GT(maxAbs, 0.0f);
        EXPECT_LT(maxAbs, 10.0f);

        const int start = (int)collected.size() - windowSamples;
        return goertzelMagnitude(collected.data(), 440.0, start, windowSamples);
    };

    const double warmSecondHarmonic   = runMorph(0.0f);
    const double grittySecondHarmonic = runMorph(1.0f);
    const double midSecondHarmonic    = runMorph(0.5f);

    // The characters differ spectrally - whichever harmonic content each
    // circuit has, morph must actually switch between two different signals.
    EXPECT_GT(std::abs(warmSecondHarmonic - grittySecondHarmonic),
              0.3 * std::max(warmSecondHarmonic, grittySecondHarmonic));

    // Steady-state blending is linear, so the mid morph's harmonic sits
    // between the extremes (small tolerance for residual settling).
    EXPECT_GT(midSecondHarmonic, std::min(warmSecondHarmonic, grittySecondHarmonic) * 0.9);
    EXPECT_LT(midSecondHarmonic, std::max(warmSecondHarmonic, grittySecondHarmonic) * 1.1);
}

// With the sub mix up, a 220 Hz input must gain a strong 110 Hz component.
TEST(EffectChain, SubMixAddsSubOctaveEnergy) {
    dk::EffectChain chain;
    chain.prepare(testSpec());
    chain.setDriveDecibels(0.0f);
    chain.setSagAmount(0.0f);
    chain.setTone(0.8f); // open tone so the sub passes
    chain.setOutputDecibels(0.0f);

    juce::AudioBuffer<float> buffer(1, 64);

    auto runAndMeasureSubBin = [&](float subMix) {
        chain.setSubMix(subMix);
        chain.reset();

        // 1000 samples of warmup, then a 4096-sample analysis window,
        // collected in 64-sample blocks (the chain's max block size).
        constexpr int      windowSamples = 4096;
        std::vector<float> collected;
        collected.reserve((size_t)(1000 + windowSamples));

        for (int n = 0; n < 1000 + windowSamples; n += 64) {
            fillSine(buffer, 0.7f, 220.0);
            chain.process(buffer);
            collected.insert(collected.end(), buffer.getReadPointer(0),
                             buffer.getReadPointer(0) + buffer.getNumSamples());
        }
        const int start = (int)collected.size() - windowSamples;
        return goertzelMagnitude(collected.data(), 110.0, start, windowSamples);
    };

    const double subOff = runAndMeasureSubBin(0.0f);
    const double subOn  = runAndMeasureSubBin(1.0f);

    EXPECT_GT(subOn, 4.0 * subOff);
}

// The gate must duck a quiet signal well below the threshold and pass a
// hot one essentially untouched.
TEST(EffectChain, GateDucksQuietSignalPassesHotSignal) {
    dk::EffectChain chain;
    chain.prepare(testSpec());
    chain.setDriveDecibels(0.0f);
    chain.setSagAmount(0.0f);
    chain.setTone(0.8f);
    chain.setOutputDecibels(0.0f);
    chain.setGateThreshold(1.0f); // 0.3 linear amplitude threshold

    juce::AudioBuffer<float> buffer(1, 64);

    auto runQuiet = [&](float amplitude) {
        chain.reset();
        float maxAbs = 0.0f;
        for (int block = 0; block < 200; ++block) {
            fillSine(buffer, amplitude, 220.0);
            chain.process(buffer);
            if (block > 100) // let the gate close first
                maxAbs = std::max(maxAbs, channelMaxAbs(buffer));
        }
        return maxAbs;
    };

    const float quietOut = runQuiet(0.03f);
    const float hotOut   = runQuiet(0.7f);

    EXPECT_LT(quietOut, 0.02f);
    EXPECT_GT(hotOut, 0.05f);
}

TEST(EffectChain, LatencyMatchesOversamplingMode) {
    dk::EffectChain chain;
    chain.prepare(testSpec());

    EXPECT_DOUBLE_EQ(chain.getLatencySamples(), 0.0);

    chain.setOversamplingIndex(1);
    const double latency2x = chain.getLatencySamples();
    EXPECT_GT(latency2x, 0.0);

    chain.setOversamplingIndex(2);
    const double latency4x = chain.getLatencySamples();
    EXPECT_GT(latency4x, latency2x);
}
