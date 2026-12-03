#include <dsp/dk_wrapper.hpp>

#include <gtest/gtest.h>

#include <cmath>

namespace
{
bool bufferIsFinite (const juce::AudioBuffer<double>& buffer)
{
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        const auto* data = buffer.getReadPointer (channel);
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            if (! std::isfinite (data[sample]))
                return false;
    }
    return true;
}
} // namespace

// The wrapper must survive digital silence and hot input for both circuit
// characters without producing NaN/Inf - the basic robustness contract of
// the DSP core.
TEST (DkWrapper, ProcessesSilenceAndHotSineWithoutNaN)
{
    for (auto character : { dk::Character::warm, dk::Character::gritty })
    {
        dk::DkWrapper wrapper;
        wrapper.setCharacter (character);

        const juce::dsp::ProcessSpec spec { 48000.0, 64, 2 };
        wrapper.prepare (spec);

        juce::AudioBuffer<double> buffer (dk::DkWrapper::numModelInputs, 64);

        // Digital silence must stay silent and finite.
        {
            buffer.clear();

            juce::dsp::AudioBlock<double> block (buffer);
            juce::dsp::ProcessContextReplacing<double> context (block);
            block.getSubsetChannelBlock (1, 1).fill (wrapper.getSupplyVoltage());

            wrapper.process (context);

            EXPECT_TRUE (bufferIsFinite (buffer));
        }

        // A hot 1 kHz sine (-6 dBFS) must produce a bounded, finite output.
        {
            for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
                buffer.setSample (0, sample,
                                  0.5 * std::sin (juce::MathConstants<double>::twoPi * 1000.0 * sample / 48000.0));

            juce::dsp::AudioBlock<double> block (buffer);
            juce::dsp::ProcessContextReplacing<double> context (block);
            block.getSubsetChannelBlock (1, 1).fill (wrapper.getSupplyVoltage());

            wrapper.process (context);

            EXPECT_TRUE (bufferIsFinite (buffer));

            double maxAbs = 0.0;
            for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
                maxAbs = juce::jmax (maxAbs, std::abs (buffer.getSample (0, sample)));

            EXPECT_GT (maxAbs, 0.0);
            EXPECT_LT (maxAbs, 100.0);
        }
    }
}
