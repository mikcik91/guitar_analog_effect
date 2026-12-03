#include <dsp/effect_chain.hpp>

#include <gtest/gtest.h>

#include <cmath>

namespace
{
juce::dsp::ProcessSpec testSpec() { return { 48000.0, 64, 1 }; }

void fillSine (juce::AudioBuffer<float>& buffer, float amplitude, double frequency)
{
    const double fs = 48000.0;
    for (int n = 0; n < buffer.getNumSamples(); ++n)
        buffer.setSample (0, n,
                          (float) (amplitude * std::sin (juce::MathConstants<double>::twoPi * frequency * n / fs)));
}

bool channelIsFinite (const juce::AudioBuffer<float>& buffer)
{
    const auto* data = buffer.getReadPointer (0);
    for (int n = 0; n < buffer.getNumSamples(); ++n)
        if (! std::isfinite (data[n]))
            return false;
    return true;
}

float channelMaxAbs (const juce::AudioBuffer<float>& buffer)
{
    float maxAbs = 0.0f;
    const auto* data = buffer.getReadPointer (0);
    for (int n = 0; n < buffer.getNumSamples(); ++n)
        maxAbs = juce::jmax (maxAbs, std::abs (data[n]));
    return maxAbs;
}
} // namespace

// The chain must never emit NaN/Inf, whatever the parameter or input extremes.
TEST (EffectChain, StaysFiniteUnderExtremes)
{
    dk::EffectChain chain;
    chain.prepare (testSpec());

    juce::AudioBuffer<float> buffer (1, 64);
    fillSine (buffer, 4.0f, 1000.0); // +24 dBFS-style hot input

    const float drives[] = { -36.0f, 0.0f, 36.0f };
    const float sags[] = { 0.0f, 0.5f, 1.0f };
    const float tones[] = { 0.0f, 0.5f, 1.0f };

    for (auto drive : drives)
        for (auto sag : sags)
            for (auto tone : tones)
                for (int os = 0; os < 3; ++os)
                {
                    chain.setDriveDecibels (drive);
                    chain.setSagAmount (sag);
                    chain.setTone (tone);
                    chain.setOversamplingIndex (os);

                    chain.process (buffer);

                    EXPECT_TRUE (channelIsFinite (buffer)) << "drive=" << drive << " sag=" << sag
                                                           << " tone=" << tone << " os=" << os;
                    // The hard output clamp in processNonlinear bounds everything
                    // at 20; the extreme-feedback combos (own output re-processed
                    // at +36 dB drive) legitimately approach that ceiling.
                    EXPECT_LT (channelMaxAbs (buffer), 20.0f);
                }
}

TEST (EffectChain, SilenceStaysSilent)
{
    dk::EffectChain chain;
    chain.prepare (testSpec());
    chain.setDriveDecibels (12.0f);
    chain.setSagAmount (1.0f);

    juce::AudioBuffer<float> buffer (1, 64);

    // Warm up the circuit and settle filters: the DC blocker needs a moment
    // to remove the residual output-node offset, so allow a tiny floor.
    for (int i = 0; i < 100; ++i)
    {
        buffer.clear();
        chain.process (buffer);
    }

    EXPECT_LT (channelMaxAbs (buffer), 0.001f);
}

TEST (EffectChain, AllOversamplingModesProduceBoundedOutput)
{
    dk::EffectChain chain;
    chain.prepare (testSpec());
    chain.setDriveDecibels (18.0f);
    chain.setSagAmount (0.7f);
    chain.setTone (0.5f);

    juce::AudioBuffer<float> buffer (1, 64);

    for (int os = 0; os < 3; ++os)
    {
        chain.setOversamplingIndex (os);
        chain.reset();

        float maxAbs = 0.0f;
        for (int block = 0; block < 50; ++block)
        {
            fillSine (buffer, 0.7f, 440.0);
            chain.process (buffer);
            EXPECT_TRUE (channelIsFinite (buffer));
            maxAbs = std::max (maxAbs, channelMaxAbs (buffer));
        }
        EXPECT_GT (maxAbs, 0.0f);
        EXPECT_LT (maxAbs, 10.0f);
    }
}
